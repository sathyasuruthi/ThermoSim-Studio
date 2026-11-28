cmake_minimum_required(VERSION 3.20)

project(ThermoSimStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(ThermoSimStudio
    src/main.cpp
    src/api/server.cpp
    src/api/router.cpp
    src/api/json.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fem.cpp
    src/solvers/fdm.cpp
    src/solvers/fvm.cpp
    src/results/comparison.cpp
)

target_include_directories(ThermoSimStudio PRIVATE include)

add_executable(GeometryTests
    tests/geometry_tests.cpp
    src/geometry/geometry_generator.cpp
)
target_include_directories(GeometryTests PRIVATE include)

add_executable(MeshTests
    tests/mesh_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
)
target_include_directories(MeshTests PRIVATE include)

add_executable(FEMTests
    tests/fem_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fem.cpp
)
target_include_directories(FEMTests PRIVATE include)

add_executable(FDMTests
    tests/fdm_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fdm.cpp
)
target_include_directories(FDMTests PRIVATE include)

add_executable(FVMTests
    tests/fvm_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fvm.cpp
)
target_include_directories(FVMTests PRIVATE include)

add_executable(ResultsTests
    tests/results_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fem.cpp
    src/solvers/fdm.cpp
    src/solvers/fvm.cpp
    src/results/comparison.cpp
)
target_include_directories(ResultsTests PRIVATE include)


add_executable(AnalyticalBenchmarkTests
    tests/analytical_benchmark_tests.cpp
    src/geometry/geometry_generator.cpp
    src/mesh/mesh_generator.cpp
    src/solvers/fem.cpp
    src/solvers/fdm.cpp
    src/solvers/fvm.cpp
)
target_include_directories(AnalyticalBenchmarkTests PRIVATE include)
if(WIN32)
    target_link_libraries(ThermoSimStudio PRIVATE ws2_32)
elseif(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(ThermoSimStudio PRIVATE Threads::Threads)
endif()

if(MSVC)
    foreach(target
        ThermoSimStudio GeometryTests MeshTests
        FEMTests FDMTests FVMTests ResultsTests AnalyticalBenchmarkTests
    )
        target_compile_options(${target} PRIVATE /W4)
    endforeach()
else()
    foreach(target
        ThermoSimStudio GeometryTests MeshTests
        FEMTests FDMTests FVMTests ResultsTests AnalyticalBenchmarkTests
    )
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endforeach()
endif()

enable_testing()

add_test(NAME GeometryEngineTest COMMAND GeometryTests)
add_test(NAME MeshGenerationTest COMMAND MeshTests)
add_test(NAME FEMSolverTest COMMAND FEMTests)
add_test(NAME FDMSolverTest COMMAND FDMTests)
add_test(NAME FVMSolverTest COMMAND FVMTests)
add_test(NAME ResultsComparisonTest COMMAND ResultsTests)

add_test(
    NAME AnalyticalBenchmarkTest
    COMMAND AnalyticalBenchmarkTests
)
