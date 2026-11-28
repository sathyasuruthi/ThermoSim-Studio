#ifndef THERMOSIM_MESH_GENERATOR_HPP
#define THERMOSIM_MESH_GENERATOR_HPP

#include "geometry/geometry.hpp"
#include "mesh/mesh.hpp"

class MeshGenerator {
public:
    static ComputationalMesh generate(
        const GeometryParameters& geometry,
        double targetCellSize
    );

    static bool validate(
        const ComputationalMesh& mesh
    );
};

#endif
