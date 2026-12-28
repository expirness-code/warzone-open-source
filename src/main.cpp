#include "wz/game.hpp"
#include "wz/renderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <exception>
#include <iostream>
#include <memory>
#include <string>

namespace {

bool key_pressed(GLFWwindow* window, int key) {
    return glfwGetKey(window, key) == GLFW_PRESS;
}

}

#ifndef WZ_VULKAN_SHADER_DIR
#define WZ_VULKAN_SHADER_DIR "shaders"
#endif

int main(int argc, char** argv) {
    std::string backend = "opengl";
    int max_frames = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--frames" && i + 1 < argc) {
            max_frames = std::stoi(argv[++i]);
        } else {
            backend = argument;
        }
    }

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
        std::cerr << "Usage: wz_demo [opengl|vulkan] [--frames N]\n";
        return 2;
    }

#if defined(__linux__) && defined(GLFW_PLATFORM_X11)
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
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

    GLFWwindow* window = glfwCreateWindow(1280, 720, "warzone 3D", nullptr, nullptr);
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

        wz::Game game;
        game.camera().aspect = 1280.0F / 720.0F;
        double last_time = glfwGetTime();
        int frame_count = 0;

        while (glfwWindowShouldClose(window) == GLFW_FALSE) {
            glfwPollEvents();
            if (key_pressed(window, GLFW_KEY_ESCAPE)) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }

            const double now = glfwGetTime();
            float delta_time = static_cast<float>(now - last_time);
            last_time = now;
            if (delta_time > 0.1F) {
                delta_time = 0.1F;
            }

            const float speed = 3.0F * delta_time;
            const float forward = (key_pressed(window, GLFW_KEY_W) ? speed : 0.0F) - (key_pressed(window, GLFW_KEY_S) ? speed : 0.0F);
            const float right = (key_pressed(window, GLFW_KEY_D) ? speed : 0.0F) - (key_pressed(window, GLFW_KEY_A) ? speed : 0.0F);
            game.move_player(forward, right);

            const float rotation_speed = 1.5F * delta_time;
            const float rotation = (key_pressed(window, GLFW_KEY_LEFT) ? rotation_speed : 0.0F) - (key_pressed(window, GLFW_KEY_RIGHT) ? rotation_speed : 0.0F);
            game.rotate_player(rotation);
            game.update(delta_time);

            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            renderer->render(game.scene(), game.camera(), width, height);

            std::string title = "warzone 3D | score " + std::to_string(game.score()) + " | left " + std::to_string(game.remaining());
            if (game.finished()) {
                title += " | YOU WIN";
            }
            glfwSetWindowTitle(window, title.c_str());

            if (!use_vulkan) {
                glfwSwapBuffers(window);
            }

            ++frame_count;
            if (max_frames > 0 && frame_count >= max_frames) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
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
