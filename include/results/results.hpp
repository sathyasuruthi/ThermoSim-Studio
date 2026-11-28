#ifndef THERMOSIM_RESULTS_HPP
#define THERMOSIM_RESULTS_HPP

#include <string>

struct SolverMetrics {
    std::string solverName;

    double minimumTemperature = 0.0;
    double maximumTemperature = 0.0;
    double averageTemperature = 0.0;

    double executionTimeMs = 0.0;
    double residual = 0.0;
    double temperatureChangeResidual = 0.0;
    double algebraicResidual = 0.0;
    double algebraicResidualL2 = 0.0;
    double relativeResidual = 0.0;
    bool algebraicResidualAvailable = false;
    double energyImbalance = 0.0;

    int iterations = 0;
    int valueCount = 0;

    bool converged = false;
    bool energyBalanced = false;
};

struct SolverDifference {
    std::string solverA;
    std::string solverB;

    double averageTemperatureDifference = 0.0;
    double averageTemperatureDifferencePercent = 0.0;
};

#endif


