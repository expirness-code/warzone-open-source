#version 450

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;

layout(push_constant) uniform PushConstants {
    mat4 model;
    mat4 viewProjection;
} pc;

layout(location = 0) out vec3 vColor;

void main() {
    vColor = aColor;
    gl_Position = pc.viewProjection * pc.model * vec4(aPosition, 1.0);
}
