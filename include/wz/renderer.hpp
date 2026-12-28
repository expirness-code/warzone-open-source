#pragma once

#include "wz/scene.hpp"

#include <memory>

namespace wz {

enum class RenderBackend {
    OpenGL,
};

class Renderer {
public:
    virtual ~Renderer() = default;

    virtual RenderBackend backend() const = 0;
    virtual void render(const Scene& scene, const Camera& camera, int width, int height) = 0;
};

std::unique_ptr<Renderer> make_opengl_renderer(void* native_window);

}
