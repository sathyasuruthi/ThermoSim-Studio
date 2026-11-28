#ifndef THERMOSIM_GEOMETRY_HPP
#define THERMOSIM_GEOMETRY_HPP

#include <vector>
#include <array>
#include <string>

struct Point3D {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct BoundingBox {
    Point3D minimum;
    Point3D maximum;
};

struct GeometryParameters {
    double length = 100.0;
    double width = 80.0;
    double baseThickness = 5.0;
    double finHeight = 30.0;
    double finThickness = 2.0;
    int finCount = 8;
};

struct GeometryModel {
    std::vector<Point3D> vertices;
    std::vector<std::array<int, 3>> triangles;
    BoundingBox bounds;
    double volume = 0.0;
    double surfaceArea = 0.0;
    int finCount = 0;
};

struct GeometryValidation {
    bool valid = false;
    std::string message;
};

#endif
