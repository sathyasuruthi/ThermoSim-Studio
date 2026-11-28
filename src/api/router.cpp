#include "api/router.hpp"
#include "api/json.hpp"

#include "geometry/geometry_generator.hpp"
#include "mesh/mesh_generator.hpp"

#include "solvers/fem.hpp"
#include "solvers/fdm.hpp"
#include "solvers/fvm.hpp"

#include "results/comparison.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace {

struct CachedResults {
    FEMResult fem;
    FDMResult fdm;
    FVMResult fvm;

    std::string femConfiguration;
    std::string fdmConfiguration;
    std::string fvmConfiguration;

    bool femAvailable = false;
    bool fdmAvailable = false;
    bool fvmAvailable = false;
};

CachedResults cache;

std::string number(double value) {
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

std::string successResponse(const std::string& data) {
    return "{\"success\":true,\"data\":" + data + "}";
}

std::string errorResponse(const std::string& message) {
    return "{\"success\":false,\"message\":\"" +
           Json::escape(message) + "\"}";
}

int getInteger(
    const Json::Object& object,
    const std::string& key,
    int defaultValue
) {
    const double value = Json::getNumber(
        object, key, defaultValue
    );

    if (!std::isfinite(value) ||
        std::floor(value) != value ||
        value < 1 ||
        value > 100000) {
        throw std::invalid_argument(
            "Invalid integer parameter: " + key
        );
    }

    return static_cast<int>(value);
}

GeometryParameters geometryParameters(
    const Json::Object& object
) {
    GeometryParameters parameters;

    parameters.length =
        Json::getNumber(object, "length", parameters.length);

    parameters.width =
        Json::getNumber(object, "width", parameters.width);

    parameters.baseThickness =
        Json::getNumber(
            object, "baseThickness", parameters.baseThickness
        );

    parameters.finHeight =
        Json::getNumber(
            object, "finHeight", parameters.finHeight
        );

    parameters.finThickness =
        Json::getNumber(
            object, "finThickness", parameters.finThickness
        );

    parameters.finCount = getInteger(
        object, "finCount", parameters.finCount
    );

    return parameters;
}

FEMParameters femParameters(const Json::Object& object) {
    FEMParameters p;

    p.conductivity = Json::getNumber(
        object, "conductivity", p.conductivity
    );

    p.hotTemperature = Json::getNumber(
        object, "hotTemperature", p.hotTemperature
    );

    p.coldTemperature = Json::getNumber(
        object, "coldTemperature", p.coldTemperature
    );

    p.heatGeneration = Json::getNumber(
        object, "heatGeneration", p.heatGeneration
    );

    p.tolerance = Json::getNumber(
        object, "tolerance", p.tolerance
    );

    p.maxIterations = getInteger(
        object, "maxIterations", p.maxIterations
    );

    return p;
}

FDMParameters fdmParameters(const Json::Object& object) {
    FDMParameters p;

    p.conductivity = Json::getNumber(
        object, "conductivity", p.conductivity
    );

    p.hotTemperature = Json::getNumber(
        object, "hotTemperature", p.hotTemperature
    );

    p.coldTemperature = Json::getNumber(
        object, "coldTemperature", p.coldTemperature
    );

    p.heatGeneration = Json::getNumber(
        object, "heatGeneration", p.heatGeneration
    );

    p.tolerance = Json::getNumber(
        object, "tolerance", p.tolerance
    );

    p.maxIterations = getInteger(
        object, "maxIterations", p.maxIterations
    );

    p.relaxationFactor = Json::getNumber(
        object, "relaxationFactor", p.relaxationFactor
    );

    return p;
}

FVMParameters fvmParameters(const Json::Object& object) {
    FVMParameters p;

    p.conductivity = Json::getNumber(
        object, "conductivity", p.conductivity
    );

    p.hotTemperature = Json::getNumber(
        object, "hotTemperature", p.hotTemperature
    );

    p.coldTemperature = Json::getNumber(
        object, "coldTemperature", p.coldTemperature
    );

    p.heatGeneration = Json::getNumber(
        object, "heatGeneration", p.heatGeneration
    );

    p.tolerance = Json::getNumber(
        object, "tolerance", p.tolerance
    );

    p.maxIterations = getInteger(
        object, "maxIterations", p.maxIterations
    );

    p.relaxationFactor = Json::getNumber(
        object, "relaxationFactor", p.relaxationFactor
    );

    return p;
}

ComputationalMesh createMesh(
    const GeometryParameters& geometry,
    const Json::Object& object
) {
    const double cellSize = Json::getNumber(
        object, "cellSize", 5.0
    );

    if (!std::isfinite(cellSize) || cellSize <= 0.0) {
        throw std::invalid_argument(
            "cellSize must be positive and finite."
        );
    }

    return MeshGenerator::generate(geometry, cellSize);
}

std::string simulationConfiguration(
    const GeometryParameters& geometry,
    const Json::Object& object
) {
    const FEMParameters parameters = femParameters(object);

    const double cellSize = Json::getNumber(
        object, "cellSize", 5.0
    );

    std::ostringstream signature;
    signature << std::setprecision(17)
        << geometry.length << '|'
        << geometry.width << '|'
        << geometry.baseThickness << '|'
        << geometry.finHeight << '|'
        << geometry.finThickness << '|'
        << geometry.finCount << '|'
        << cellSize << '|'
        << parameters.conductivity << '|'
        << parameters.hotTemperature << '|'
        << parameters.coldTemperature << '|'
        << parameters.heatGeneration;

    return signature.str();
}

std::string visualizationJSON(
    const ComputationalMesh& mesh,
    const std::vector<double>& temperatures,
    bool nodal
) {
    std::ostringstream output;
    output << std::setprecision(12);

    if (nodal) {
        if (mesh.nodes.size() != temperatures.size()) {
            throw std::runtime_error(
                "FEM node and temperature counts do not match."
            );
        }

        output << "{\"type\":\"fem\",\"points\":[";

        for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
            if (i > 0) output << ',';

            const auto& p = mesh.nodes[i].position;

            output << '[' << p.x << ',' << p.y << ',' << p.z << ']';
        }

        output << "],\"elements\":[";

        for (std::size_t i = 0; i < mesh.elements.size(); ++i) {
            if (i > 0) output << ',';

            const auto& e = mesh.elements[i];

            output << '['
                   << e.nodes[0] << ','
                   << e.nodes[1] << ','
                   << e.nodes[2] << ','
                   << e.nodes[3] << ']';
        }

        output << "],\"temperatures\":[";

        for (std::size_t i = 0; i < temperatures.size(); ++i) {
            if (i > 0) output << ',';
            output << temperatures[i];
        }

        output << "]}";
    }
    else {
        if (mesh.cells.size() != temperatures.size()) {
            throw std::runtime_error(
                "Cell and temperature counts do not match."
            );
        }

        output << "{\"type\":\"cell\",\"cells\":[";

        for (std::size_t i = 0; i < mesh.cells.size(); ++i) {
            if (i > 0) output << ',';

            const auto& cell = mesh.cells[i];

            output << '['
                   << cell.center.x << ','
                   << cell.center.y << ','
                   << cell.center.z << ','
                   << cell.dx << ','
                   << cell.dy << ','
                   << cell.dz << ','
                   << temperatures[i] << ']';
        }

        output << "],\"temperatures\":[";

        for (std::size_t i = 0; i < temperatures.size(); ++i) {
            if (i > 0) output << ',';
            output << temperatures[i];
        }

        output << "]}";
    }

    return output.str();
}

std::string metricsJSON(
    const std::vector<double>& temperatures,
    const ComputationalMesh& mesh,
    bool nodal,
    double executionTime,
    double residual,
    double temperatureChangeResidual,
    double algebraicResidual,
    double algebraicResidualL2,
    double relativeResidual,
    double energyImbalance,
    bool algebraicResidualAvailable,
    int iterations,
    bool converged,
    bool energyBalanced
) {
    if (temperatures.empty()) {
        throw std::runtime_error("Solver returned no temperatures.");
    }

    double minimum = temperatures.front();
    double maximum = temperatures.front();
    double sum = 0.0;

    for (double value : temperatures) {
        minimum = std::min(minimum, value);
        maximum = std::max(maximum, value);
        sum += value;
    }

    const double average =
        sum / static_cast<double>(temperatures.size());

    std::ostringstream output;

    output << std::setprecision(12)
           << "{\"temperatureCount\":" << temperatures.size()
           << ",\"minimumTemperature\":" << minimum
           << ",\"maximumTemperature\":" << maximum
           << ",\"averageTemperature\":" << average
           << ",\"executionTimeMs\":" << executionTime
           << ",\"residual\":" << residual
           << ",\"temperatureChangeResidual\":"
           << (algebraicResidualAvailable ? number(temperatureChangeResidual) : "null")
           << ",\"algebraicResidual\":"
           << (algebraicResidualAvailable ? number(algebraicResidual) : "null")
           << ",\"algebraicResidualL2\":"
           << (algebraicResidualAvailable ? number(algebraicResidualL2) : "null")
           << ",\"relativeResidual\":"
           << (algebraicResidualAvailable ? number(relativeResidual) : "null")
           << ",\"energyImbalance\":" << number(energyImbalance)
           << ",\"iterations\":" << iterations
           << ",\"converged\":" << (converged ? "true" : "false")
           << ",\"energyBalanced\":" << (energyBalanced ? "true" : "false")
           << ",\"temperatures\":[";

    for (std::size_t i = 0; i < temperatures.size(); ++i) {
        if (i > 0) output << ',';
        output << temperatures[i];
    }

    output << "],\"visualization\":"
           << visualizationJSON(mesh, temperatures, nodal)
           << '}';

    return output.str();
}

}

HttpResponse ApiRouter::handle(const HttpRequest& request) {
    try {
        if (request.method == "GET" &&
            request.path == "/api/health") {

            return {
                200,
                R"({"success":true,"application":"ThermoSim Studio","status":"running","version":"1.0.0"})"
            };
        }

        if (request.method == "GET" &&
            request.path == "/api/results/comparison") {

            if (!cache.femAvailable ||
                !cache.fdmAvailable ||
                !cache.fvmAvailable) {

                return {
                    409,
                    errorResponse(
                        "Run FEM, FDM and FVM before requesting comparison."
                    )
                };
            }

            if (
                cache.femConfiguration != cache.fdmConfiguration ||
                cache.femConfiguration != cache.fvmConfiguration
            ) {
                return {
                    409,
                    errorResponse(
                        "Solver results use different geometry, mesh, or physical simulation parameters. Run all three solvers with identical inputs."
                    )
                };
            }

            const ComparisonReport report =
                ComparisonEngine::compare(
                    cache.fem,
                    cache.fdm,
                    cache.fvm
                );

            std::ostringstream output;

            output << "{\"fastestSolver\":\""
                   << Json::escape(report.fastestSolver)
                   << "\",\"lowestResidualSolver\":\""
                   << Json::escape(report.lowestResidualSolver)
                   << "\",\"lowestEnergyImbalanceSolver\":\""
                   << Json::escape(
                       report.lowestEnergyImbalanceSolver
                   )
                   << "\",\"solvers\":[";

            for (std::size_t i = 0;
                 i < report.solvers.size(); ++i) {

                if (i > 0) output << ',';

                const auto& s = report.solvers[i];

                output << "{\"name\":\""
                       << Json::escape(s.solverName)
                       << "\",\"averageTemperature\":"
                       << number(s.averageTemperature)
                       << ",\"minimumTemperature\":"
                       << number(s.minimumTemperature)
                       << ",\"maximumTemperature\":"
                       << number(s.maximumTemperature)
                       << ",\"executionTimeMs\":"
                       << number(s.executionTimeMs)
                       << ",\"residual\":"
                       << number(s.residual)
                       << ",\"temperatureChangeResidual\":"
                       << (s.algebraicResidualAvailable ? number(s.temperatureChangeResidual) : "null")
                       << ",\"algebraicResidual\":"
                       << (s.algebraicResidualAvailable ? number(s.algebraicResidual) : "null")
                       << ",\"algebraicResidualL2\":"
                       << (s.algebraicResidualAvailable ? number(s.algebraicResidualL2) : "null")
                       << ",\"relativeResidual\":"
                       << (s.algebraicResidualAvailable ? number(s.relativeResidual) : "null")
                       << ",\"iterations\":" << s.iterations
                       << ",\"energyImbalance\":"
                       << number(s.energyImbalance)
                       << ",\"converged\":"
                       << (s.converged ? "true" : "false")
                       << ",\"energyBalanced\":"
                       << (s.energyBalanced ? "true" : "false")
                       << '}';
            }

            output << "],\"differences\":[";

            for (std::size_t i = 0;
                 i < report.differences.size(); ++i) {

                if (i > 0) output << ',';

                const auto& d = report.differences[i];

                output << "{\"solverA\":\""
                       << Json::escape(d.solverA)
                       << "\",\"solverB\":\""
                       << Json::escape(d.solverB)
                       << "\",\"averageTemperatureDifference\":"
                       << number(
                           d.averageTemperatureDifference
                       )
                       << ",\"differencePercent\":"
                       << number(
                           d.averageTemperatureDifferencePercent
                       )
                       << '}';
            }

            output << "]}";

            return {200, successResponse(output.str())};
        }

        if (request.path == "/api/results/export") {

            if (request.method != "GET") {
                return {
                    405,
                    errorResponse("Method not allowed.")
                };
            }

            if (!cache.femAvailable ||
                !cache.fdmAvailable ||
                !cache.fvmAvailable) {

                return {
                    409,
                    errorResponse(
                        "Run FEM, FDM and FVM before exporting comparison."
                    )
                };
            }

            if (
                cache.femConfiguration != cache.fdmConfiguration ||
                cache.femConfiguration != cache.fvmConfiguration
            ) {
                return {
                    409,
                    errorResponse(
                        "Solver configurations do not match."
                    )
                };
            }

            const ComparisonReport report =
                ComparisonEngine::compare(
                    cache.fem,
                    cache.fdm,
                    cache.fvm
                );

            const std::string outputPath =
                "data/results/solver_comparison.csv";

            std::string errorMessage;

            if (!ComparisonEngine::exportCSV(
                    report,
                    outputPath,
                    errorMessage
                )) {

                return {
                    500,
                    errorResponse(errorMessage)
                };
            }

            std::ostringstream output;

            output << "{\"file\":\""
                   << Json::escape(outputPath)
                   << "\",\"message\":\"CSV exported successfully.\"}";

            return {
                200,
                successResponse(output.str())
            };
        }
        if (request.method != "POST") {
            return {
                405,
                errorResponse("Method not allowed.")
            };
        }

        Json::Object object;
        std::string parseError;

        if (!Json::parseObject(
                request.body,
                object,
                parseError
            )) {

            return {
                400,
                errorResponse(parseError)
            };
        }

        if (request.path == "/api/geometry/generate") {

            const GeometryParameters parameters =
                geometryParameters(object);

            const GeometryValidation validation =
                GeometryGenerator::validate(parameters);

            if (!validation.valid) {
                return {
                    400,
                    errorResponse(validation.message)
                };
            }

            const GeometryModel geometry =
                GeometryGenerator::generate(parameters);

            std::ostringstream output;

            output << std::setprecision(12)
                   << "{\"vertexCount\":" << geometry.vertices.size()
                   << ",\"triangleCount\":" << geometry.triangles.size()
                   << ",\"volume\":" << geometry.volume
                   << ",\"surfaceArea\":" << geometry.surfaceArea
                   << ",\"finCount\":" << geometry.finCount
                   << ",\"bounds\":{\"minimum\":{\"x\":"
                   << geometry.bounds.minimum.x
                   << ",\"y\":" << geometry.bounds.minimum.y
                   << ",\"z\":" << geometry.bounds.minimum.z
                   << "},\"maximum\":{\"x\":"
                   << geometry.bounds.maximum.x
                   << ",\"y\":" << geometry.bounds.maximum.y
                   << ",\"z\":" << geometry.bounds.maximum.z
                   << "}}}";

            return {200, successResponse(output.str())};
        }

        if (request.path == "/api/mesh/generate") {

            const GeometryParameters geometry =
                geometryParameters(object);

            const GeometryValidation validation =
                GeometryGenerator::validate(geometry);

            if (!validation.valid) {
                return {400, errorResponse(validation.message)};
            }

            const ComputationalMesh mesh =
                createMesh(geometry, object);

            std::ostringstream output;

            output << "{\"nodeCount\":"
                   << mesh.statistics.nodeCount
                   << ",\"elementCount\":"
                   << mesh.statistics.elementCount
                   << ",\"controlVolumeCount\":"
                   << mesh.statistics.controlVolumeCount
                   << ",\"nx\":" << mesh.statistics.nx
                   << ",\"ny\":" << mesh.statistics.ny
                   << ",\"nz\":" << mesh.statistics.nz
                   << ",\"meshVolume\":"
                   << number(mesh.statistics.meshVolume)
                   << "}";

            return {200, successResponse(output.str())};
        }

        if (request.path == "/api/thermal/fem") {

            const GeometryParameters geometry =
                geometryParameters(object);

            const auto validation =
                GeometryGenerator::validate(geometry);

            if (!validation.valid) {
                return {400, errorResponse(validation.message)};
            }

            const auto mesh = createMesh(geometry, object);

            const FEMResult result = FEMSolver::solve(
                mesh,
                femParameters(object)
            );

            cache.fem = result;
            cache.femConfiguration =
                simulationConfiguration(geometry, object);
            cache.femAvailable = true;

            return {
                200,
                successResponse(
                    metricsJSON(
                        result.nodalTemperatures,
                        mesh,
                        true,
                        result.executionTimeMs,
                        result.residual, 0.0, result.algebraicResidual, result.algebraicResidualL2, result.relativeResidual, result.energyImbalance, true, result.iterations, result.converged, result.energyBalanced
                    )
                )
            };
        }

        if (request.path == "/api/thermal/fdm") {

            const GeometryParameters geometry =
                geometryParameters(object);

            const auto validation =
                GeometryGenerator::validate(geometry);

            if (!validation.valid) {
                return {400, errorResponse(validation.message)};
            }

            const auto mesh = createMesh(geometry, object);

            const FDMResult result = FDMSolver::solve(
                mesh,
                fdmParameters(object)
            );

            cache.fdm = result;
            cache.fdmConfiguration =
                simulationConfiguration(geometry, object);
            cache.fdmAvailable = true;

            return {
                200,
                successResponse(
                    metricsJSON(
                        result.cellTemperatures,
                        mesh,
                        false,
                        result.executionTimeMs,
                        result.residual, result.temperatureChangeResidual, result.algebraicResidual, result.algebraicResidualL2, result.relativeResidual, result.energyImbalance, true, result.iterations, result.converged, result.energyBalanced
                    )
                )
            };
        }

        if (request.path == "/api/thermal/fvm") {

            const GeometryParameters geometry =
                geometryParameters(object);

            const auto validation =
                GeometryGenerator::validate(geometry);

            if (!validation.valid) {
                return {400, errorResponse(validation.message)};
            }

            const auto mesh = createMesh(geometry, object);

            const FVMResult result = FVMSolver::solve(
                mesh,
                fvmParameters(object)
            );

            cache.fvm = result;
            cache.fvmConfiguration =
                simulationConfiguration(geometry, object);
            cache.fvmAvailable = true;

            return {
                200,
                successResponse(
                    metricsJSON(
                        result.cellTemperatures,
                        mesh,
                        false,
                        result.executionTimeMs,
                        result.residual, result.temperatureChangeResidual, result.algebraicResidual, result.algebraicResidualL2, result.relativeResidual, result.energyImbalance, true, result.iterations, result.converged, result.energyBalanced
                    )
                )
            };
        }

        return {
            404,
            errorResponse("Endpoint not found.")
        };

    } catch (const std::exception& error) {
        return {
            400,
            errorResponse(error.what())
        };
    }
}

