#include "geometry/geometry_generator.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

GeometryValidation GeometryGenerator::validate(
    const GeometryParameters& p
) {
    if (p.length <= 0 || p.width <= 0 ||
        p.baseThickness <= 0 || p.finHeight <= 0 ||
        p.finThickness <= 0 || p.finCount <= 0) {
        return {false, "All dimensions and fin count must be positive."};
    }

    if (p.finCount > 100) {
        return {false, "Fin count cannot exceed 100."};
    }

    if (p.finCount * p.finThickness > p.width) {
        return {false, "Fins exceed available base width."};
    }

    return {true, "Geometry parameters are valid."};
}

GeometryModel GeometryGenerator::generate(
    const GeometryParameters& p
) {
    const GeometryValidation validation = validate(p);

    if (!validation.valid) {
        throw std::invalid_argument(validation.message);
    }

    GeometryModel model;

    model.finCount = p.finCount;

    auto addBox = [&](double x0, double y0, double z0,
                      double x1, double y1, double z1) {

        const int start = static_cast<int>(model.vertices.size());

        model.vertices.insert(model.vertices.end(), {
            {x0,y0,z0}, {x1,y0,z0},
            {x1,y1,z0}, {x0,y1,z0},
            {x0,y0,z1}, {x1,y0,z1},
            {x1,y1,z1}, {x0,y1,z1}
        });

        const int faces[12][3] = {
            {0,2,1},{0,3,2},
            {4,5,6},{4,6,7},
            {0,1,5},{0,5,4},
            {1,2,6},{1,6,5},
            {2,3,7},{2,7,6},
            {3,0,4},{3,4,7}
        };

        for (const auto& face : faces) {
            model.triangles.push_back({
                start + face[0],
                start + face[1],
                start + face[2]
            });
        }
    };

    addBox(
        0, 0, 0,
        p.length, p.width, p.baseThickness
    );

    const double totalFinWidth =
        p.finCount * p.finThickness;

    const double gap =
        (p.width - totalFinWidth) / (p.finCount + 1);

    for (int i = 0; i < p.finCount; ++i) {

        const double y =
            gap + i * (p.finThickness + gap);

        addBox(
            0, y, p.baseThickness,
            p.length, y + p.finThickness,
            p.baseThickness + p.finHeight
        );
    }

    model.bounds.minimum = {0, 0, 0};

    model.bounds.maximum = {
        p.length,
        p.width,
        p.baseThickness + p.finHeight
    };

    model.volume =
        p.length * p.width * p.baseThickness +
        p.finCount * p.length *
        p.finThickness * p.finHeight;

    model.surfaceArea =
        2 * (p.length * p.width +
             p.length * p.baseThickness +
             p.width * p.baseThickness) +
        p.finCount * (
            2 * p.length * p.finHeight +
            2 * p.finThickness * p.finHeight +
            p.length * p.finThickness
        );

    return model;
}
