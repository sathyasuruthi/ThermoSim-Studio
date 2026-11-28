#include "geometry/geometry.hpp"
#include "mesh/mesh_generator.hpp"

#include "solvers/fem.hpp"
#include "solvers/fdm.hpp"
#include "solvers/fvm.hpp"

#include "results/comparison.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main() {
    try {
        GeometryParameters geometry;

        ComputationalMesh mesh =
            MeshGenerator::generate(geometry, 5.0);

        FEMParameters femParameters;
        FDMParameters fdmParameters;
        FVMParameters fvmParameters;

        FEMResult fem =
            FEMSolver::solve(mesh, femParameters);

        FDMResult fdm =
            FDMSolver::solve(mesh, fdmParameters);

        FVMResult fvm =
            FVMSolver::solve(mesh, fvmParameters);

        if (!fem.converged ||
            !fdm.converged ||
            !fvm.converged) {
            throw std::runtime_error(
                "One or more solvers did not converge."
            );
        }

        ComparisonReport report =
            ComparisonEngine::compare(fem, fdm, fvm);

        if (report.solvers.size() != 3 ||
            report.differences.size() != 3) {
            throw std::runtime_error(
                "Comparison result count mismatch."
            );
        }

        for (const auto& solver : report.solvers) {
            if (!std::isfinite(solver.averageTemperature) ||
                !std::isfinite(solver.minimumTemperature) ||
                !std::isfinite(solver.maximumTemperature)) {
                throw std::runtime_error(
                    "Invalid comparison statistics."
                );
            }
        }

        std::string errorMessage;

        const std::string outputPath =
            "results/solver_comparison.csv";

        if (!ComparisonEngine::exportCSV(
                report,
                outputPath,
                errorMessage
            )) {
            throw std::runtime_error(
                "CSV export failed: " + errorMessage
            );
        }

        if (!std::filesystem::exists(outputPath)) {
            throw std::runtime_error(
                "CSV output file was not created."
            );
        }

        std::cout << "Results Comparison Test: PASS\n";

        for (const auto& solver : report.solvers) {
            std::cout << solver.solverName
                      << " Average Temperature: "
                      << solver.averageTemperature
                      << " C\n";

            std::cout << solver.solverName
                      << " Execution Time: "
                      << solver.executionTimeMs
                      << " ms\n";
        }

        std::cout << "Fastest Solver: "
                  << report.fastestSolver << '\n';

        std::cout << "Lowest Residual Solver: "
                  << report.lowestResidualSolver << '\n';

        std::cout << "Lowest Energy Imbalance Solver: "
                  << report.lowestEnergyImbalanceSolver << '\n';

        std::cout << "CSV Export: PASS\n";

    } catch (const std::exception& error) {
        std::cerr << "Results Comparison Test: FAIL\n";
        std::cerr << error.what() << '\n';
        return 1;
    }

    return 0;
}
