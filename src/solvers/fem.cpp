#include "solvers/fem.hpp"
#include "mesh/mesh_generator.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace {

using SparseRow = std::unordered_map<int, double>;

struct ElementData {
    double volume;
    double gradients[4][3];
};

ElementData calculateElementData(
    const ComputationalMesh& mesh,
    const TetrahedralElement& element
) {
    const auto& n0 = mesh.nodes[element.nodes[0]].position;
    const auto& n1 = mesh.nodes[element.nodes[1]].position;
    const auto& n2 = mesh.nodes[element.nodes[2]].position;
    const auto& n3 = mesh.nodes[element.nodes[3]].position;

    // Convert millimetres to metres.
    const double a[3] = {
        (n1.x - n0.x) * 1e-3,
        (n1.y - n0.y) * 1e-3,
        (n1.z - n0.z) * 1e-3
    };

    const double b[3] = {
        (n2.x - n0.x) * 1e-3,
        (n2.y - n0.y) * 1e-3,
        (n2.z - n0.z) * 1e-3
    };

    const double c[3] = {
        (n3.x - n0.x) * 1e-3,
        (n3.y - n0.y) * 1e-3,
        (n3.z - n0.z) * 1e-3
    };

    const double det =
        a[0] * (b[1] * c[2] - b[2] * c[1])
        - a[1] * (b[0] * c[2] - b[2] * c[0])
        + a[2] * (b[0] * c[1] - b[1] * c[0]);

    if (std::abs(det) < 1e-20) {
        throw std::runtime_error("Degenerate tetrahedral element.");
    }

    const double inv[3][3] = {
        {
            (b[1] * c[2] - b[2] * c[1]) / det,
            (b[2] * c[0] - b[0] * c[2]) / det,
            (b[0] * c[1] - b[1] * c[0]) / det
        },
        {
            (c[1] * a[2] - c[2] * a[1]) / det,
            (c[2] * a[0] - c[0] * a[2]) / det,
            (c[0] * a[1] - c[1] * a[0]) / det
        },
        {
            (a[1] * b[2] - a[2] * b[1]) / det,
            (a[2] * b[0] - a[0] * b[2]) / det,
            (a[0] * b[1] - a[1] * b[0]) / det
        }
    };

    ElementData data{};

    data.volume = std::abs(det) / 6.0;

    // Gradients of the four linear tetrahedral shape functions.
    for (int d = 0; d < 3; ++d) {
        data.gradients[1][d] = inv[0][d];
        data.gradients[2][d] = inv[1][d];
        data.gradients[3][d] = inv[2][d];

        data.gradients[0][d] =
            -(data.gradients[1][d] +
              data.gradients[2][d] +
              data.gradients[3][d]);
    }

    return data;
}

double dot(
    const std::vector<double>& a,
    const std::vector<double>& b
) {
    double result = 0.0;

    for (std::size_t i = 0; i < a.size(); ++i) {
        result += a[i] * b[i];
    }

    return result;
}

void multiply(
    const std::vector<SparseRow>& matrix,
    const std::vector<double>& x,
    std::vector<double>& result
) {
    result.assign(matrix.size(), 0.0);

    for (std::size_t i = 0; i < matrix.size(); ++i) {
        for (const auto& entry : matrix[i]) {
            result[i] += entry.second * x[entry.first];
        }
    }
}

}

FEMResult FEMSolver::solve(
    const ComputationalMesh& mesh,
    const FEMParameters& parameters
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
        parameters.maxIterations <= 0) {
        throw std::invalid_argument("Invalid FEM parameters.");
    }

    const int nodeCount =
        static_cast<int>(mesh.nodes.size());

    const int elementCount =
        static_cast<int>(mesh.elements.size());

    const double maximumZ =
        std::max_element(
            mesh.nodes.begin(),
            mesh.nodes.end(),
            [](const MeshNode& a, const MeshNode& b) {
                return a.position.z < b.position.z;
            }
        )->position.z;

    if (nodeCount < 4 || elementCount == 0) {
        throw std::invalid_argument("Insufficient mesh data.");
    }

    std::vector<SparseRow> matrix(nodeCount);
    std::vector<double> rhs(nodeCount, 0.0);

    // Assemble element stiffness matrices.
    for (const auto& element : mesh.elements) {

        const ElementData data =
            calculateElementData(mesh, element);

        for (int i = 0; i < 4; ++i) {

            const int globalI = element.nodes[i];

            rhs[globalI] +=
                parameters.heatGeneration * data.volume / 4.0;

            for (int j = 0; j < 4; ++j) {

                const int globalJ = element.nodes[j];

                double gradientDot = 0.0;

                for (int d = 0; d < 3; ++d) {
                    gradientDot +=
                        data.gradients[i][d] *
                        data.gradients[j][d];
                }

                matrix[globalI][globalJ] +=
                    parameters.conductivity *
                    data.volume *
                    gradientDot;
            }
        }
    }

    // Identify prescribed temperature nodes.
    std::vector<bool> fixed(nodeCount, false);
    std::vector<double> prescribed(nodeCount, 0.0);

    int hotNodeCount = 0;
    int coldNodeCount = 0;

    for (int i = 0; i < nodeCount; ++i) {

        const double z =
            mesh.nodes[i].position.z;

        if (std::abs(z) < 1e-8) {

            fixed[i] = true;
            prescribed[i] = parameters.hotTemperature;
            ++hotNodeCount;

        } else if (std::abs(z - maximumZ) < 1e-8) {

            fixed[i] = true;
            prescribed[i] = parameters.coldTemperature;
            ++coldNodeCount;
        }
    }

    if (hotNodeCount == 0 || coldNodeCount == 0) {
        throw std::runtime_error(
            "Required thermal boundary nodes were not found."
        );
    }

    // Apply Dirichlet boundary conditions.
    for (int i = 0; i < nodeCount; ++i) {

        if (fixed[i]) {

            for (int row = 0; row < nodeCount; ++row) {
                if (row != i) {
                    auto it = matrix[row].find(i);

                    if (it != matrix[row].end()) {
                        rhs[row] -= it->second * prescribed[i];
                        matrix[row].erase(it);
                    }
                }
            }

            matrix[i].clear();
            matrix[i][i] = 1.0;
            rhs[i] = prescribed[i];
        }
    }

    // Conjugate Gradient solver.
    std::vector<double> temperature(nodeCount, 0.0);
    std::vector<double> residual(nodeCount);
    std::vector<double> direction(nodeCount);
    std::vector<double> product;

    for (int i = 0; i < nodeCount; ++i) {
        if (fixed[i]) {
            temperature[i] = prescribed[i];
        }
    }

    multiply(matrix, temperature, product);

    for (int i = 0; i < nodeCount; ++i) {
        residual[i] = rhs[i] - product[i];
    }

    direction = residual;

    double residualSquared = dot(residual, residual);

    const double initialNorm =
        std::sqrt(residualSquared);

    const double threshold =
        parameters.tolerance * std::max(initialNorm, 1e-30);

    FEMResult result;

    if (initialNorm <= threshold) {
        result.converged = true;
    }

    for (int iteration = 0;
         iteration < parameters.maxIterations &&
         !result.converged;
         ++iteration) {

        multiply(matrix, direction, product);

        const double denominator = dot(direction, product);

        if (denominator <= 1e-30) {
            break;
        }

        const double alpha =
            residualSquared / denominator;

        for (int i = 0; i < nodeCount; ++i) {
            temperature[i] += alpha * direction[i];
            residual[i] -= alpha * product[i];
        }

        const double newResidualSquared =
            dot(residual, residual);

        result.iterations = iteration + 1;

        if (std::sqrt(newResidualSquared) <= threshold) {
            result.converged = true;
            residualSquared = newResidualSquared;
            break;
        }

        const double beta =
            newResidualSquared / residualSquared;

        for (int i = 0; i < nodeCount; ++i) {
            direction[i] = residual[i] + beta * direction[i];
        }

        residualSquared = newResidualSquared;
    }

    result.residual = std::sqrt(residualSquared);
    result.nodalTemperatures = temperature;

    // Calculate boundary reactions and energy balance.
    std::vector<double> originalProduct;
    multiply(matrix, temperature, originalProduct);

    // Recompute the algebraic residual from the final FEM solution:
    // r = A*T - b. The matrix and RHS include the applied Dirichlet
    // boundary conditions, so this measures convergence of the solved system.
    double residualSquaredL2 = 0.0;
    double rhsSquaredL2 = 0.0;
    double residualInfinity = 0.0;

    for (int i = 0; i < nodeCount; ++i) {
        const double residualValue = originalProduct[i] - rhs[i];
        residualSquaredL2 += residualValue * residualValue;
        rhsSquaredL2 += rhs[i] * rhs[i];
        residualInfinity = std::max(
            residualInfinity,
            std::abs(residualValue)
        );
    }

    result.algebraicResidual = residualInfinity;
    result.algebraicResidualL2 = std::sqrt(residualSquaredL2);
    result.relativeResidual =
        result.algebraicResidualL2 /
        std::max(std::sqrt(rhsSquaredL2), 1e-30);

    double generatedHeat = 0.0;

    for (const auto& cell : mesh.cells) {
        generatedHeat +=
            parameters.heatGeneration *
            cell.volume * 1e-9;
    }

    // Reactions are evaluated from the assembled element equations.
    // Reassemble the original equations for the reaction calculation.
    std::vector<double> reaction(nodeCount, 0.0);

    for (const auto& element : mesh.elements) {

        const ElementData data =
            calculateElementData(mesh, element);


        for (int i = 0; i < 4; ++i) {

            const int globalI = element.nodes[i];

            double value = 0.0;

            for (int j = 0; j < 4; ++j) {

                const int globalJ = element.nodes[j];

                double gradientDot = 0.0;

                for (int d = 0; d < 3; ++d) {
                    gradientDot +=
                        data.gradients[i][d] *
                        data.gradients[j][d];
                }

                value +=
                    parameters.conductivity *
                    data.volume *
                    gradientDot *
                    temperature[globalJ];
            }

            reaction[globalI] += value -
                parameters.heatGeneration * data.volume / 4.0;
        }
    }

    for (int i = 0; i < nodeCount; ++i) {

        if (fixed[i] &&
            std::abs(prescribed[i] -
                     parameters.hotTemperature) < 1e-10) {

            result.heatInput += std::max(0.0, reaction[i]);

        } else if (fixed[i] &&
                   std::abs(prescribed[i] -
                            parameters.coldTemperature) < 1e-10) {

            result.heatOutput += std::max(0.0, -reaction[i]);
        }
    }

    result.generatedHeat = generatedHeat;

    result.energyImbalance = std::abs(
        result.heatInput +
        generatedHeat -
        result.heatOutput
    );

    result.energyBalanced =
        result.energyImbalance <=
        1e-5 * std::max(
            1.0,
            result.heatInput + generatedHeat
        );

    const auto end = std::chrono::steady_clock::now();

    result.executionTimeMs =
        std::chrono::duration<double, std::milli>(
            end - start
        ).count();

    return result;
}

