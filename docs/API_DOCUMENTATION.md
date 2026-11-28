# ThermoSim Studio - API Documentation

## Overview
C++17 REST-style HTTP API using Winsock.

Base URL: http://127.0.0.1:8780

## Endpoints

| Method | Endpoint | Description |
|---|---|---|
| GET | /api/health | Server health |
| POST | /api/geometry/generate | Generate geometry |
| POST | /api/mesh/generate | Generate mesh |
| POST | /api/thermal/fem | Execute FEM |
| POST | /api/thermal/fdm | Execute FDM |
| POST | /api/thermal/fvm | Execute FVM |
| GET | /api/results/comparison | Compare solver results |
| GET | /api/results/export | Export comparison CSV |

## Default Geometry

- Length: 100 mm
- Width: 80 mm
- Base thickness: 5 mm
- Fin height: 30 mm
- Fin thickness: 2 mm
- Fin count: 8
- Analytical volume: 88,000 mm3

## Default Simulation Parameters

- Conductivity: 205 W/(m.K)
- Hot temperature: 80 C
- Cold temperature: 25 C
- Heat generation: 0 W/m3

## Solver Methods

### FEM
Linear tetrahedral finite element method using sparse matrix assembly and Conjugate Gradient.

### FDM
Cell-centred finite difference implementation using local control-volume dimensions and face conductance calculations.

### FVM
Cell-centred finite volume implementation using local control-volume dimensions and face conductance calculations.

## Comparison API

GET /api/results/comparison

Returns temperature statistics, execution times, iterations, residuals, energy imbalance, convergence and pairwise average-temperature differences.

All three solvers must use identical configurations.

## CSV Export API

GET /api/results/export

Exports cached comparison results to:

data/results/solver_comparison.csv

All three solvers must run successfully before export.

Unavailable FEM algebraic residual metrics are represented by blank CSV fields.

## HTTP Status Codes

| Code | Meaning |
|---|---|
| 200 | Success |
| 400 | Invalid request |
| 404 | Endpoint not found |
| 405 | Method not allowed |
| 409 | Missing results or configuration mismatch |
| 500 | Internal or export failure |

## Limitations

- HTTP processing is currently single-threaded.
- JSON parser currently supports flat numeric objects.
- Solver cache is lost when the server restarts.
- CSV output path is relative to the process working directory.
- FDM and FVM currently use identical discretization schemes and produce identical results for identical inputs.
- FEM algebraic residual metrics are not yet implemented.
