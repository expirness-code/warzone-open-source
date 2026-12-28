#pragma once

#include <array>

namespace wz {

struct Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 v, float scalar);
float dot(Vec3 a, Vec3 b);
Vec3 cross(Vec3 a, Vec3 b);
float length(Vec3 v);
Vec3 normalize(Vec3 v);

struct Mat4 {
    std::array<float, 16> m{};

    static Mat4 identity();
    static Mat4 translate(Vec3 v);
    static Mat4 scale(Vec3 v);
    static Mat4 rotate_y(float radians);
    static Mat4 look_at(Vec3 eye, Vec3 center, Vec3 up);
    static Mat4 perspective(float fov_y_radians, float aspect, float near_plane, float far_plane, bool zero_to_one, bool flip_y);

    const float* data() const;
    float* data();
};

Mat4 operator*(const Mat4& a, const Mat4& b);

struct Camera {
    Vec3 position{0.0F, 0.0F, 3.0F};
    Vec3 target{0.0F, 0.0F, 0.0F};
    Vec3 up{0.0F, 1.0F, 0.0F};
    float fov_y_radians = 0.785398163F;
    float aspect = 1.777777778F;
    float near_plane = 0.1F;
    float far_plane = 100.0F;

    Mat4 view() const;
    Mat4 projection(bool zero_to_one, bool flip_y) const;
};

struct Plane {
    Vec3 normal{};
    float distance = 0.0F;
};

struct Frustum {
    std::array<Plane, 6> planes{};

    static Frustum from_view_projection(const Mat4& matrix, bool zero_to_one);
    bool contains_sphere(Vec3 center, float radius) const;
};

}
