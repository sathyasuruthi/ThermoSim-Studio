#ifndef THERMOSIM_FDM_HPP
#define THERMOSIM_FDM_HPP

#include <vector>
#include "mesh/mesh.hpp"

struct FDMParameters {
    double conductivity = 205.0;
    double hotTemperature = 80.0;
    double coldTemperature = 25.0;
    double heatGeneration = 0.0;
    double tolerance = 1e-8;
    int maxIterations = 10000;
    double relaxationFactor = 1.0;
};

struct FDMResult {
    std::vector<double> cellTemperatures;

    double executionTimeMs = 0.0;
    double residual = 0.0;
    double temperatureChangeResidual = 0.0;
    double algebraicResidual = 0.0;
    double algebraicResidualL2 = 0.0;
    double relativeResidual = 0.0;
    double energyImbalance = 0.0;

    double heatInput = 0.0;
    double heatOutput = 0.0;
    double generatedHeat = 0.0;

    int iterations = 0;

    bool converged = false;
    bool energyBalanced = false;
};

class FDMSolver {
public:
    static FDMResult solve(
        const ComputationalMesh& mesh,
        const FDMParameters& parameters
    );
};

#endif


