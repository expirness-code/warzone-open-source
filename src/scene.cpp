#include "wz/scene.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace wz {

Mat4 Entity::model() const {
    return Mat4::translate(position) * Mat4::rotate_y(rotation_y) * Mat4::scale(scale);
}

void Scene::add_entity(Entity entity) {
    entities_.push_back(std::move(entity));
}

std::vector<Entity>& Scene::entities() {
    return entities_;
}

const std::vector<Entity>& Scene::entities() const {
    return entities_;
}

std::vector<const Entity*> Scene::visible_entities(const Frustum& frustum) const {
    std::vector<const Entity*> result;
    for (const Entity& entity : entities_) {
        if (!entity.visible || !entity.mesh) {
            continue;
        }

        const Bounds bounds = entity.mesh->bounds();
        const Vec3 scaled{
            bounds.center.x * entity.scale.x,
            bounds.center.y * entity.scale.y,
            bounds.center.z * entity.scale.z,
        };
        const float c = std::cos(entity.rotation_y);
        const float s = std::sin(entity.rotation_y);
        const Vec3 center{
            c * scaled.x + s * scaled.z + entity.position.x,
            scaled.y + entity.position.y,
            -s * scaled.x + c * scaled.z + entity.position.z,
        };
        const float max_scale = std::max({std::abs(entity.scale.x), std::abs(entity.scale.y), std::abs(entity.scale.z)});
        if (frustum.contains_sphere(center, bounds.radius * max_scale)) {
            result.push_back(&entity);
        }
    }
    return result;
}

}
