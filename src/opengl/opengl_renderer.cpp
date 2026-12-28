#include "wz/renderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

namespace {

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLchar = char;
using GLfloat = float;
using GLboolean = unsigned char;
using GLsizeiptr = std::ptrdiff_t;

#if defined(_WIN32)
#define WZ_GL_API __stdcall
#else
#define WZ_GL_API
#endif

constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
constexpr GLenum GL_LINK_STATUS = 0x8B82;
constexpr GLenum GL_ARRAY_BUFFER = 0x8892;
constexpr GLenum GL_ELEMENT_ARRAY_BUFFER = 0x8893;
constexpr GLenum GL_STATIC_DRAW = 0x8884;
constexpr GLenum GL_FLOAT = 0x1406;
constexpr GLenum GL_TRIANGLES = 0x0004;
constexpr GLenum GL_UNSIGNED_INT = 0x1405;
constexpr GLenum GL_COLOR_BUFFER_BIT = 0x00004000;
constexpr GLenum GL_DEPTH_BUFFER_BIT = 0x00000100;
constexpr GLenum GL_DEPTH_TEST = 0x0B71;
constexpr GLenum GL_CULL_FACE = 0x0B44;
constexpr GLenum GL_BACK = 0x0405;
constexpr GLenum GL_CCW = 0x0901;
constexpr GLboolean GL_FALSE = 0;

using GlCreateShader = GLuint(WZ_GL_API*)(GLenum);
using GlShaderSource = void(WZ_GL_API*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using GlCompileShader = void(WZ_GL_API*)(GLuint);
using GlGetShaderiv = void(WZ_GL_API*)(GLuint, GLenum, GLint*);
using GlGetShaderInfoLog = void(WZ_GL_API*)(GLuint, GLsizei, GLsizei*, GLchar*);
using GlDeleteShader = void(WZ_GL_API*)(GLuint);
using GlCreateProgram = GLuint(WZ_GL_API*)();
using GlAttachShader = void(WZ_GL_API*)(GLuint, GLuint);
using GlLinkProgram = void(WZ_GL_API*)(GLuint);
using GlGetProgramiv = void(WZ_GL_API*)(GLuint, GLenum, GLint*);
using GlGetProgramInfoLog = void(WZ_GL_API*)(GLuint, GLsizei, GLsizei*, GLchar*);
using GlUseProgram = void(WZ_GL_API*)(GLuint);
using GlDeleteProgram = void(WZ_GL_API*)(GLuint);
using GlGenVertexArrays = void(WZ_GL_API*)(GLsizei, GLuint*);
using GlBindVertexArray = void(WZ_GL_API*)(GLuint);
using GlDeleteVertexArrays = void(WZ_GL_API*)(GLsizei, const GLuint*);
using GlGenBuffers = void(WZ_GL_API*)(GLsizei, GLuint*);
using GlBindBuffer = void(WZ_GL_API*)(GLenum, GLuint);
using GlBufferData = void(WZ_GL_API*)(GLenum, GLsizeiptr, const void*, GLenum);
using GlDeleteBuffers = void(WZ_GL_API*)(GLsizei, const GLuint*);
using GlEnableVertexAttribArray = void(WZ_GL_API*)(GLuint);
using GlVertexAttribPointer = void(WZ_GL_API*)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
using GlGetUniformLocation = GLint(WZ_GL_API*)(GLuint, const GLchar*);
using GlUniformMatrix4fv = void(WZ_GL_API*)(GLint, GLsizei, GLboolean, const GLfloat*);
using GlDrawElements = void(WZ_GL_API*)(GLenum, GLsizei, GLenum, const void*);
using GlViewport = void(WZ_GL_API*)(GLint, GLint, GLsizei, GLsizei);
using GlClearColor = void(WZ_GL_API*)(GLfloat, GLfloat, GLfloat, GLfloat);
using GlClear = void(WZ_GL_API*)(GLbitfield);
using GlEnable = void(WZ_GL_API*)(GLenum);
using GlDisable = void(WZ_GL_API*)(GLenum);
using GlCullFace = void(WZ_GL_API*)(GLenum);
using GlFrontFace = void(WZ_GL_API*)(GLenum);

template <typename T>
T load_function(GLFWwindow* window, const char* name) {
    return reinterpret_cast<T>(glfwGetProcAddress(name));
}

struct GpuMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei index_count = 0;
};

}

namespace wz {

class OpenGLRenderer final : public Renderer {
public:
    explicit OpenGLRenderer(void* native_window);
    ~OpenGLRenderer() override;

    RenderBackend backend() const override;
    void render(const Scene& scene, const Camera& camera, int width, int height) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct OpenGLRenderer::Impl {
    explicit Impl(GLFWwindow* window_value) : window(window_value) {
    }

    ~Impl() {
        cleanup();
    }

    void init() {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);

#define WZ_LOAD(member, name) member = load_function<decltype(member)>(window, name)
        WZ_LOAD(create_shader, "glCreateShader");
        WZ_LOAD(shader_source, "glShaderSource");
        WZ_LOAD(compile_shader, "glCompileShader");
        WZ_LOAD(get_shader_iv, "glGetShaderiv");
        WZ_LOAD(get_shader_info_log, "glGetShaderInfoLog");
        WZ_LOAD(delete_shader, "glDeleteShader");
        WZ_LOAD(create_program, "glCreateProgram");
        WZ_LOAD(attach_shader, "glAttachShader");
        WZ_LOAD(link_program, "glLinkProgram");
        WZ_LOAD(get_program_iv, "glGetProgramiv");
        WZ_LOAD(get_program_info_log, "glGetProgramInfoLog");
        WZ_LOAD(use_program, "glUseProgram");
        WZ_LOAD(delete_program, "glDeleteProgram");
        WZ_LOAD(gen_vertex_arrays, "glGenVertexArrays");
        WZ_LOAD(bind_vertex_array, "glBindVertexArray");
        WZ_LOAD(delete_vertex_arrays, "glDeleteVertexArrays");
        WZ_LOAD(gen_buffers, "glGenBuffers");
        WZ_LOAD(bind_buffer, "glBindBuffer");
        WZ_LOAD(buffer_data, "glBufferData");
        WZ_LOAD(delete_buffers, "glDeleteBuffers");
        WZ_LOAD(enable_vertex_attrib_array, "glEnableVertexAttribArray");
        WZ_LOAD(vertex_attrib_pointer, "glVertexAttribPointer");
        WZ_LOAD(get_uniform_location, "glGetUniformLocation");
        WZ_LOAD(uniform_matrix4fv, "glUniformMatrix4fv");
        WZ_LOAD(draw_elements, "glDrawElements");
        WZ_LOAD(viewport, "glViewport");
        WZ_LOAD(clear_color, "glClearColor");
        WZ_LOAD(clear, "glClear");
        WZ_LOAD(enable, "glEnable");
        WZ_LOAD(disable, "glDisable");
        WZ_LOAD(cull_face, "glCullFace");
        WZ_LOAD(front_face, "glFrontFace");
#undef WZ_LOAD

        create_shader_program();
    }

    GLuint compile(GLenum type, const char* source) const {
        const GLuint shader = create_shader(type);
        shader_source(shader, 1, &source, nullptr);
        compile_shader(shader);
        GLint status = 0;
        get_shader_iv(shader, GL_COMPILE_STATUS, &status);
        if (status == 0) {
            char log[1024]{};
            get_shader_info_log(shader, sizeof(log), nullptr, log);
            delete_shader(shader);
            throw std::runtime_error(std::string("OpenGL shader compilation failed: ") + log);
        }
        return shader;
    }

    void create_shader_program() {
        const char* vertex_source = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;
uniform mat4 uModel;
uniform mat4 uViewProjection;
out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uViewProjection * uModel * vec4(aPosition, 1.0);
}
)";
        const char* fragment_source = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

        const GLuint vertex_shader = compile(GL_VERTEX_SHADER, vertex_source);
        const GLuint fragment_shader = compile(GL_FRAGMENT_SHADER, fragment_source);
        program = create_program();
        attach_shader(program, vertex_shader);
        attach_shader(program, fragment_shader);
        link_program(program);
        delete_shader(vertex_shader);
        delete_shader(fragment_shader);

        GLint status = 0;
        get_program_iv(program, GL_LINK_STATUS, &status);
        if (status == 0) {
            char log[1024]{};
            get_program_info_log(program, sizeof(log), nullptr, log);
            throw std::runtime_error(std::string("OpenGL program link failed: ") + log);
        }

        model_location = get_uniform_location(program, "uModel");
        view_projection_location = get_uniform_location(program, "uViewProjection");
    }

    GpuMesh create_gpu_mesh(const Mesh& mesh) const {
        GpuMesh result;
        result.index_count = static_cast<GLsizei>(mesh.indices.size());
        gen_vertex_arrays(1, &result.vao);
        gen_buffers(1, &result.vbo);
        gen_buffers(1, &result.ebo);
        bind_vertex_array(result.vao);
        bind_buffer(GL_ARRAY_BUFFER, result.vbo);
        buffer_data(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)), mesh.vertices.data(), GL_STATIC_DRAW);
        bind_buffer(GL_ELEMENT_ARRAY_BUFFER, result.ebo);
        buffer_data(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)), mesh.indices.data(), GL_STATIC_DRAW);
        enable_vertex_attrib_array(0);
        vertex_attrib_pointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, position)));
        enable_vertex_attrib_array(1);
        vertex_attrib_pointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, color)));
        return result;
    }

    void render(const Scene& scene, const Camera& camera, int width, int height) {
        viewport(0, 0, width, height);
        clear_color(0.04F, 0.05F, 0.08F, 1.0F);
        clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        enable(GL_DEPTH_TEST);
        enable(GL_CULL_FACE);
        cull_face(GL_BACK);
        front_face(GL_CCW);
        use_program(program);

        const Mat4 view_projection = camera.projection(false, false) * camera.view();
        uniform_matrix4fv(view_projection_location, 1, GL_FALSE, view_projection.data());
        const Frustum frustum = Frustum::from_view_projection(view_projection, false);

        for (const Entity* entity : scene.visible_entities(frustum)) {
            auto it = meshes.find(entity->mesh.get());
            if (it == meshes.end()) {
                it = meshes.emplace(entity->mesh.get(), create_gpu_mesh(*entity->mesh)).first;
            }
            const Mat4 model = entity->model();
            uniform_matrix4fv(model_location, 1, GL_FALSE, model.data());
            bind_vertex_array(it->second.vao);
            draw_elements(GL_TRIANGLES, it->second.index_count, GL_UNSIGNED_INT, nullptr);
        }
        bind_vertex_array(0);
    }

    void cleanup() {
        if (delete_buffers && delete_vertex_arrays) {
            for (auto& entry : meshes) {
                GpuMesh& gpu = entry.second;
                delete_buffers(1, &gpu.vbo);
                delete_buffers(1, &gpu.ebo);
                delete_vertex_arrays(1, &gpu.vao);
            }
        }
        meshes.clear();
        if (delete_program && program != 0) {
            delete_program(program);
            program = 0;
        }
    }

    GLFWwindow* window = nullptr;
    GlCreateShader create_shader = nullptr;
    GlShaderSource shader_source = nullptr;
    GlCompileShader compile_shader = nullptr;
    GlGetShaderiv get_shader_iv = nullptr;
    GlGetShaderInfoLog get_shader_info_log = nullptr;
    GlDeleteShader delete_shader = nullptr;
    GlCreateProgram create_program = nullptr;
    GlAttachShader attach_shader = nullptr;
    GlLinkProgram link_program = nullptr;
    GlGetProgramiv get_program_iv = nullptr;
    GlGetProgramInfoLog get_program_info_log = nullptr;
    GlUseProgram use_program = nullptr;
    GlDeleteProgram delete_program = nullptr;
    GlGenVertexArrays gen_vertex_arrays = nullptr;
    GlBindVertexArray bind_vertex_array = nullptr;
    GlDeleteVertexArrays delete_vertex_arrays = nullptr;
    GlGenBuffers gen_buffers = nullptr;
    GlBindBuffer bind_buffer = nullptr;
    GlBufferData buffer_data = nullptr;
    GlDeleteBuffers delete_buffers = nullptr;
    GlEnableVertexAttribArray enable_vertex_attrib_array = nullptr;
    GlVertexAttribPointer vertex_attrib_pointer = nullptr;
    GlGetUniformLocation get_uniform_location = nullptr;
    GlUniformMatrix4fv uniform_matrix4fv = nullptr;
    GlDrawElements draw_elements = nullptr;
    GlViewport viewport = nullptr;
    GlClearColor clear_color = nullptr;
    GlClear clear = nullptr;
    GlEnable enable = nullptr;
    GlDisable disable = nullptr;
    GlCullFace cull_face = nullptr;
    GlFrontFace front_face = nullptr;
    GLuint program = 0;
    GLint model_location = -1;
    GLint view_projection_location = -1;
    std::unordered_map<const Mesh*, GpuMesh> meshes;
};

OpenGLRenderer::OpenGLRenderer(void* native_window)
    : impl_(std::make_unique<Impl>(static_cast<GLFWwindow*>(native_window))) {
    impl_->init();
}

OpenGLRenderer::~OpenGLRenderer() = default;

RenderBackend OpenGLRenderer::backend() const {
    return RenderBackend::OpenGL;
}

void OpenGLRenderer::render(const Scene& scene, const Camera& camera, int width, int height) {
    impl_->render(scene, camera, width, height);
}

std::unique_ptr<Renderer> make_opengl_renderer(void* native_window) {
    return std::make_unique<OpenGLRenderer>(native_window);
}

}
