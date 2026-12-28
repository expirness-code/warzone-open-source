#include "wz/game.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace wz {

Game::Game() {
    auto cube = std::make_shared<Mesh>(make_cube());
    const std::vector<Vec3> positions{
        {0.0F, 1.0F, 0.0F},
        {2.0F, 1.0F, -1.0F},
        {-2.0F, 1.0F, -2.0F},
        {3.0F, 1.0F, 2.0F},
        {-3.0F, 1.0F, 1.0F},
    };

    for (Vec3 position : positions) {
        Entity entity;
        entity.mesh = cube;
        entity.position = position;
        scene_.add_entity(std::move(entity));
    }

    remaining_ = static_cast<int>(positions.size());
    camera_.position = {0.0F, 1.0F, 5.0F};
    camera_.target = {0.0F, 1.0F, 4.0F};
}

void Game::move_player(float forward, float right) {
    const Vec3 forward_vector{std::sin(yaw_), 0.0F, -std::cos(yaw_)};
    const Vec3 right_vector{std::cos(yaw_), 0.0F, std::sin(yaw_)};
    camera_.position = camera_.position + forward_vector * forward + right_vector * right;
    camera_.position.x = std::clamp(camera_.position.x, -6.0F, 6.0F);
    camera_.position.y = 1.0F;
    camera_.position.z = std::clamp(camera_.position.z, -6.0F, 6.0F);
    camera_.target = camera_.position + forward_vector;
}

void Game::rotate_player(float delta_yaw) {
    yaw_ += delta_yaw;
    const Vec3 forward_vector{std::sin(yaw_), 0.0F, -std::cos(yaw_)};
    camera_.target = camera_.position + forward_vector;
}

void Game::update(float delta_time) {
    for (Entity& entity : scene_.entities()) {
        if (!entity.visible) {
            continue;
        }

        entity.rotation_y += delta_time * 0.8F;
        const Vec3 delta = entity.position - camera_.position;
        if (dot(delta, delta) < 1.0F) {
            entity.visible = false;
            ++score_;
            --remaining_;
        }
    }
}

Scene& Game::scene() {
    return scene_;
}

const Scene& Game::scene() const {
    return scene_;
}

Camera& Game::camera() {
    return camera_;
}

const Camera& Game::camera() const {
    return camera_;
}

int Game::score() const {
    return score_;
}

int Game::remaining() const {
    return remaining_;
}

bool Game::finished() const {
    return remaining_ == 0;
}

}
