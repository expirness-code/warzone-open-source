#include "wz/engine.hpp"
#include "wz/game.hpp"
#include "wz/math.hpp"
#include "wz/mesh.hpp"
#include "wz/scene.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <utility>

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

bool near(float a, float b) {
    return std::abs(a - b) < 0.0001F;
}

class FakeRenderer final : public wz::Renderer {
public:
    wz::RenderBackend backend() const override {
        return wz::RenderBackend::OpenGL;
    }

    void render(const wz::Scene&, const wz::Camera&, int width, int height) override {
        ++render_calls;
        last_width = width;
        last_height = height;
    }

    int render_calls = 0;
    int last_width = 0;
    int last_height = 0;
};

}

int main() {
    const wz::Mat4 identity = wz::Mat4::identity();
    check(near(identity.m[0], 1.0F) && near(identity.m[15], 1.0F), "identity diagonal");
    check(near(identity.m[1], 0.0F), "identity off diagonal");

    const wz::Mat4 transformed = wz::Mat4::translate({2.0F, 3.0F, 4.0F}) * wz::Mat4::scale({2.0F, 2.0F, 2.0F});
    check(near(transformed.m[0], 2.0F), "scale in model matrix");
    check(near(transformed.m[12], 2.0F) && near(transformed.m[13], 3.0F) && near(transformed.m[14], 4.0F), "translation in model matrix");

    const wz::Mesh cube = wz::make_cube();
    check(cube.valid(), "cube mesh is valid");
    check(cube.vertices.size() == 24, "cube vertex count");
    check(cube.indices.size() == 36, "cube index count");
    check(cube.bounds().radius > 0.0F, "cube bounds radius");

    const wz::Frustum clip_frustum = wz::Frustum::from_view_projection(identity, false);
    check(clip_frustum.contains_sphere({0.0F, 0.0F, 0.0F}, 0.5F), "frustum contains origin");
    check(!clip_frustum.contains_sphere({0.0F, 0.0F, 2.0F}, 0.5F), "frustum rejects outside point");

    wz::Scene scene;
    wz::Entity visible_entity;
    visible_entity.mesh = std::make_shared<wz::Mesh>(cube);
    scene.add_entity(visible_entity);
    wz::Entity hidden_entity;
    hidden_entity.mesh = std::make_shared<wz::Mesh>(cube);
    hidden_entity.position = {0.0F, 0.0F, 5.0F};
    scene.add_entity(hidden_entity);

    const auto visible = scene.visible_entities(clip_frustum);
    check(visible.size() == 1, "scene frustum culling");
    check(!visible.empty() && visible.front() == &scene.entities().front(), "scene returns visible entity");

    wz::Camera camera;
    const wz::Mat4 opengl_projection = camera.projection(false, false);
    const wz::Mat4 vulkan_projection = camera.projection(true, true);
    check(near(opengl_projection.m[5], -vulkan_projection.m[5]), "Vulkan Y flip");
    check(!near(opengl_projection.m[10], vulkan_projection.m[10]), "Vulkan depth range");

    wz::Game game;
    check(game.remaining() == 5 && game.score() == 0, "game initial state");
    game.move_player(5.0F, 0.0F);
    game.update(0.016F);
    check(game.score() == 1 && game.remaining() == 4, "game collects cube");
    game.rotate_player(0.5F);
    check(!near(game.camera().target.x, 0.0F), "game rotates camera");
    for (wz::Entity& entity : game.scene().entities()) {
        if (entity.visible) {
            game.camera().position = entity.position;
            game.update(0.016F);
        }
    }
    check(game.finished(), "game finishes after collecting all cubes");
    check(game.score() == 5, "game final score");

    auto renderer = std::make_unique<FakeRenderer>();
    FakeRenderer* renderer_ptr = renderer.get();
    wz::Engine engine(std::move(renderer), scene, camera);
    engine.render(800, 600);
    check(renderer_ptr->render_calls == 1, "engine forwards render call");
    check(renderer_ptr->last_width == 800 && renderer_ptr->last_height == 600, "engine forwards frame size");

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }

    std::cout << "All tests passed\n";
    return 0;
}
