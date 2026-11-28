#include "geometry/geometry.hpp"
#include "geometry/geometry_generator.hpp"
#include "mesh/mesh_generator.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

int main() {
    try {
        GeometryParameters geometry;

        const auto model = GeometryGenerator::generate(geometry);
        const double actualVolume = model.volume;

        const std::vector<double> cellSizes = {
            5.0, 2.5, 2.0, 1.5
        };

        std::cout << std::fixed << std::setprecision(6);
        std::cout << "MESH VOLUME CONVERGENCE STUDY\n";
        std::cout << "Analytical Geometry Volume: "
                  << actualVolume << " mm3\n\n";

        std::cout
            << "CellSize\tMeshVolume\tError(%)\tCells\n";

        for (double size : cellSizes) {
            const ComputationalMesh mesh =
                MeshGenerator::generate(geometry, size);

            if (!MeshGenerator::validate(mesh)) {
                throw std::runtime_error(
                    "Mesh validation failed."
                );
            }

            const double meshVolume =
                mesh.statistics.meshVolume;

            const double errorPercent =
                std::abs(meshVolume - actualVolume)
                / actualVolume * 100.0;

            std::cout
                << size << "\t\t"
                << meshVolume << "\t"
                << errorPercent << "\t"
                << mesh.statistics.controlVolumeCount
                << '\n';
        }

        std::cout << "\nMESH CONVERGENCE STUDY: COMPLETED\n";

    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
