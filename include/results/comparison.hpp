#ifndef THERMOSIM_COMPARISON_HPP
#define THERMOSIM_COMPARISON_HPP

#include "results/results.hpp"
#include "solvers/fem.hpp"
#include "solvers/fdm.hpp"
#include "solvers/fvm.hpp"

#include <string>
#include <vector>

struct ComparisonReport {
    std::vector<SolverMetrics> solvers;
    std::vector<SolverDifference> differences;

    std::string fastestSolver;
    std::string lowestResidualSolver;
    std::string lowestEnergyImbalanceSolver;
};

class ComparisonEngine {
public:
    static ComparisonReport compare(
        const FEMResult& fem,
        const FDMResult& fdm,
        const FVMResult& fvm
    );

    static bool exportCSV(
        const ComparisonReport& report,
        const std::string& filePath,
        std::string& errorMessage
    );
};

#endif
