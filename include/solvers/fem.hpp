#ifndef THERMOSIM_FEM_HPP
#define THERMOSIM_FEM_HPP

#include <vector>

#include "mesh/mesh.hpp"

struct FEMParameters {
    double conductivity = 205.0;
    double hotTemperature = 80.0;
    double coldTemperature = 25.0;
    double heatGeneration = 0.0;
    double tolerance = 1e-9;
    int maxIterations = 5000;
};

struct FEMResult {
    std::vector<double> nodalTemperatures;

    double executionTimeMs = 0.0;
    double residual = 0.0;
    double algebraicResidual = 0.0;
    double algebraicResidualL2 = 0.0;
    double relativeResidual = 0.0;
    double heatInput = 0.0;
    double heatOutput = 0.0;
    double generatedHeat = 0.0;
    double energyImbalance = 0.0;

    int iterations = 0;

    bool converged = false;
    bool energyBalanced = false;
};

class FEMSolver {
public:
    static FEMResult solve(
        const ComputationalMesh& mesh,
        const FEMParameters& parameters
    );
};

#endif
