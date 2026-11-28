#ifndef THERMOSIM_GEOMETRY_GENERATOR_HPP
#define THERMOSIM_GEOMETRY_GENERATOR_HPP

#include "geometry/geometry.hpp"

class GeometryGenerator {
public:
    static GeometryValidation validate(
        const GeometryParameters& parameters
    );

    static GeometryModel generate(
        const GeometryParameters& parameters
    );
};

#endif
