#include "wz/math.hpp"

#include <cmath>

namespace wz {

Vec3 operator+(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 operator-(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 operator*(Vec3 v, float scalar) {
    return {v.x * scalar, v.y * scalar, v.z * scalar};
}

float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float length(Vec3 v) {
    return std::sqrt(dot(v, v));
}

Vec3 normalize(Vec3 v) {
    const float len = length(v);
    if (len <= 0.0F) {
        return {};
    }
    return v * (1.0F / len);
}

Mat4 Mat4::identity() {
    Mat4 result;
    result.m[0] = 1.0F;
    result.m[5] = 1.0F;
    result.m[10] = 1.0F;
    result.m[15] = 1.0F;
    return result;
}

Mat4 Mat4::translate(Vec3 v) {
    Mat4 result = identity();
    result.m[12] = v.x;
    result.m[13] = v.y;
    result.m[14] = v.z;
    return result;
}

Mat4 Mat4::scale(Vec3 v) {
    Mat4 result;
    result.m[0] = v.x;
    result.m[5] = v.y;
    result.m[10] = v.z;
    result.m[15] = 1.0F;
    return result;
}

Mat4 Mat4::rotate_y(float radians) {
    Mat4 result = identity();
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    result.m[0] = c;
    result.m[2] = -s;
    result.m[8] = s;
    result.m[10] = c;
    return result;
}

Mat4 Mat4::look_at(Vec3 eye, Vec3 center, Vec3 up) {
    const Vec3 f = normalize(center - eye);
    const Vec3 s = normalize(cross(f, up));
    const Vec3 u = cross(s, f);
    Mat4 result = identity();
    result.m[0] = s.x;
    result.m[4] = s.y;
    result.m[8] = s.z;
    result.m[12] = -dot(s, eye);
    result.m[1] = u.x;
    result.m[5] = u.y;
    result.m[9] = u.z;
    result.m[13] = -dot(u, eye);
    result.m[2] = -f.x;
    result.m[6] = -f.y;
    result.m[10] = -f.z;
    result.m[14] = dot(f, eye);
    return result;
}

Mat4 Mat4::perspective(float fov_y_radians, float aspect, float near_plane, float far_plane, bool zero_to_one, bool flip_y) {
    Mat4 result;
    const float f = 1.0F / std::tan(fov_y_radians * 0.5F);
    result.m[0] = f / aspect;
    result.m[5] = flip_y ? -f : f;
    result.m[11] = -1.0F;
    if (zero_to_one) {
        result.m[10] = far_plane / (near_plane - far_plane);
        result.m[14] = (far_plane * near_plane) / (near_plane - far_plane);
    } else {
        result.m[10] = (far_plane + near_plane) / (near_plane - far_plane);
        result.m[14] = (2.0F * far_plane * near_plane) / (near_plane - far_plane);
    }
    return result;
}

const float* Mat4::data() const {
    return m.data();
}

float* Mat4::data() {
    return m.data();
}

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 result;
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            float value = 0.0F;
            for (int k = 0; k < 4; ++k) {
                value += a.m[k * 4 + row] * b.m[column * 4 + k];
            }
            result.m[column * 4 + row] = value;
        }
    }
    return result;
}

Mat4 Camera::view() const {
    return Mat4::look_at(position, target, up);
}

Mat4 Camera::projection(bool zero_to_one, bool flip_y) const {
    return Mat4::perspective(fov_y_radians, aspect, near_plane, far_plane, zero_to_one, flip_y);
}

Frustum Frustum::from_view_projection(const Mat4& matrix, bool zero_to_one) {
    const auto& m = matrix.m;
    const auto make_plane = [](float x, float y, float z, float distance) {
        Plane plane{{x, y, z}, distance};
        const float len = length(plane.normal);
        if (len > 0.0F) {
            const float inverse = 1.0F / len;
            plane.normal = plane.normal * inverse;
            plane.distance *= inverse;
        }
        return plane;
    };

    Frustum result;
    result.planes[0] = make_plane(m[3] + m[0], m[7] + m[4], m[11] + m[8], m[15] + m[12]);
    result.planes[1] = make_plane(m[3] - m[0], m[7] - m[4], m[11] - m[8], m[15] - m[12]);
    result.planes[2] = make_plane(m[3] + m[1], m[7] + m[5], m[11] + m[9], m[15] + m[13]);
    result.planes[3] = make_plane(m[3] - m[1], m[7] - m[5], m[11] - m[9], m[15] - m[13]);
    if (zero_to_one) {
        result.planes[4] = make_plane(m[2], m[6], m[10], m[14]);
    } else {
        result.planes[4] = make_plane(m[3] + m[2], m[7] + m[6], m[11] + m[10], m[15] + m[14]);
    }
    result.planes[5] = make_plane(m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14]);
    return result;
}

bool Frustum::contains_sphere(Vec3 center, float radius) const {
    for (const Plane& plane : planes) {
        if (dot(plane.normal, center) + plane.distance < -radius) {
            return false;
        }
    }
    return true;
}

}
