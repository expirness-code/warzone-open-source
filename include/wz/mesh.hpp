#pragma once

#include "wz/math.hpp"

#include <cstdint>
#include <vector>

namespace wz {

struct Vertex {
    Vec3 position{};
    Vec3 color{};
};

struct Bounds {
    Vec3 center{};
    float radius = 0.0F;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;

    bool valid() const;
    Bounds bounds() const;
};

Mesh make_cube(float size = 1.0F);

}
