#pragma once

#include "wz/scene.hpp"

#include <memory>
#include <string>

namespace wz {

enum class RenderBackend {
    OpenGL,
    Vulkan,
};

class Renderer {
public:
    virtual ~Renderer() = default;

    virtual RenderBackend backend() const = 0;
    virtual void render(const Scene& scene, const Camera& camera, int width, int height) = 0;
};

std::unique_ptr<Renderer> make_opengl_renderer(void* native_window);
std::unique_ptr<Renderer> make_vulkan_renderer(void* native_window, const std::string& shader_directory);

}
