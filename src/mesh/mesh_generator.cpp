#include "mesh/mesh_generator.hpp"

#include "geometry/geometry_generator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <unordered_map>
#include <cstdint>

namespace {

struct GridKey {
    int x;
    int y;
    int z;

    bool operator==(const GridKey& other) const {
        return x == other.x &&
               y == other.y &&
               z == other.z;
    }
};

struct GridKeyHash {
    std::size_t operator()(const GridKey& key) const {
        const std::size_t h1 = std::hash<int>{}(key.x);
        const std::size_t h2 = std::hash<int>{}(key.y);
        const std::size_t h3 = std::hash<int>{}(key.z);

        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

void appendSegment(
    std::vector<double>& coordinates,
    double start,
    double end,
    double targetCellSize
) {
    const double length = end - start;

    if (length <= 1e-12) {
        return;
    }

    const int divisions = std::max(
        1,
        static_cast<int>(std::ceil(length / targetCellSize))
    );

    for (int i = 1; i <= divisions; ++i) {
        const double coordinate =
            start + length * static_cast<double>(i) / divisions;

        coordinates.push_back(coordinate);
    }
}

std::vector<double> buildUniformCoordinates(
    double length,
    double targetCellSize
) {
    std::vector<double> coordinates{0.0};

    appendSegment(
        coordinates,
        0.0,
        length,
        targetCellSize
    );

    return coordinates;
}

std::vector<double> buildYCoordinates(
    const GeometryParameters& geometry,
    double targetCellSize
) {
    std::vector<double> coordinates{0.0};

    const double totalFinWidth =
        geometry.finCount * geometry.finThickness;

    const double gap =
        (geometry.width - totalFinWidth) /
        (geometry.finCount + 1);

    double current = 0.0;

    for (int i = 0; i < geometry.finCount; ++i) {
        const double finStart =
            gap + i * (geometry.finThickness + gap);

        const double finEnd =
            finStart + geometry.finThickness;

        appendSegment(
            coordinates,
            current,
            finStart,
            targetCellSize
        );

        appendSegment(
            coordinates,
            finStart,
            finEnd,
            targetCellSize
        );

        current = finEnd;
    }

    appendSegment(
        coordinates,
        current,
        geometry.width,
        targetCellSize
    );

    return coordinates;
}

std::vector<double> buildZCoordinates(
    const GeometryParameters& geometry,
    double targetCellSize
) {
    std::vector<double> coordinates{0.0};

    appendSegment(
        coordinates,
        0.0,
        geometry.baseThickness,
        targetCellSize
    );

    appendSegment(
        coordinates,
        geometry.baseThickness,
        geometry.baseThickness + geometry.finHeight,
        targetCellSize
    );

    return coordinates;
}

} // namespace

ComputationalMesh MeshGenerator::generate(
    const GeometryParameters& geometry,
    double targetCellSize
) {
    const auto validation =
        GeometryGenerator::validate(geometry);

    if (!validation.valid) {
        throw std::invalid_argument(validation.message);
    }

    if (!std::isfinite(targetCellSize) ||
        targetCellSize <= 0.0) {
        throw std::invalid_argument(
            "Target cell size must be positive and finite."
        );
    }

    ComputationalMesh mesh;

    mesh.xCoordinates =
        buildUniformCoordinates(
            geometry.length,
            targetCellSize
        );

    mesh.yCoordinates =
        buildYCoordinates(
            geometry,
            targetCellSize
        );

    mesh.zCoordinates =
        buildZCoordinates(
            geometry,
            targetCellSize
        );

    const int nx =
        static_cast<int>(mesh.xCoordinates.size()) - 1;

    const int ny =
        static_cast<int>(mesh.yCoordinates.size()) - 1;

    const int nz =
        static_cast<int>(mesh.zCoordinates.size()) - 1;

    if (nx <= 0 || ny <= 0 || nz <= 0) {
        throw std::runtime_error(
            "Generated grid has invalid dimensions."
        );
    }

    const long long totalGridCells =
        static_cast<long long>(nx) * ny * nz;

    constexpr long long maxCells = 200000;

    if (totalGridCells > maxCells) {
        throw std::invalid_argument(
            "Requested mesh is too dense. Increase target cell size."
        );
    }

    mesh.statistics.nx = nx;
    mesh.statistics.ny = ny;
    mesh.statistics.nz = nz;
    mesh.statistics.cellSize = targetCellSize;

    mesh.statistics.dx = geometry.length / nx;
    mesh.statistics.dy = geometry.width / ny;

    mesh.statistics.dz =
        (geometry.baseThickness + geometry.finHeight) / nz;

    std::unordered_map<GridKey, int, GridKeyHash> nodeMap;

    auto getNode = [&](int ix, int iy, int iz) -> int {
        const GridKey key{ix, iy, iz};

        const auto found = nodeMap.find(key);

        if (found != nodeMap.end()) {
            return found->second;
        }

        const int id =
            static_cast<int>(mesh.nodes.size());

        MeshNode node;

        node.id = id;

        node.position = {
            mesh.xCoordinates[ix],
            mesh.yCoordinates[iy],
            mesh.zCoordinates[iz]
        };

        mesh.nodes.push_back(node);
        nodeMap.emplace(key, id);

        return id;
    };

    const int tetraPattern[6][4] = {
        {0, 1, 3, 7},
        {0, 3, 2, 7},
        {0, 2, 6, 7},
        {0, 6, 4, 7},
        {0, 4, 5, 7},
        {0, 5, 1, 7}
    };

    const int cornerOffsets[8][3] = {
        {0, 0, 0},
        {1, 0, 0},
        {0, 1, 0},
        {1, 1, 0},
        {0, 0, 1},
        {1, 0, 1},
        {0, 1, 1},
        {1, 1, 1}
    };

    const double totalHeight =
        geometry.baseThickness + geometry.finHeight;

    const double totalFinWidth =
        geometry.finCount * geometry.finThickness;

    const double gap =
        (geometry.width - totalFinWidth) /
        (geometry.finCount + 1);

    for (int k = 0; k < nz; ++k) {
        const double z0 = mesh.zCoordinates[k];
        const double z1 = mesh.zCoordinates[k + 1];
        const double cz = 0.5 * (z0 + z1);

        for (int j = 0; j < ny; ++j) {
            const double y0 = mesh.yCoordinates[j];
            const double y1 = mesh.yCoordinates[j + 1];
            const double cy = 0.5 * (y0 + y1);

            bool solid = cz < geometry.baseThickness;

            if (!solid && cz < totalHeight) {
                for (int fin = 0; fin < geometry.finCount; ++fin) {
                    const double finStart =
                        gap + fin *
                        (geometry.finThickness + gap);

                    const double finEnd =
                        finStart + geometry.finThickness;

                    if (cy >= finStart && cy <= finEnd) {
                        solid = true;
                        break;
                    }
                }
            }

            if (!solid) {
                continue;
            }

            for (int i = 0; i < nx; ++i) {
                const double x0 = mesh.xCoordinates[i];
                const double x1 = mesh.xCoordinates[i + 1];

                const double dx = x1 - x0;
                const double dy = y1 - y0;
                const double dz = z1 - z0;

                const double cx = 0.5 * (x0 + x1);

                std::array<int, 8> nodeIds{};

                for (int c = 0; c < 8; ++c) {
                    nodeIds[c] = getNode(
                        i + cornerOffsets[c][0],
                        j + cornerOffsets[c][1],
                        k + cornerOffsets[c][2]
                    );
                }

                for (int t = 0; t < 6; ++t) {
                    TetrahedralElement element;

                    element.id =
                        static_cast<int>(mesh.elements.size());

                    for (int n = 0; n < 4; ++n) {
                        element.nodes[n] =
                            nodeIds[tetraPattern[t][n]];
                    }

                    mesh.elements.push_back(element);
                }

                const double volume = dx * dy * dz;

                ControlVolume cell;

                cell.id =
                    static_cast<int>(mesh.cells.size());

                cell.center = {cx, cy, cz};
                cell.volume = volume;

                cell.i = i;
                cell.j = j;
                cell.k = k;

                cell.dx = dx;
                cell.dy = dy;
                cell.dz = dz;

                mesh.cells.push_back(cell);

                mesh.statistics.meshVolume += volume;
            }
        }
    }

    mesh.statistics.nodeCount =
        static_cast<int>(mesh.nodes.size());

    mesh.statistics.elementCount =
        static_cast<int>(mesh.elements.size());

    mesh.statistics.controlVolumeCount =
        static_cast<int>(mesh.cells.size());

    if (!validate(mesh)) {
        throw std::runtime_error(
            "Generated mesh failed validation."
        );
    }

    return mesh;
}

bool MeshGenerator::validate(
    const ComputationalMesh& mesh
) {
    if (mesh.nodes.empty() ||
        mesh.elements.empty() ||
        mesh.cells.empty()) {
        return false;
    }

    const int nx = mesh.statistics.nx;
    const int ny = mesh.statistics.ny;
    const int nz = mesh.statistics.nz;

    if (nx <= 0 || ny <= 0 || nz <= 0) {
        return false;
    }

    if (mesh.xCoordinates.size() !=
            static_cast<std::size_t>(nx + 1) ||
        mesh.yCoordinates.size() !=
            static_cast<std::size_t>(ny + 1) ||
        mesh.zCoordinates.size() !=
            static_cast<std::size_t>(nz + 1)) {
        return false;
    }

    // Validate all structured-grid coordinates.
    for (const auto* coordinates : {
        &mesh.xCoordinates,
        &mesh.yCoordinates,
        &mesh.zCoordinates
    }) {
        for (std::size_t i = 0;
             i < coordinates->size(); ++i) {

            if (!std::isfinite((*coordinates)[i])) {
                return false;
            }

            if (i > 0 &&
                (*coordinates)[i] <= (*coordinates)[i - 1]) {
                return false;
            }
        }
    }

    // Calculate bounding-box volume for scale-aware checks.
    const double length =
        mesh.xCoordinates.back() -
        mesh.xCoordinates.front();

    const double width =
        mesh.yCoordinates.back() -
        mesh.yCoordinates.front();

    const double height =
        mesh.zCoordinates.back() -
        mesh.zCoordinates.front();

    const double boundingVolume = length * width * height;

    if (!std::isfinite(boundingVolume) ||
        boundingVolume <= 0.0) {
        return false;
    }

    // Validate mesh nodes.
    for (std::size_t i = 0; i < mesh.nodes.size(); ++i) {
        const auto& node = mesh.nodes[i];

        if (node.id != static_cast<int>(i)) {
            return false;
        }

        const auto& p = node.position;

        if (!std::isfinite(p.x) ||
            !std::isfinite(p.y) ||
            !std::isfinite(p.z)) {
            return false;
        }
    }

    // Validate tetrahedral elements and calculate their volume.
    double totalTetraVolume = 0.0;

    const double minimumTetraVolume =
        boundingVolume * 1e-14;

    for (std::size_t i = 0;
         i < mesh.elements.size(); ++i) {

        const auto& element = mesh.elements[i];

        if (element.id != static_cast<int>(i)) {
            return false;
        }

        for (int a = 0; a < 4; ++a) {
            if (element.nodes[a] < 0 ||
                element.nodes[a] >=
                    static_cast<int>(mesh.nodes.size())) {
                return false;
            }

            for (int b = a + 1; b < 4; ++b) {
                if (element.nodes[a] == element.nodes[b]) {
                    return false;
                }
            }
        }

        const auto& p0 =
            mesh.nodes[element.nodes[0]].position;

        const auto& p1 =
            mesh.nodes[element.nodes[1]].position;

        const auto& p2 =
            mesh.nodes[element.nodes[2]].position;

        const auto& p3 =
            mesh.nodes[element.nodes[3]].position;

        const double ax = p1.x - p0.x;
        const double ay = p1.y - p0.y;
        const double az = p1.z - p0.z;

        const double bx = p2.x - p0.x;
        const double by = p2.y - p0.y;
        const double bz = p2.z - p0.z;

        const double cx = p3.x - p0.x;
        const double cy = p3.y - p0.y;
        const double cz = p3.z - p0.z;

        const double determinant =
            ax * (by * cz - bz * cy)
          - ay * (bx * cz - bz * cx)
          + az * (bx * cy - by * cx);

        const double tetraVolume =
            std::abs(determinant) / 6.0;

        if (!std::isfinite(tetraVolume) ||
            tetraVolume <= minimumTetraVolume) {
            return false;
        }

        totalTetraVolume += tetraVolume;
    }

    // Validate control volumes and structured-grid uniqueness.
    const std::size_t gridCellCount =
        static_cast<std::size_t>(nx) *
        static_cast<std::size_t>(ny) *
        static_cast<std::size_t>(nz);

    std::vector<unsigned char> occupied(gridCellCount, 0);

    double totalCellVolume = 0.0;

    for (std::size_t i = 0; i < mesh.cells.size(); ++i) {
        const auto& cell = mesh.cells[i];

        if (cell.id != static_cast<int>(i) ||
            !std::isfinite(cell.volume) ||
            cell.volume <= 0.0 ||
            !std::isfinite(cell.center.x) ||
            !std::isfinite(cell.center.y) ||
            !std::isfinite(cell.center.z) ||
            !std::isfinite(cell.dx) ||
            !std::isfinite(cell.dy) ||
            !std::isfinite(cell.dz) ||
            cell.i < 0 || cell.i >= nx ||
            cell.j < 0 || cell.j >= ny ||
            cell.k < 0 || cell.k >= nz ||
            cell.dx <= 0.0 ||
            cell.dy <= 0.0 ||
            cell.dz <= 0.0) {
            return false;
        }

        const std::size_t cellIndex =
            (static_cast<std::size_t>(cell.k) * ny +
             static_cast<std::size_t>(cell.j)) * nx +
             static_cast<std::size_t>(cell.i);

        if (occupied[cellIndex] != 0) {
            return false;
        }

        occupied[cellIndex] = 1;

        const double expectedDx =
            mesh.xCoordinates[cell.i + 1] -
            mesh.xCoordinates[cell.i];

        const double expectedDy =
            mesh.yCoordinates[cell.j + 1] -
            mesh.yCoordinates[cell.j];

        const double expectedDz =
            mesh.zCoordinates[cell.k + 1] -
            mesh.zCoordinates[cell.k];

        const double expectedX =
            0.5 * (
                mesh.xCoordinates[cell.i] +
                mesh.xCoordinates[cell.i + 1]
            );

        const double expectedY =
            0.5 * (
                mesh.yCoordinates[cell.j] +
                mesh.yCoordinates[cell.j + 1]
            );

        const double expectedZ =
            0.5 * (
                mesh.zCoordinates[cell.k] +
                mesh.zCoordinates[cell.k + 1]
            );

        const auto approximatelyEqual =
            [](double a, double b) {
                return std::abs(a - b) <=
                    1e-9 * std::max({
                        1.0, std::abs(a), std::abs(b)
                    });
            };

        if (!approximatelyEqual(cell.dx, expectedDx) ||
            !approximatelyEqual(cell.dy, expectedDy) ||
            !approximatelyEqual(cell.dz, expectedDz) ||
            !approximatelyEqual(cell.center.x, expectedX) ||
            !approximatelyEqual(cell.center.y, expectedY) ||
            !approximatelyEqual(cell.center.z, expectedZ)) {
            return false;
        }

        const double expectedVolume =
            expectedDx * expectedDy * expectedDz;

        if (!approximatelyEqual(cell.volume, expectedVolume)) {
            return false;
        }

        totalCellVolume += cell.volume;
    }

    // Check accumulated volume consistency.
    const double volumeTolerance =
        1e-9 * std::max(1.0, totalCellVolume);

    if (!std::isfinite(mesh.statistics.meshVolume) ||
        mesh.statistics.meshVolume <= 0.0 ||
        std::abs(totalCellVolume -
                 mesh.statistics.meshVolume) > volumeTolerance) {
        return false;
    }

    // The six tetrahedra should exactly fill each hexahedral cell.
    if (std::abs(totalTetraVolume -
                 totalCellVolume) > volumeTolerance) {
        return false;
    }

    // Check stored statistics against actual data.
    if (mesh.statistics.nodeCount !=
            static_cast<int>(mesh.nodes.size()) ||
        mesh.statistics.elementCount !=
            static_cast<int>(mesh.elements.size()) ||
        mesh.statistics.controlVolumeCount !=
            static_cast<int>(mesh.cells.size())) {
        return false;
    }

    return true;
}

