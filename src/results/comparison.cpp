#include "results/comparison.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <stdexcept>

namespace {

SolverMetrics calculateMetrics(
    const std::string& name,
    const std::vector<double>& temperatures,
    double executionTime,
    double residual,
    double temperatureChangeResidual,
    double algebraicResidual,
    double algebraicResidualL2,
    double relativeResidual,
    bool algebraicResidualAvailable,
    double energyImbalance,
    int iterations,
    bool converged,
    bool energyBalanced
) {
    if (temperatures.empty()) {
        throw std::invalid_argument(
            name + " returned an empty temperature array."
        );
    }

    SolverMetrics metrics;

    metrics.solverName = name;
    metrics.valueCount = static_cast<int>(temperatures.size());
    metrics.executionTimeMs = executionTime;
    metrics.residual = residual;
    metrics.temperatureChangeResidual = temperatureChangeResidual;
    metrics.algebraicResidual = algebraicResidual;
    metrics.algebraicResidualL2 = algebraicResidualL2;
    metrics.relativeResidual = relativeResidual;
    metrics.algebraicResidualAvailable = algebraicResidualAvailable;
    metrics.energyImbalance = energyImbalance;
    metrics.iterations = iterations;
    metrics.converged = converged;
    metrics.energyBalanced = energyBalanced;

    metrics.minimumTemperature =
        std::numeric_limits<double>::max();

    metrics.maximumTemperature =
        std::numeric_limits<double>::lowest();

    double sum = 0.0;

    for (double temperature : temperatures) {
        if (!std::isfinite(temperature)) {
            throw std::invalid_argument(
                name + " contains a non-finite temperature."
            );
        }

        metrics.minimumTemperature = std::min(
            metrics.minimumTemperature,
            temperature
        );

        metrics.maximumTemperature = std::max(
            metrics.maximumTemperature,
            temperature
        );

        sum += temperature;
    }

    metrics.averageTemperature =
        sum / static_cast<double>(temperatures.size());

    return metrics;
}

SolverDifference calculateDifference(
    const SolverMetrics& a,
    const SolverMetrics& b
) {
    SolverDifference difference;

    difference.solverA = a.solverName;
    difference.solverB = b.solverName;

    difference.averageTemperatureDifference =
        std::abs(
            a.averageTemperature - b.averageTemperature
        );

    const double reference =
        std::abs(b.averageTemperature);

    if (reference > 1e-12) {
        difference.averageTemperatureDifferencePercent =
            difference.averageTemperatureDifference /
            reference * 100.0;
    }

    return difference;
}

}

ComparisonReport ComparisonEngine::compare(
    const FEMResult& fem,
    const FDMResult& fdm,
    const FVMResult& fvm
) {
    ComparisonReport report;

    const SolverMetrics femMetrics = calculateMetrics(
        "FEM",
        fem.nodalTemperatures,
        fem.executionTimeMs,
        fem.residual,
        0.0, 0.0, 0.0, 0.0, false,
        fem.energyImbalance,
        fem.iterations,
        fem.converged,
        fem.energyBalanced
    );

    const SolverMetrics fdmMetrics = calculateMetrics(
        "FDM",
        fdm.cellTemperatures,
        fdm.executionTimeMs,
        fdm.residual,
        fdm.temperatureChangeResidual,
        fdm.algebraicResidual,
        fdm.algebraicResidualL2,
        fdm.relativeResidual,
        true,
        fdm.energyImbalance,
        fdm.iterations,
        fdm.converged,
        fdm.energyBalanced
    );

    const SolverMetrics fvmMetrics = calculateMetrics(
        "FVM",
        fvm.cellTemperatures,
        fvm.executionTimeMs,
        fvm.residual,
        fvm.temperatureChangeResidual,
        fvm.algebraicResidual,
        fvm.algebraicResidualL2,
        fvm.relativeResidual,
        true,
        fvm.energyImbalance,
        fvm.iterations,
        fvm.converged,
        fvm.energyBalanced
    );

    report.solvers = {
        femMetrics,
        fdmMetrics,
        fvmMetrics
    };

    report.differences.push_back(
        calculateDifference(femMetrics, fdmMetrics)
    );

    report.differences.push_back(
        calculateDifference(femMetrics, fvmMetrics)
    );

    report.differences.push_back(
        calculateDifference(fdmMetrics, fvmMetrics)
    );

    // Determine the genuinely fastest solver.
    std::size_t fastestIndex = 0;

    report.fastestSolver = report.solvers[0].solverName;

    for (std::size_t i = 1; i < report.solvers.size(); ++i) {
        if (report.solvers[i].executionTimeMs <
            report.solvers[fastestIndex].executionTimeMs) {

            fastestIndex = i;
        }
    }

    report.fastestSolver =
        report.solvers[fastestIndex].solverName;

    // Compare relative algebraic residuals only.
    // Solvers without this metric are excluded.
    report.lowestResidualSolver = "N/A";

    bool foundComparableResidual = false;
    double lowestRelativeResidual = 0.0;

    for (const auto& solver : report.solvers) {

        if (!solver.algebraicResidualAvailable ||
            !std::isfinite(solver.relativeResidual)) {
            continue;
        }

        if (!foundComparableResidual ||
            solver.relativeResidual < lowestRelativeResidual) {

            lowestRelativeResidual = solver.relativeResidual;
            report.lowestResidualSolver = solver.solverName;
            foundComparableResidual = true;
        }
    }

    // Determine the solver with the lowest energy imbalance.
    std::size_t lowestEnergyIndex = 0;

    for (std::size_t i = 1; i < report.solvers.size(); ++i) {
        if (report.solvers[i].energyImbalance <
            report.solvers[lowestEnergyIndex].energyImbalance) {

            lowestEnergyIndex = i;
        }
    }

    report.lowestEnergyImbalanceSolver =
        report.solvers[lowestEnergyIndex].solverName;

    return report;
}

bool ComparisonEngine::exportCSV(
    const ComparisonReport& report,
    const std::string& filePath,
    std::string& errorMessage
) {
    try {
        if (report.solvers.empty()) {
            errorMessage = "Comparison report contains no solver results.";
            return false;
        }

        const std::filesystem::path outputPath(filePath);

        if (outputPath.has_parent_path()) {
            std::filesystem::create_directories(
                outputPath.parent_path()
            );
        }

        std::ofstream file(filePath);

        if (!file.is_open()) {
            errorMessage = "Unable to open CSV output file.";
            return false;
        }

        file << std::fixed << std::setprecision(8);

        file
            << "Solver,Temperature_Count,Minimum_Temperature_C,"
            << "Maximum_Temperature_C,Average_Temperature_C,"
            << "Execution_Time_ms,Iterations,Residual,"
            << "Temperature_Change_Residual,Algebraic_Residual_Max_W,"
            << "Algebraic_Residual_L2_W,Relative_Residual,"
            << "Energy_Imbalance,Converged,Energy_Balanced\n";

        for (const auto& solver : report.solvers) {
            file
                << solver.solverName << ','
                << solver.valueCount << ','
                << solver.minimumTemperature << ','
                << solver.maximumTemperature << ','
                << solver.averageTemperature << ','
                << solver.executionTimeMs << ','
                << solver.iterations << ','
                << solver.residual << ','
                ;

            if (solver.algebraicResidualAvailable) {
                file << solver.temperatureChangeResidual << ','
                     << solver.algebraicResidual << ','
                     << solver.algebraicResidualL2 << ','
                     << solver.relativeResidual << ',';
            } else {
                file << ",,,,";
            }

            file
                << solver.energyImbalance << ','
                << (solver.converged ? "YES" : "NO") << ','
                << (solver.energyBalanced ? "YES" : "NO")
                << '\n';
        }

        file << "\nSolver_A,Solver_B,Average_Temperature_Difference_C,"
             << "Average_Temperature_Difference_Percent\n";

        for (const auto& difference : report.differences) {
            file
                << difference.solverA << ','
                << difference.solverB << ','
                << difference.averageTemperatureDifference << ','
                << difference.averageTemperatureDifferencePercent
                << '\n';
        }

        file.flush();

        if (!file.good()) {
            errorMessage = "Failed while writing CSV output.";
            return false;
        }

        file.close();

        errorMessage.clear();
        return true;

    } catch (const std::exception& error) {
        errorMessage = error.what();
        return false;
    }
}






