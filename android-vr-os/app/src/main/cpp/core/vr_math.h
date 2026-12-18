#ifndef VROS_CORE_VR_MATH_H_
#define VROS_CORE_VR_MATH_H_

#include <cmath>
#include <cstring>

namespace vros {

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;

  Vec3() = default;
  Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }

  static float Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }

  static Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
  }

  float Length() const { return std::sqrt(x * x + y * y + z * z); }

  Vec3 Normalized() const {
    float len = Length();
    if (len < 1e-6f) return {0.0f, 0.0f, -1.0f};
    return {x / len, y / len, z / len};
  }
};

// Matriz 4x4 en orden column-major compatible con OpenGL ES y Google Cardboard SDK.
struct Mat4 {
  float m[16];

  static Mat4 Identity() {
    Mat4 r{};
    std::memset(r.m, 0, sizeof(r.m));
    r.m[0] = 1.0f;
    r.m[5] = 1.0f;
    r.m[10] = 1.0f;
    r.m[15] = 1.0f;
    return r;
  }

  static Mat4 FromArray(const float* src) {
    Mat4 r{};
    std::memcpy(r.m, src, sizeof(r.m));
    return r;
  }

  static Mat4 Translation(float x, float y, float z) {
    Mat4 r = Identity();
    r.m[12] = x;
    r.m[13] = y;
    r.m[14] = z;
    return r;
  }

  static Mat4 Scale(float x, float y, float z) {
    Mat4 r = Identity();
    r.m[0] = x;
    r.m[5] = y;
    r.m[10] = z;
    return r;
  }

  static Mat4 RotationY(float radians) {
    Mat4 r = Identity();
    float c = std::cos(radians);
    float s = std::sin(radians);
    r.m[0] = c;
    r.m[2] = -s;
    r.m[8] = s;
    r.m[10] = c;
    return r;
  }

  static Mat4 RotationX(float radians) {
    Mat4 r = Identity();
    float c = std::cos(radians);
    float s = std::sin(radians);
    r.m[5] = c;
    r.m[6] = s;
    r.m[9] = -s;
    r.m[10] = c;
    return r;
  }

  // Convierte cuaternión (qx, qy, qz, qw) de CardboardHeadTracker_getPose a matriz 4x4.
  static Mat4 FromQuaternion(float qx, float qy, float qz, float qw) {
    float norm = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
    if (norm > 1e-6f) {
      qx /= norm;
      qy /= norm;
      qz /= norm;
      qw /= norm;
    }

    float xx = qx * qx;
    float yy = qy * qy;
    float zz = qz * qz;
    float xy = qx * qy;
    float xz = qx * qz;
    float yz = qy * qz;
    float wx = qw * qx;
    float wy = qw * qy;
    float wz = qw * qz;

    Mat4 r = Identity();
    r.m[0] = 1.0f - 2.0f * (yy + zz);
    r.m[1] = 2.0f * (xy + wz);
    r.m[2] = 2.0f * (xz - wy);

    r.m[4] = 2.0f * (xy - wz);
    r.m[5] = 1.0f - 2.0f * (xx + zz);
    r.m[6] = 2.0f * (yz + wx);

    r.m[8] = 2.0f * (xz + wy);
    r.m[9] = 2.0f * (yz - wx);
    r.m[10] = 1.0f - 2.0f * (xx + yy);
    return r;
  }

  static Mat4 Multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
      for (int row = 0; row < 4; ++row) {
        r.m[col * 4 + row] =
            a.m[0 * 4 + row] * b.m[col * 4 + 0] +
            a.m[1 * 4 + row] * b.m[col * 4 + 1] +
            a.m[2 * 4 + row] * b.m[col * 4 + 2] +
            a.m[3 * 4 + row] * b.m[col * 4 + 3];
      }
    }
    return r;
  }
};

struct GazeRay {
  Vec3 origin;
  Vec3 direction;
};

// Extrae el origen y dirección de mirada en espacio mundo desde la matriz head_view (Mundo -> Cabeza).
inline GazeRay ExtractGazeRayFromHeadView(const Mat4& head_view) {
  GazeRay ray{};
  // La dirección frontal de la cámara (-Z en espacio cabeza) transformada por R^T al espacio mundo:
  ray.direction = Vec3(-head_view.m[2], -head_view.m[6], -head_view.m[10]).Normalized();

  // Posición de la cabeza en espacio mundo: P_world = -R^T * t
  float tx = head_view.m[12];
  float ty = head_view.m[13];
  float tz = head_view.m[14];
  ray.origin = Vec3(
      -(head_view.m[0] * tx + head_view.m[1] * ty + head_view.m[2] * tz),
      -(head_view.m[4] * tx + head_view.m[5] * ty + head_view.m[6] * tz),
      -(head_view.m[8] * tx + head_view.m[9] * ty + head_view.m[10] * tz));
  return ray;
}

// Intersección rayo-plano rectangular orientado en 3D para seleccionar botones del menú flotante.
inline bool IntersectRayQuad(
    const GazeRay& ray,
    const Vec3& center,
    const Vec3& right_axis,
    const Vec3& up_axis,
    float half_width,
    float half_height,
    float* out_distance) {
  Vec3 normal = Vec3::Cross(right_axis, up_axis).Normalized();
  float denom = Vec3::Dot(ray.direction, normal);
  if (std::fabs(denom) < 1e-5f) {
    return false;
  }
  float t = Vec3::Dot(center - ray.origin, normal) / denom;
  if (t <= 0.05f) {
    return false;
  }
  Vec3 hit = ray.origin + ray.direction * t;
  Vec3 local = hit - center;
  float proj_x = Vec3::Dot(local, right_axis);
  float proj_y = Vec3::Dot(local, up_axis);
  if (std::fabs(proj_x) <= half_width && std::fabs(proj_y) <= half_height) {
    if (out_distance != nullptr) {
      *out_distance = t;
    }
    return true;
  }
  return false;
}

}  // namespace vros

#endif  // VROS_CORE_VR_MATH_H_
