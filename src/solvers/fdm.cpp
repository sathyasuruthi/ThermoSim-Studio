#include "solvers/fdm.hpp"
#include "mesh/mesh_generator.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace {

struct CellKey {
    int i;
    int j;
    int k;

    bool operator==(const CellKey& other) const {
        return i == other.i &&
               j == other.j &&
               k == other.k;
    }
};

struct CellKeyHash {
    std::size_t operator()(const CellKey& key) const {
        const std::size_t h1 = std::hash<int>{}(key.i);
        const std::size_t h2 = std::hash<int>{}(key.j);
        const std::size_t h3 = std::hash<int>{}(key.k);

        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

struct FaceNeighbour {
    int cellIndex;
    double conductance;
};

} // namespace

FDMResult FDMSolver::solve(
    const ComputationalMesh& mesh,
    const FDMParameters& parameters
) {
    const auto start = std::chrono::steady_clock::now();

    if (!MeshGenerator::validate(mesh)) {
        throw std::invalid_argument("Invalid computational mesh.");
    }

    if (!std::isfinite(parameters.conductivity) ||
        parameters.conductivity <= 0.0 ||
        !std::isfinite(parameters.hotTemperature) ||
        !std::isfinite(parameters.coldTemperature) ||
        !std::isfinite(parameters.heatGeneration) ||
        !std::isfinite(parameters.tolerance) ||
        parameters.tolerance <= 0.0 ||
        parameters.maxIterations <= 0 ||
        !std::isfinite(parameters.relaxationFactor) ||
        parameters.relaxationFactor <= 0.0 ||
        parameters.relaxationFactor >= 2.0) {
        throw std::invalid_argument("Invalid solver parameters.");
    }

    const int nx = mesh.statistics.nx;
    const int ny = mesh.statistics.ny;
    const int nz = mesh.statistics.nz;

    if (nx <= 0 || ny <= 0 || nz <= 0 ||
        mesh.cells.empty()) {
        throw std::invalid_argument("Invalid mesh dimensions.");
    }

    const int cellCount =
        static_cast<int>(mesh.cells.size());

    std::unordered_map<CellKey, int, CellKeyHash> cellMap;
    cellMap.reserve(cellCount);

    std::vector<CellKey> indices(cellCount);

    for (int i = 0; i < cellCount; ++i) {
        const auto& cell = mesh.cells[i];

        if (cell.i < 0 || cell.i >= nx ||
            cell.j < 0 || cell.j >= ny ||
            cell.k < 0 || cell.k >= nz ||
            cell.dx <= 0.0 ||
            cell.dy <= 0.0 ||
            cell.dz <= 0.0) {
            throw std::invalid_argument(
                "Invalid structured cell information."
            );
        }

        const CellKey key{cell.i, cell.j, cell.k};

        indices[i] = key;

        if (!cellMap.emplace(key, i).second) {
            throw std::runtime_error(
                "Duplicate control-volume grid location."
            );
        }
    }

    const int offsets[6][3] = {
        {-1, 0, 0},
        { 1, 0, 0},
        { 0,-1, 0},
        { 0, 1, 0},
        { 0, 0,-1},
        { 0, 0, 1}
    };

    std::vector<std::vector<FaceNeighbour>> neighbours(
        cellCount
    );

    for (int i = 0; i < cellCount; ++i) {
        const auto& cell = mesh.cells[i];
        const CellKey& current = indices[i];

        for (const auto& offset : offsets) {
            const CellKey adjacent{
                current.i + offset[0],
                current.j + offset[1],
                current.k + offset[2]
            };

            const auto found = cellMap.find(adjacent);

            if (found == cellMap.end()) {
                continue;
            }

            const auto& other = mesh.cells[found->second];

            double areaMm2 = 0.0;
            double distanceMm = 0.0;

            if (offset[0] != 0) {
                areaMm2 = cell.dy * cell.dz;

                distanceMm =
                    0.5 * (cell.dx + other.dx);
            }
            else if (offset[1] != 0) {
                areaMm2 = cell.dx * cell.dz;

                distanceMm =
                    0.5 * (cell.dy + other.dy);
            }
            else {
                areaMm2 = cell.dx * cell.dy;

                distanceMm =
                    0.5 * (cell.dz + other.dz);
            }

            const double areaM2 = areaMm2 * 1e-6;
            const double distanceM = distanceMm * 1e-3;

            const double conductance =
                parameters.conductivity *
                areaM2 / distanceM;

            neighbours[i].push_back({
                found->second,
                conductance
            });
        }
    }

    // Physical hot boundary: bottom face, z = 0.
    // Physical cold boundary: fin tips at maximum z.
    // Remaining exposed faces are insulated.

    const double hotZ = mesh.zCoordinates.front();
    const double coldZ = mesh.zCoordinates.back();

    std::vector<double> hotConductance(cellCount, 0.0);
    std::vector<double> coldConductance(cellCount, 0.0);

    for (int i = 0; i < cellCount; ++i) {
        const auto& cell = mesh.cells[i];

        if (cell.k == 0 &&
            std::abs(cell.center.z - 0.5 * cell.dz - hotZ)
                <= 1e-8) {

            const double areaM2 =
                cell.dx * cell.dy * 1e-6;

            const double distanceM =
                0.5 * cell.dz * 1e-3;

            hotConductance[i] =
                parameters.conductivity *
                areaM2 / distanceM;
        }

        if (cell.k == nz - 1 &&
            std::abs(
                cell.center.z + 0.5 * cell.dz - coldZ
            ) <= 1e-8) {

            const double areaM2 =
                cell.dx * cell.dy * 1e-6;

            const double distanceM =
                0.5 * cell.dz * 1e-3;

            coldConductance[i] =
                parameters.conductivity *
                areaM2 / distanceM;
        }
    }

    std::vector<double> temperatures(
        cellCount,
        (parameters.hotTemperature +
         parameters.coldTemperature) / 2.0
    );

    FDMResult result;

    for (int iteration = 0;
         iteration < parameters.maxIterations;
         ++iteration) {

        double maximumChange = 0.0;

        for (int i = 0; i < cellCount; ++i) {
            double totalConductance = 0.0;
            double weightedTemperature = 0.0;

            for (const auto& face : neighbours[i]) {
                totalConductance += face.conductance;

                weightedTemperature +=
                    face.conductance *
                    temperatures[face.cellIndex];
            }

            if (hotConductance[i] > 0.0) {
                totalConductance += hotConductance[i];

                weightedTemperature +=
                    hotConductance[i] *
                    parameters.hotTemperature;
            }

            if (coldConductance[i] > 0.0) {
                totalConductance += coldConductance[i];

                weightedTemperature +=
                    coldConductance[i] *
                    parameters.coldTemperature;
            }

            if (totalConductance <= 0.0) {
                throw std::runtime_error(
                    "Control volume has no conductive faces."
                );
            }

            const double cellVolumeM3 =
                mesh.cells[i].volume * 1e-9;

            const double sourcePower =
                parameters.heatGeneration * cellVolumeM3;

            const double calculated =
                (weightedTemperature + sourcePower) /
                totalConductance;

            const double updated =
                temperatures[i] +
                parameters.relaxationFactor *
                (calculated - temperatures[i]);

            maximumChange = std::max(
                maximumChange,
                std::abs(updated - temperatures[i])
            );

            temperatures[i] = updated;
        }

        result.iterations = iteration + 1;
        result.residual = maximumChange;
        result.temperatureChangeResidual = maximumChange;

        if (maximumChange <= parameters.tolerance) {
            result.converged = true;
            break;
        }
    }

    // Independently evaluate the final algebraic equations.
    // Residual units are watts (W).
    double residualSquaredSum = 0.0;
    double rhsSquaredSum = 0.0;
    double maximumAlgebraicResidual = 0.0;

    for (int i = 0; i < cellCount; ++i) {
        double totalConductance = 0.0;
        double weightedTemperature = 0.0;

        for (const auto& face : neighbours[i]) {
            totalConductance += face.conductance;
            weightedTemperature +=
                face.conductance * temperatures[face.cellIndex];
        }

        if (hotConductance[i] > 0.0) {
            totalConductance += hotConductance[i];
            weightedTemperature +=
                hotConductance[i] * parameters.hotTemperature;
        }

        if (coldConductance[i] > 0.0) {
            totalConductance += coldConductance[i];
            weightedTemperature +=
                coldConductance[i] * parameters.coldTemperature;
        }

        const double sourcePower =
            parameters.heatGeneration *
            mesh.cells[i].volume * 1e-9;

        const double rhs = weightedTemperature + sourcePower;
        const double equationResidual =
            rhs - totalConductance * temperatures[i];

        maximumAlgebraicResidual = std::max(
            maximumAlgebraicResidual,
            std::abs(equationResidual)
        );

        residualSquaredSum +=
            equationResidual * equationResidual;

        rhsSquaredSum += rhs * rhs;
    }

    result.algebraicResidual = maximumAlgebraicResidual;
    result.algebraicResidualL2 = std::sqrt(residualSquaredSum);
    result.relativeResidual =
        result.algebraicResidualL2 /
        std::max(std::sqrt(rhsSquaredSum), 1e-30);

    result.cellTemperatures = temperatures;

    for (int i = 0; i < cellCount; ++i) {
        result.heatInput +=
            hotConductance[i] *
            (parameters.hotTemperature - temperatures[i]);

        result.heatOutput +=
            coldConductance[i] *
            (temperatures[i] - parameters.coldTemperature);

        result.generatedHeat +=
            parameters.heatGeneration *
            mesh.cells[i].volume * 1e-9;
    }

    result.energyImbalance = std::abs(
        result.heatInput +
        result.generatedHeat -
        result.heatOutput
    );

    const double energyScale = std::max({
        1.0,
        std::abs(result.heatInput),
        std::abs(result.heatOutput),
        std::abs(result.generatedHeat)
    });

    result.energyBalanced =
        result.converged &&
        result.energyImbalance <= 1e-5 * energyScale;

    const auto end = std::chrono::steady_clock::now();

    result.executionTimeMs =
        std::chrono::duration<double, std::milli>(
            end - start
        ).count();

    return result;
}


