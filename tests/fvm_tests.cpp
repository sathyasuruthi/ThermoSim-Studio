#include "geometry/geometry.hpp"
#include "mesh/mesh_generator.hpp"
#include "solvers/fvm.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {
    try {
        GeometryParameters geometry;

        ComputationalMesh mesh =
            MeshGenerator::generate(geometry, 5.0);

        FVMParameters parameters;

        FVMResult result =
            FVMSolver::solve(mesh, parameters);

        if (result.cellTemperatures.size() != mesh.cells.size()) {
            throw std::runtime_error(
                "Temperature result count mismatch."
            );
        }

        if (!result.converged) {
            throw std::runtime_error(
                "FVM solver did not converge."
            );
        }

        for (double temperature : result.cellTemperatures) {
            if (!std::isfinite(temperature)) {
                throw std::runtime_error(
                    "Non-finite temperature detected."
                );
            }

            if (temperature <
                    parameters.coldTemperature - 1e-5 ||
                temperature >
                    parameters.hotTemperature + 1e-5) {
                throw std::runtime_error(
                    "Temperature outside boundary limits."
                );
            }
        }

        const auto minimum = std::min_element(
            result.cellTemperatures.begin(),
            result.cellTemperatures.end()
        );

        const auto maximum = std::max_element(
            result.cellTemperatures.begin(),
            result.cellTemperatures.end()
        );

        std::cout << "FVM Solver Test: PASS\n";

        std::cout << "Control Volumes: "
                  << result.cellTemperatures.size() << '\n';

        std::cout << "Minimum Temperature: "
                  << *minimum << " C\n";

        std::cout << "Maximum Temperature: "
                  << *maximum << " C\n";

        std::cout << "Iterations: "
                  << result.iterations << '\n';

        std::cout << "Residual: "
                  << result.residual << '\n';

        std::cout << "Execution Time: "
                  << result.executionTimeMs << " ms\n";

        std::cout << "Heat Input: "
                  << result.heatInput << " W\n";

        std::cout << "Heat Output: "
                  << result.heatOutput << " W\n";

        std::cout << "Energy Imbalance: "
                  << result.energyImbalance << " W\n";

        std::cout << "Energy Balanced: "
                  << (result.energyBalanced ? "YES" : "NO")
                  << '\n';

    } catch (const std::exception& error) {
        std::cerr << "FVM Solver Test: FAIL\n";
        std::cerr << error.what() << '\n';
        return 1;
    }

    return 0;
}
