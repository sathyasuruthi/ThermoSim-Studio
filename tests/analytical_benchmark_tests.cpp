#include "mesh/mesh.hpp"
#include "solvers/fem.hpp"
#include "solvers/fdm.hpp"
#include "solvers/fvm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

constexpr double LENGTH_MM = 20.0;
constexpr double WIDTH_MM = 20.0;
constexpr double HEIGHT_MM = 20.0;

constexpr double CONDUCTIVITY = 10.0;
constexpr double HOT_TEMPERATURE = 80.0;
constexpr double COLD_TEMPERATURE = 25.0;
constexpr double HEAT_GENERATION = 1.0e6;

ComputationalMesh createSlabMesh(int nx, int ny, int nz) {
    if (nx <= 0 || ny <= 0 || nz < 2) {
        throw std::invalid_argument(
            "Invalid benchmark mesh resolution."
        );
    }

    ComputationalMesh mesh;

    const double dx = LENGTH_MM / nx;
    const double dy = WIDTH_MM / ny;
    const double dz = HEIGHT_MM / nz;

    mesh.statistics.nx = nx;
    mesh.statistics.ny = ny;
    mesh.statistics.nz = nz;

    mesh.statistics.dx = dx;
    mesh.statistics.dy = dy;
    mesh.statistics.dz = dz;

    mesh.statistics.cellSize = std::min({dx, dy, dz});

    // Populate structured grid coordinates.
    for (int i = 0; i <= nx; ++i) {
        mesh.xCoordinates.push_back(i * dx);
    }

    for (int j = 0; j <= ny; ++j) {
        mesh.yCoordinates.push_back(j * dy);
    }

    for (int k = 0; k <= nz; ++k) {
        mesh.zCoordinates.push_back(k * dz);
    }

    const auto nodeId = [&](int i, int j, int k) {
        return k * (ny + 1) * (nx + 1)
             + j * (nx + 1)
             + i;
    };

    // Generate structured grid nodes.
    for (int k = 0; k <= nz; ++k) {
        for (int j = 0; j <= ny; ++j) {
            for (int i = 0; i <= nx; ++i) {
                mesh.nodes.push_back({
                    static_cast<int>(mesh.nodes.size()),
                    {i * dx, j * dy, k * dz}
                });
            }
        }
    }

    const int tetraPattern[6][4] = {
        {0,1,3,7},
        {0,3,2,7},
        {0,2,6,7},
        {0,6,4,7},
        {0,4,5,7},
        {0,5,1,7}
    };

    const int cornerOffsets[8][3] = {
        {0,0,0}, {1,0,0},
        {0,1,0}, {1,1,0},
        {0,0,1}, {1,0,1},
        {0,1,1}, {1,1,1}
    };

    for (int k = 0; k < nz; ++k) {
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i) {

                std::array<int, 8> corners{};

                for (int c = 0; c < 8; ++c) {
                    corners[c] = nodeId(
                        i + cornerOffsets[c][0],
                        j + cornerOffsets[c][1],
                        k + cornerOffsets[c][2]
                    );
                }

                for (int t = 0; t < 6; ++t) {
                    TetrahedralElement element{};

                    element.id =
                        static_cast<int>(mesh.elements.size());

                    for (int n = 0; n < 4; ++n) {
                        element.nodes[n] =
                            corners[tetraPattern[t][n]];
                    }

                    mesh.elements.push_back(element);
                }

                const double cx = (i + 0.5) * dx;
                const double cy = (j + 0.5) * dy;
                const double cz = (k + 0.5) * dz;

                const double volume = dx * dy * dz;

                ControlVolume cell{};

                cell.id = static_cast<int>(mesh.cells.size());
                cell.center = {cx, cy, cz};
                cell.volume = volume;

                // Structured-grid indices.
                cell.i = i;
                cell.j = j;
                cell.k = k;

                // Local cell dimensions.
                cell.dx = dx;
                cell.dy = dy;
                cell.dz = dz;

                mesh.cells.push_back(cell);

                mesh.statistics.meshVolume += volume;
            }
        }
    }

    mesh.statistics.nodeCount =
        static_cast<int>(mesh.nodes.size());

    mesh.statistics.elementCount =
        static_cast<int>(mesh.elements.size());

    mesh.statistics.controlVolumeCount =
        static_cast<int>(mesh.cells.size());

    return mesh;
}

double analyticalTemperature(double zMM, double heatGeneration) {
    const double z = zMM * 1e-3;
    const double height = HEIGHT_MM * 1e-3;

    return HOT_TEMPERATURE
        + (COLD_TEMPERATURE - HOT_TEMPERATURE) * z / height
        + (heatGeneration / (2.0 * CONDUCTIVITY))
          * z * (height - z);
}

struct ErrorMetrics {
    double maximumError = 0.0;
    double rmsError = 0.0;
};

ErrorMetrics calculateElementCentroidError(
    const ComputationalMesh& mesh,
    const std::vector<double>& temperatures,
    double heatGeneration
) {
    ErrorMetrics result;
    double squaredError = 0.0;

    for (const auto& element : mesh.elements) {
        double interpolatedTemperature = 0.0;
        double centroidZ = 0.0;

        for (int nodeId : element.nodes) {
            interpolatedTemperature += temperatures[nodeId] / 4.0;
            centroidZ += mesh.nodes[nodeId].position.z / 4.0;
        }

        const double exact =
            analyticalTemperature(centroidZ, heatGeneration);

        const double error =
            std::abs(interpolatedTemperature - exact);

        result.maximumError =
            std::max(result.maximumError, error);

        squaredError += error * error;
    }

    result.rmsError = std::sqrt(
        squaredError / static_cast<double>(mesh.elements.size())
    );

    return result;
}

ErrorMetrics calculateCellError(
    const ComputationalMesh& mesh,
    const std::vector<double>& temperatures,
    double heatGeneration
) {
    ErrorMetrics result;
    double squaredError = 0.0;

    for (std::size_t i = 0; i < mesh.cells.size(); ++i) {
        const double exact = analyticalTemperature(
            mesh.cells[i].center.z, heatGeneration
        );

        const double error = std::abs(temperatures[i] - exact);

        result.maximumError = std::max(result.maximumError, error);
        squaredError += error * error;
    }

    result.rmsError = std::sqrt(
        squaredError / static_cast<double>(mesh.cells.size())
    );

    return result;
}

struct BenchmarkResult {
    ErrorMetrics fem;
    ErrorMetrics fdm;
    ErrorMetrics fvm;

    bool femPassed = false;
    bool fdmPassed = false;
    bool fvmPassed = false;
};

BenchmarkResult runBenchmark(int resolution, double heatGeneration) {
    std::cout << "\n----------------------------------------\n";
    std::cout << "Resolution: " << resolution << " x "
              << resolution << " x " << resolution << '\n';
    std::cout << "Heat generation: " << heatGeneration << " W/m3\n";

    const ComputationalMesh mesh =
        createSlabMesh(resolution, resolution, resolution);

    std::cout << "Nodes: " << mesh.nodes.size() << '\n';
    std::cout << "Tetrahedra: " << mesh.elements.size() << '\n';
    std::cout << "Control volumes: " << mesh.cells.size() << '\n';

    BenchmarkResult benchmark;

    FEMParameters femParameters;
    femParameters.conductivity = CONDUCTIVITY;
    femParameters.hotTemperature = HOT_TEMPERATURE;
    femParameters.coldTemperature = COLD_TEMPERATURE;
    femParameters.heatGeneration = heatGeneration;
    femParameters.tolerance = 1e-10;
    femParameters.maxIterations = 10000;

    const FEMResult fem = FEMSolver::solve(mesh, femParameters);

    benchmark.fem = calculateElementCentroidError(
        mesh, fem.nodalTemperatures, heatGeneration
    );

    benchmark.femPassed = fem.converged && fem.energyBalanced;

    FDMParameters fdmParameters;
    fdmParameters.conductivity = CONDUCTIVITY;
    fdmParameters.hotTemperature = HOT_TEMPERATURE;
    fdmParameters.coldTemperature = COLD_TEMPERATURE;
    fdmParameters.heatGeneration = heatGeneration;
    fdmParameters.tolerance = 1e-10;
    fdmParameters.maxIterations = 100000;
    fdmParameters.relaxationFactor = 1.0;

    const FDMResult fdm = FDMSolver::solve(mesh, fdmParameters);

    benchmark.fdm = calculateCellError(
        mesh, fdm.cellTemperatures, heatGeneration
    );

    benchmark.fdmPassed = fdm.converged && fdm.energyBalanced;

    FVMParameters fvmParameters;
    fvmParameters.conductivity = CONDUCTIVITY;
    fvmParameters.hotTemperature = HOT_TEMPERATURE;
    fvmParameters.coldTemperature = COLD_TEMPERATURE;
    fvmParameters.heatGeneration = heatGeneration;
    fvmParameters.tolerance = 1e-10;
    fvmParameters.maxIterations = 100000;
    fvmParameters.relaxationFactor = 1.0;

    const FVMResult fvm = FVMSolver::solve(mesh, fvmParameters);

    benchmark.fvm = calculateCellError(
        mesh, fvm.cellTemperatures, heatGeneration
    );

    benchmark.fvmPassed = fvm.converged && fvm.energyBalanced;

    std::cout << std::fixed << std::setprecision(10);

    std::cout << "\nSolver      Max Error (C)    RMS Error (C)\n";

    std::cout << "FEM         " << benchmark.fem.maximumError
              << "    " << benchmark.fem.rmsError << '\n';

    std::cout << "FDM         " << benchmark.fdm.maximumError
              << "    " << benchmark.fdm.rmsError << '\n';

    std::cout << "FVM         " << benchmark.fvm.maximumError
              << "    " << benchmark.fvm.rmsError << '\n';

    std::cout << "\nConvergence and energy checks:\n";

    std::cout << "FEM: " << (benchmark.femPassed ? "PASS" : "FAIL")
              << " | Iterations: " << fem.iterations
              << " | Energy imbalance: " << fem.energyImbalance << " W\n";

    std::cout << "FDM: " << (benchmark.fdmPassed ? "PASS" : "FAIL")
              << " | Iterations: " << fdm.iterations
              << " | Energy imbalance: " << fdm.energyImbalance << " W\n";

    std::cout << "FVM: " << (benchmark.fvmPassed ? "PASS" : "FAIL")
              << " | Iterations: " << fvm.iterations
              << " | Energy imbalance: " << fvm.energyImbalance << " W\n";

    return benchmark;
}

}

int main() {
    try {
        std::cout << "========================================\n";
        std::cout << " THERMOSIM ANALYTICAL VALIDATION TEST\n";
        std::cout << "========================================\n";

        std::cout << "\nRectangular slab: 20 x 20 x 20 mm\n";
        std::cout << "Conductivity: 10 W/(m.K)\n";
        std::cout << "Hot temperature: 80 C\n";
        std::cout << "Cold temperature: 25 C\n";

        const std::vector<int> resolutions = {4, 8, 12};

        std::vector<BenchmarkResult> zeroSource;
        std::vector<BenchmarkResult> generatedSource;

        for (int n : resolutions) {
            zeroSource.push_back(runBenchmark(n, 0.0));
        }

        for (int n : resolutions) {
            generatedSource.push_back(
                runBenchmark(n, HEAT_GENERATION)
            );
        }

        bool allSolverChecksPassed = true;

        for (const auto& result : zeroSource) {
            allSolverChecksPassed =
                allSolverChecksPassed &&
                result.femPassed && result.fdmPassed && result.fvmPassed;
        }

        for (const auto& result : generatedSource) {
            allSolverChecksPassed =
                allSolverChecksPassed &&
                result.femPassed && result.fdmPassed && result.fvmPassed;
        }

        const double coarseFemError =
            generatedSource.front().fem.rmsError;

        const double fineFemError =
            generatedSource.back().fem.rmsError;

        const bool femRefinementImproved =
            fineFemError < coarseFemError;

        std::cout << "\n========================================\n";
        std::cout << " VALIDATION SUMMARY\n";
        std::cout << "========================================\n";

        std::cout << "All solver convergence and energy checks: "
                  << (allSolverChecksPassed ? "PASS" : "FAIL") << '\n';

        std::cout << "FEM refinement improvement: "
                  << (femRefinementImproved ? "PASS" : "FAIL") << '\n';

        std::cout << "Coarse FEM RMS error: " << coarseFemError << " C\n";
        std::cout << "Fine FEM RMS error: " << fineFemError << " C\n";

        if (!allSolverChecksPassed || !femRefinementImproved) {
            std::cout << "\nANALYTICAL VALIDATION: FAIL\n";
            return 1;
        }

        std::cout << "\nANALYTICAL VALIDATION: PASS\n";
        return 0;
    }
    catch (const std::exception& exception) {
        std::cerr << "\nBenchmark error: " << exception.what() << '\n';
        return 1;
    }
}


