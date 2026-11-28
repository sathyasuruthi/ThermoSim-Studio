#ifndef THERMOSIM_MESH_HPP
#define THERMOSIM_MESH_HPP

#include <array>
#include <vector>

#include "geometry/geometry.hpp"

struct MeshNode {
    int id = -1;
    Point3D position;
};

struct TetrahedralElement {
    int id = -1;
    std::array<int, 4> nodes{};
};

struct ControlVolume {
    int id = -1;
    Point3D center;
    double volume = 0.0;

    // Structured-grid indices
    int i = -1;
    int j = -1;
    int k = -1;

    // Local cell dimensions for nonuniform meshes
    double dx = 0.0;
    double dy = 0.0;
    double dz = 0.0;
};

struct MeshStatistics {
    int nodeCount = 0;
    int elementCount = 0;
    int controlVolumeCount = 0;

    int nx = 0;
    int ny = 0;
    int nz = 0;

    double cellSize = 0.0;

    // Retained for backward compatibility.
    // These represent average grid spacing on nonuniform meshes.
    double dx = 0.0;
    double dy = 0.0;
    double dz = 0.0;

    double meshVolume = 0.0;
};

struct ComputationalMesh {
    std::vector<MeshNode> nodes;
    std::vector<TetrahedralElement> elements;
    std::vector<ControlVolume> cells;

    // Grid boundary coordinates, in millimetres.
    std::vector<double> xCoordinates;
    std::vector<double> yCoordinates;
    std::vector<double> zCoordinates;

    MeshStatistics statistics;
};

#endif
