#include "wz/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace wz {

bool Mesh::valid() const {
    if (vertices.empty() || indices.empty()) {
        return false;
    }
    return std::all_of(indices.begin(), indices.end(), [this](std::uint32_t index) {
        return index < vertices.size();
    });
}

Bounds Mesh::bounds() const {
    if (vertices.empty()) {
        return {};
    }

    Vec3 minimum = vertices.front().position;
    Vec3 maximum = vertices.front().position;
    for (const Vertex& vertex : vertices) {
        minimum.x = std::min(minimum.x, vertex.position.x);
        minimum.y = std::min(minimum.y, vertex.position.y);
        minimum.z = std::min(minimum.z, vertex.position.z);
        maximum.x = std::max(maximum.x, vertex.position.x);
        maximum.y = std::max(maximum.y, vertex.position.y);
        maximum.z = std::max(maximum.z, vertex.position.z);
    }

    Bounds result;
    result.center = (minimum + maximum) * 0.5F;
    for (const Vertex& vertex : vertices) {
        result.radius = std::max(result.radius, length(vertex.position - result.center));
    }
    return result;
}

Mesh make_cube(float size) {
    Mesh mesh;
    const float h = size * 0.5F;

    const auto quad = [&mesh](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 color) {
        const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back({a, color});
        mesh.vertices.push_back({b, color});
        mesh.vertices.push_back({c, color});
        mesh.vertices.push_back({d, color});
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    };

    quad({-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {1.0F, 0.2F, 0.2F});
    quad({h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0.2F, 1.0F, 0.2F});
    quad({-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {0.2F, 0.4F, 1.0F});
    quad({h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1.0F, 1.0F, 0.2F});
    quad({-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {1.0F, 0.2F, 1.0F});
    quad({-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0.2F, 1.0F, 1.0F});

    return mesh;
}

}
