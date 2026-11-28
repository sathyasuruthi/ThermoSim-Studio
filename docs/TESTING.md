# ThermoSim Studio - Testing Documentation

## Build Verification

Command:

cmake --build build --verbose -- -j1

Latest recorded result: SUCCESS.

## Automated Tests

Command:

ctest --test-dir build --output-on-failure

Latest recorded result: 7/7 PASS.

| Test | Result |
|---|---|
| GeometryEngineTest | PASS |
| MeshGenerationTest | PASS |
| FEMSolverTest | PASS |
| FDMSolverTest | PASS |
| FVMSolverTest | PASS |
| ResultsComparisonTest | PASS |
| AnalyticalBenchmarkTest | PASS |

## Geometry Validation

Default geometry:

- Vertex count: 72
- Triangle count: 108
- Volume: 88,000 mm3
- Surface area: 68,360 mm2

## Mesh Validation

Previously verified default mesh:

- Nodes: 3,150
- Tetrahedral elements: 8,880
- Control volumes: 1,480

Mesh volume remained 88,000 mm3 for tested target cell sizes 5.0, 2.5, 2.0 and 1.5 mm.

## Solver Validation

### FEM
- Temperature count: 3,150
- Minimum: 25 C
- Maximum: 80 C
- Average: approximately 58.5682 C
- Iterations: 114
- Converged: YES
- Energy balanced: YES

### FDM
- Temperature count: 1,480
- Minimum: approximately 29.1245 C
- Maximum: approximately 79.7054 C
- Average: approximately 60.0685 C
- Iterations: 155
- Converged: YES
- Energy balanced: YES

### FVM
- Temperature count: 1,480
- Minimum: approximately 29.1245 C
- Maximum: approximately 79.7054 C
- Average: approximately 60.0685 C
- Iterations: 155
- Converged: YES
- Energy balanced: YES

Execution times vary between runs.

## Analytical Benchmark

Generated-source RMS errors:

| Resolution | FEM RMS | FDM RMS | FVM RMS |
|---|---:|---:|---:|
| 4 cubed | 0.2630079411 | 0.3125000002 | 0.3125000002 |
| 8 cubed | 0.0657519853 | 0.0781249991 | 0.0781249991 |
| 12 cubed | 0.0292231046 | 0.0347222199 | 0.0347222199 |

These results demonstrate refinement improvement for the recorded controlled benchmark, not universal validation for arbitrary geometries.

## API Error Tests

### Export before solver execution
Expected HTTP 409.
Observed HTTP 409.
Result: PASS.

### Comparison with mismatched configurations
FEM and FVM conductivity: 205.
FDM conductivity: 150.
Expected HTTP 409.
Observed HTTP 409.
Result: PASS.

### Export with mismatched configurations
Expected HTTP 409.
Observed HTTP 409.
Result: PASS.

## CSV Export Validation

- All three solvers executed successfully.
- CSV export returned success.
- Three solver rows and three pairwise comparison rows were generated.
- FEM unavailable residual fields were blank.
- FEM energy imbalance and status fields were correctly aligned.
- FDM and FVM residual metrics were populated.
- CSV column alignment fix passed runtime verification.

## Final Recorded Results

- Build: SUCCESS
- Automated tests: 7/7 PASS
- Solver API: PASS
- Comparison API: PASS
- CSV export: PASS
- Configuration validation: PASS
- CSV alignment: PASS

Re-run tests when validating future builds.
