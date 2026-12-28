#include "wz/engine.hpp"
#include "wz/mesh.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#ifndef WZ_VULKAN_SHADER_DIR
#define WZ_VULKAN_SHADER_DIR "shaders"
#endif

int main(int argc, char** argv) {
    const std::string backend = argc > 1 ? argv[1] : "opengl";
    bool use_vulkan = false;

    if (backend == "vulkan") {
#ifndef WZ_WITH_VULKAN
        std::cerr << "Vulkan backend was not built\n";
        return 2;
#else
        use_vulkan = true;
#endif
    } else if (backend == "opengl") {
#ifndef WZ_WITH_OPENGL
        std::cerr << "OpenGL backend was not built\n";
        return 2;
#else
        use_vulkan = false;
#endif
    } else {
        std::cerr << "Usage: wz_demo [opengl|vulkan]\n";
        return 2;
    }

    if (glfwInit() != GLFW_TRUE) {
        std::cerr << "glfwInit failed\n";
        return 1;
    }

    glfwWindowHint(GLFW_CLIENT_API, use_vulkan ? GLFW_NO_API : GLFW_OPENGL_API);
    if (!use_vulkan) {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    }
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "warzone engine", nullptr, nullptr);
    if (window == nullptr) {
        std::cerr << "glfwCreateWindow failed\n";
        glfwTerminate();
        return 1;
    }

    try {
        std::unique_ptr<wz::Renderer> renderer;
        if (use_vulkan) {
#ifdef WZ_WITH_VULKAN
            renderer = wz::make_vulkan_renderer(window, WZ_VULKAN_SHADER_DIR);
#endif
        } else {
#ifdef WZ_WITH_OPENGL
            renderer = wz::make_opengl_renderer(window);
#endif
        }

        auto cube = std::make_shared<wz::Mesh>(wz::make_cube());
        wz::Scene scene;
        wz::Entity entity;
        entity.mesh = std::move(cube);
        entity.rotation_y = 0.5F;
        scene.add_entity(std::move(entity));

        wz::Camera camera;
        camera.aspect = 1280.0F / 720.0F;
        wz::Engine engine(std::move(renderer), std::move(scene), camera);

        while (glfwWindowShouldClose(window) == GLFW_FALSE) {
            glfwPollEvents();
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            engine.render(width, height);
            if (!use_vulkan) {
                glfwSwapBuffers(window);
            }
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
