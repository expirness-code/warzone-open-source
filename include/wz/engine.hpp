#pragma once

#include "wz/renderer.hpp"

#include <memory>

namespace wz {

class Engine {
public:
    Engine(std::unique_ptr<Renderer> renderer, Scene scene, Camera camera);

    void render(int width, int height);

    Scene& scene();
    const Scene& scene() const;
    Camera& camera();
    const Camera& camera() const;

private:
    std::unique_ptr<Renderer> renderer_;
    Scene scene_;
    Camera camera_;
};

}
