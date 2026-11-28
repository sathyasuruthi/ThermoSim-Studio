# ThermoSim Studio - System Architecture

## Overview

ThermoSim Studio uses a modular C++17 architecture.

## High-Level Architecture

Client / Frontend
       |
       | HTTP + JSON
       v
Winsock HTTP Server
       |
       v
API Router
       |
       +------ Geometry Engine
       |
       +------ Mesh Engine
       |
       +------ FEM Solver
       |
       +------ FDM Solver
       |
       +------ FVM Solver
       |
       +------ Results Comparison Engine
                    |
                    v
                 CSV Export

## Core Components

### Core
Shared configuration, constants and data types.

### Geometry
Geometry parameters, validation, generation, bounding boxes and geometric properties.

### Mesh
Coordinate-aligned nonuniform structured grid, nodes, tetrahedral elements and control volumes.

### Solvers
FEM uses linear tetrahedral elements, sparse matrix assembly and Conjugate Gradient.

FDM and FVM use cell-centred conductance calculations on the control-volume mesh.

### Results
Solver metrics, comparison reports, pairwise temperature differences and CSV export.

### API
Winsock HTTP server, routing and JSON handling.

## Simulation Data Flow

1. Client submits geometry parameters.
2. Geometry engine generates geometry.
3. Mesh engine creates the computational grid.
4. The mesh is passed to the solvers.
5. FEM, FDM and FVM calculate temperature distributions.
6. Solver results and configuration signatures are cached.
7. Comparison engine checks configuration consistency.
8. Comparison metrics are generated.
9. CSV export writes the comparison report.

## Solver Data Representation

- FEM: nodal temperatures and tetrahedral elements.
- FDM: cell-centred temperatures and control volumes.
- FVM: cell-centred temperatures and control volumes.

Current implementation limitation: FDM and FVM use identical discretization and produce identical results for identical inputs.

## API Communication

Host: 127.0.0.1
Port: 8780

The API router dispatches requests to geometry, mesh, solver and results components.

The HTTP server currently processes requests sequentially.

## Data Storage

Input directory: data/input/
Results directory: data/results/
Comparison CSV: data/results/solver_comparison.csv

Solver cache exists in memory for the lifetime of the server process.

## Build and Test

- CMake
- Ninja
- C++17
- Winsock (ws2_32)
- CTest

Seven automated tests are registered.

## Future Improvements

- Concurrent HTTP request processing.
- Richer JSON parsing and validation.
- Distinct FDM and FVM numerical formulations.
- FEM algebraic residual reporting.
- Common physical sampling for solver comparisons.
- Extended scientific validation.
- Persistent result storage.
