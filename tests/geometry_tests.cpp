#include "geometry/geometry_generator.hpp"

#include <iostream>
#include <cmath>

int main() {

    GeometryParameters parameters;

    GeometryValidation validation =
        GeometryGenerator::validate(parameters);

    if (!validation.valid) {
        std::cerr << "FAIL: " << validation.message << '\n';
        return 1;
    }

    GeometryModel model =
        GeometryGenerator::generate(parameters);

    if (model.vertices.empty() || model.triangles.empty()) {
        std::cerr << "FAIL: Geometry generation failed.\n";
        return 1;
    }

    if (model.finCount != parameters.finCount) {
        std::cerr << "FAIL: Fin count mismatch.\n";
        return 1;
    }

    if (std::abs(model.bounds.maximum.x - parameters.length) > 1e-9) {
        std::cerr << "FAIL: Bounding box mismatch.\n";
        return 1;
    }

    std::cout << "Geometry Engine Test: PASS\n";
    std::cout << "Vertices: " << model.vertices.size() << '\n';
    std::cout << "Triangles: " << model.triangles.size() << '\n';
    std::cout << "Fin Count: " << model.finCount << '\n';
    std::cout << "Volume: " << model.volume << " mm3\n";

    return 0;
}
