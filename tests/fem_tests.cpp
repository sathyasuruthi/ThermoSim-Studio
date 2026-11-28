#include "geometry/geometry.hpp"
#include "mesh/mesh_generator.hpp"
#include "solvers/fem.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {

    try {

        GeometryParameters geometry;

        ComputationalMesh mesh =
            MeshGenerator::generate(geometry, 5.0);

        FEMParameters parameters;

        FEMResult result =
            FEMSolver::solve(mesh, parameters);

        if (result.nodalTemperatures.size() != mesh.nodes.size()) {
            throw std::runtime_error(
                "Temperature result count mismatch."
            );
        }

        if (!result.converged) {
            throw std::runtime_error(
                "FEM solver did not converge."
            );
        }

        for (double temperature : result.nodalTemperatures) {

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
            result.nodalTemperatures.begin(),
            result.nodalTemperatures.end()
        );

        const auto maximum = std::max_element(
            result.nodalTemperatures.begin(),
            result.nodalTemperatures.end()
        );

        std::cout << "FEM Solver Test: PASS\n";
        std::cout << "Nodes: "
                  << result.nodalTemperatures.size() << '\n';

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

        std::cerr << "FEM Solver Test: FAIL\n";
        std::cerr << error.what() << '\n';

        return 1;
    }

    return 0;
}
