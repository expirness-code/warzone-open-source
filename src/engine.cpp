#include "wz/engine.hpp"

#include <stdexcept>
#include <utility>

namespace wz {

Engine::Engine(std::unique_ptr<Renderer> renderer, Scene scene, Camera camera)
    : renderer_(std::move(renderer)), scene_(std::move(scene)), camera_(camera) {
    if (!renderer_) {
        throw std::invalid_argument("renderer must not be null");
    }
}

void Engine::render(int width, int height) {
    renderer_->render(scene_, camera_, width, height);
}

Scene& Engine::scene() {
    return scene_;
}

const Scene& Engine::scene() const {
    return scene_;
}

Camera& Engine::camera() {
    return camera_;
}

const Camera& Engine::camera() const {
    return camera_;
}

}
