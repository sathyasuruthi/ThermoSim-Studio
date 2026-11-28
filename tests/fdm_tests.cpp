#include "geometry/geometry.hpp"
#include "mesh/mesh_generator.hpp"
#include "solvers/fdm.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {

    try {

        GeometryParameters geometry;

        ComputationalMesh mesh =
            MeshGenerator::generate(geometry, 5.0);

        FDMParameters parameters;

        FDMResult result =
            FDMSolver::solve(mesh, parameters);

        if (result.cellTemperatures.size() != mesh.cells.size()) {
            throw std::runtime_error(
                "Temperature result count mismatch."
            );
        }

        if (!result.converged) {
            throw std::runtime_error(
                "FDM solver did not converge."
            );
        }

        std::cout << "Minimum: "
                  << *std::min_element(result.cellTemperatures.begin(),
                                       result.cellTemperatures.end()) << '\n';

        std::cout << "Maximum: "
                  << *std::max_element(result.cellTemperatures.begin(),
                                       result.cellTemperatures.end()) << '\n';
        for (double temperature : result.cellTemperatures) {

            if (!std::isfinite(temperature)) {
                throw std::runtime_error(
                    "Non-finite temperature detected."
                );
            }

            if (temperature < parameters.coldTemperature - 1e-5 ||
                temperature > parameters.hotTemperature + 1e-5) {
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

        std::cout << "FDM Solver Test: PASS\n";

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

        std::cout << "Energy Balanced: "
                  << (result.energyBalanced ? "YES" : "NO")
                  << '\n';

    } catch (const std::exception& error) {

        std::cerr << "FDM Solver Test: FAIL\n";
        std::cerr << error.what() << '\n';

        return 1;
    }

    return 0;
}

