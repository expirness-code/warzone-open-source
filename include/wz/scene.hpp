#pragma once

#include "wz/mesh.hpp"

#include <memory>
#include <vector>

namespace wz {

struct Entity {
    std::shared_ptr<const Mesh> mesh;
    Vec3 position{};
    float rotation_y = 0.0F;
    Vec3 scale{1.0F, 1.0F, 1.0F};
    bool visible = true;

    Mat4 model() const;
};

class Scene {
public:
    void add_entity(Entity entity);
    std::vector<Entity>& entities();
    const std::vector<Entity>& entities() const;
    std::vector<const Entity*> visible_entities(const Frustum& frustum) const;

private:
    std::vector<Entity> entities_;
};

}
