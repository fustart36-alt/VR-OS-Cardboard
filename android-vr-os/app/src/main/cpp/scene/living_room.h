// Sala de estar moderna de VR OS (estilizada): marmol, luces calidas, ventanal con ciudad de noche.
#ifndef VROS_LIVING_ROOM_H_
#define VROS_LIVING_ROOM_H_
#include <cmath>
#include <cstdint>
#include <vector>

namespace vros {
namespace livingroom {

constexpr float kFloorY = -1.6f;
constexpr float kCeilY = 1.15f;
constexpr float kHalfW = 4.5f;   // x: -4.5 .. 4.5
constexpr float kHalfD = 4.2f;   // z: -4.2 .. 4.2

template <class CV>
class Builder {
 public:
  explicit Builder(std::vector<CV>& o) : o_(o) {}
  float Rand() {
    rnd_ = rnd_ * 1664525u + 1013904223u;
    return ((rnd_ >> 8) & 0xFFFF) / 65535.0f;
  }
  void Tri(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz,
           float r, float g, float b) {
    o_.push_back(CV{ax, ay, az, r, g, b, 1.0f});
    o_.push_back(CV{bx, by, bz, r, g, b, 1.0f});
    o_.push_back(CV{cx, cy, cz, r, g, b, 1.0f});
  }
  void Quad(const float* p, float r, float g, float b) {  // 4 puntos x,y,z
    Tri(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], r, g, b);
    Tri(p[0], p[1], p[2], p[6], p[7], p[8], p[9], p[10], p[11], r, g, b);
  }
  // Cuadrilatero con degradado vertical (abajo c0, arriba c1) en una pared
  void Grad(const float* p, const float* c0, const float* c1) {
    CV v[4];
    for (int i = 0; i < 4; ++i) {
      const float* c = (i < 2) ? c0 : c1;
      v[i] = CV{p[i * 3], p[i * 3 + 1], p[i * 3 + 2], c[0], c[1], c[2], 1.0f};
    }
    o_.push_back(v[0]); o_.push_back(v[1]); o_.push_back(v[2]);
    o_.push_back(v[0]); o_.push_back(v[2]); o_.push_back(v[3]);
  }
  // Caja con sombreado por cara. s = 1 normal; (glow) sin sombreado.
  void Box(float cx, float cy, float cz, float hx, float hy, float hz, float r, float g, float b,
           bool glow = false) {
    const float x0 = cx - hx, x1 = cx + hx, y0 = cy - hy, y1 = cy + hy, z0 = cz - hz, z1 = cz + hz;
    const float t = glow ? 1.0f : 1.0f, bo = glow ? 1.0f : 0.35f, px = glow ? 1.0f : 0.82f,
                nx = glow ? 1.0f : 0.66f, pz = glow ? 1.0f : 0.92f, nz = glow ? 1.0f : 0.72f;
    float f[12];
    auto q = [&](float s, float a0, float a1, float a2, float b0, float b1, float b2, float c0, float c1,
                 float c2, float d0, float d1, float d2) {
      f[0] = a0; f[1] = a1; f[2] = a2; f[3] = b0; f[4] = b1; f[5] = b2;
      f[6] = c0; f[7] = c1; f[8] = c2; f[9] = d0; f[10] = d1; f[11] = d2;
      Quad(f, r * s, g * s, b * s);
    };
    q(t, x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1);
    q(bo, x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1);
    q(px, x1, y0, z0, x1, y0, z1, x1, y1, z1, x1, y1, z0);
    q(nx, x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0);
    q(pz, x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1);
    q(nz, x0, y0, z0, x1, y0, z0, x1, y1, z0, x0, y1, z0);
  }
  void Glow(float cx, float cy, float cz, float hx, float hy, float hz, float r, float g, float b) {
    Box(cx, cy, cz, hx, hy, hz, r, g, b, true);
  }
  // Planta: maceta + hojas en cruz
  void Plant(float x, float z, float scale, float potH = 0.35f) {
    const float base = kFloorY;
    Box(x, base + potH * 0.5f * scale, z, 0.17f * scale, potH * 0.5f * scale, 0.17f * scale, 0.12f, 0.12f, 0.14f);
    const int n = 9;
    for (int i = 0; i < n; ++i) {
      const float a = 6.2831853f * i / n + Rand() * 0.4f;
      const float len = (0.42f + 0.25f * Rand()) * scale;
      const float ca = std::cos(a), sa = std::sin(a);
      const float bx = x, bz = z, by = base + potH * scale;
      const float tx = x + ca * len * 0.8f, tz = z + sa * len * 0.8f, ty = by + len * (0.9f + 0.5f * Rand());
      const float wx = -sa * 0.07f * scale, wz = ca * 0.07f * scale;
      const float gr = 0.05f + 0.06f * Rand(), gg = 0.30f + 0.22f * Rand(), gb = 0.08f + 0.05f * Rand();
      Tri(bx, by, bz, tx + wx, ty, tz + wz, tx - wx, ty, tz - wz, gr, gg, gb);
      Tri(bx, by, bz, tx + wx * 2.0f, ty - 0.05f * scale, tz + wz * 2.0f, tx, ty + 0.08f * scale, tz, gr * 0.8f, gg * 0.8f, gb);
    }
  }

 private:
  std::vector<CV>& o_;
  uint32_t rnd_ = 20240601u;
};

// Piso, techo, paredes y luces
template <class CV>
void BuildShell(Builder<CV>& B) {
  const float F = kFloorY, C = kCeilY, W = kHalfW, D = kHalfD;
  float p[12];
  // piso de marmol: baldosas de 1.5 m con tono apenas distinto
  for (int i = 0; i < 6; ++i) {
    for (int k = 0; k < 6; ++k) {
      const float x0 = -W + i * (2 * W / 6), x1 = x0 + 2 * W / 6 - 0.012f;
      const float z0 = -D + k * (2 * D / 6), z1 = z0 + 2 * D / 6 - 0.012f;
      const float v = 0.60f + 0.10f * B.Rand();
      float q[12] = {x0, F, z0, x1, F, z0, x1, F, z1, x0, F, z1};
      B.Quad(q, v * 0.92f, v * 0.92f, v);
    }
  }
  // techo
  float c[12] = {-W, C, -D, W, C, -D, W, C, D, -W, C, D};
  B.Quad(c, 0.34f, 0.33f, 0.37f);
  // paredes (grises calidos)
  const float wc[3] = {0.40f, 0.39f, 0.43f};
  float n[12] = {-W, F, -D, W, F, -D, W, C, -D, -W, C, -D};
  B.Quad(n, wc[0], wc[1], wc[2]);
  float s[12] = {W, F, D, -W, F, D, -W, C, D, W, C, D};
  B.Quad(s, wc[0] * 0.9f, wc[1] * 0.9f, wc[2] * 0.9f);
  float w[12] = {-W, F, D, -W, F, -D, -W, C, -D, -W, C, D};
  B.Quad(w, wc[0] * 0.95f, wc[1] * 0.95f, wc[2] * 0.95f);
  // pared este: base y parte alta; el ventanal va entre ambas
  float eb[12] = {W, F, -D, W, F, D, W, F + 0.15f, D, W, F + 0.15f, -D};
  B.Quad(eb, 0.12f, 0.12f, 0.15f);
  float et[12] = {W, C - 0.10f, -D, W, C - 0.10f, D, W, C, D, W, C, -D};
  B.Quad(et, 0.30f, 0.30f, 0.34f);
  // luces del techo: dos marcos concentricos calidos + spots
  const float lw[3] = {1.0f, 0.82f, 0.55f};
  auto frame = [&](float x0, float x1, float z0, float z1, float t) {
    const float y = C - 0.01f;
    B.Glow((x0 + x1) / 2, y, z0, (x1 - x0) / 2, 0.004f, t, lw[0], lw[1], lw[2]);
    B.Glow((x0 + x1) / 2, y, z1, (x1 - x0) / 2, 0.004f, t, lw[0], lw[1], lw[2]);
    B.Glow(x0, y, (z0 + z1) / 2, t, 0.004f, (z1 - z0) / 2, lw[0], lw[1], lw[2]);
    B.Glow(x1, y, (z0 + z1) / 2, t, 0.004f, (z1 - z0) / 2, lw[0], lw[1], lw[2]);
  };
  frame(-3.4f, 3.6f, -3.3f, 2.6f, 0.035f);
  frame(-2.6f, 2.8f, -2.5f, 1.8f, 0.03f);
  for (int i = 0; i < 5; ++i)
    for (int k = 0; k < 4; ++k) B.Glow(-3.0f + i * 1.5f, C - 0.01f, -2.4f + k * 1.6f, 0.06f, 0.004f, 0.06f, 1.0f, 0.95f, 0.8f);
  // zocalo con luz calida abajo de las paredes oeste y sur
  B.Glow(-W + 0.03f, F + 0.03f, 0.0f, 0.015f, 0.012f, D - 0.1f, 1.0f, 0.78f, 0.45f);
  B.Glow(0.0f, F + 0.03f, D - 0.03f, W - 0.1f, 0.012f, 0.015f, 1.0f, 0.78f, 0.45f);
  (void)p;
}

// Pared norte: marmol con tele y luces, listones de madera, consola
template <class CV>
void BuildTvWall(Builder<CV>& B) {
  const float F = kFloorY, C = kCeilY, Z = -kHalfD;
  // panel de marmol claro
  B.Box(-0.2f, (F + C) * 0.5f, Z + 0.04f, 2.45f, (C - F) * 0.5f - 0.02f, 0.04f, 0.78f, 0.78f, 0.82f);
  for (int i = 0; i < 14; ++i) {  // vetas
    const float x = -2.5f + 5.0f * B.Rand(), y = F + 0.2f + (C - F - 0.4f) * B.Rand(), l = 0.3f + 0.7f * B.Rand();
    const float d = 0.25f * (B.Rand() - 0.5f);
    float q[12] = {x, y, Z + 0.081f, x + l, y + d, Z + 0.081f, x + l, y + d + 0.012f, Z + 0.081f, x, y + 0.012f, Z + 0.081f};
    B.Quad(q, 0.52f, 0.52f, 0.58f);
  }
  // tele grande (negra con leve brillo azul) y marco de luz calida
  B.Box(-0.2f, -0.05f, Z + 0.10f, 1.75f, 0.52f, 0.02f, 0.015f, 0.018f, 0.03f);
  B.Box(-0.2f, -0.05f, Z + 0.087f, 1.80f, 0.56f, 0.004f, 0.9f, 0.7f, 0.4f, true);
  B.Box(-0.2f, -0.05f, Z + 0.120f, 1.70f, 0.47f, 0.003f, 0.02f, 0.03f, 0.07f);
  // listones de madera oscura a cada lado
  for (int side = 0; side < 2; ++side) {
    const float x0 = side ? 2.35f : -3.55f;
    for (int i = 0; i < 9; ++i)
      B.Box(x0 + i * 0.13f, (F + C) * 0.5f, Z + 0.07f, 0.045f, (C - F) * 0.5f - 0.01f, 0.07f, 0.17f, 0.16f, 0.17f);
  }
  // luz vertical calida junto al panel
  B.Glow(2.3f, (F + C) * 0.5f, Z + 0.10f, 0.012f, (C - F) * 0.5f - 0.05f, 0.012f, 1.0f, 0.78f, 0.45f);
  B.Glow(-2.7f, (F + C) * 0.5f, Z + 0.10f, 0.012f, (C - F) * 0.5f - 0.05f, 0.012f, 1.0f, 0.78f, 0.45f);
  // consola baja blanca y negra con luz inferior
  B.Box(-0.2f, F + 0.22f, Z + 0.32f, 2.3f, 0.12f, 0.22f, 0.12f, 0.12f, 0.14f);
  B.Box(-1.2f, F + 0.22f, Z + 0.54f, 1.1f, 0.115f, 0.005f, 0.80f, 0.80f, 0.83f);
  B.Box(1.0f, F + 0.22f, Z + 0.54f, 1.1f, 0.115f, 0.005f, 0.80f, 0.80f, 0.83f);
  B.Box(-0.2f, F + 0.10f, Z + 0.32f, 2.2f, 0.012f, 0.22f, 1.0f, 0.8f, 0.5f, true);
  B.Box(-0.2f, F + 0.36f, Z + 0.30f, 0.45f, 0.03f, 0.13f, 0.05f, 0.05f, 0.06f);  // reproductor
  B.Box(1.6f, F + 0.40f, Z + 0.30f, 0.06f, 0.06f, 0.06f, 0.1f, 0.1f, 0.12f);
  B.Box(-1.6f, F + 0.42f, Z + 0.30f, 0.07f, 0.07f, 0.07f, 0.1f, 0.1f, 0.12f);
  B.Plant(-2.1f, Z + 0.5f, 0.9f);
  B.Plant(2.0f, Z + 0.5f, 1.1f);
}

// Pared oeste: estantes con libros y plantas
template <class CV>
void BuildShelves(Builder<CV>& B) {
  const float F = kFloorY, X = -kHalfW;
  for (int i = 0; i < 4; ++i) {
    const float y = F + 0.9f + i * 0.55f;
    B.Box(X + 0.18f, y, -1.0f, 0.18f, 0.02f, 1.7f, 0.10f, 0.10f, 0.12f);
    B.Box(X + 0.03f, y - 0.01f, -1.0f, 0.01f, 0.012f, 1.7f, 1.0f, 0.8f, 0.5f, true);
    float z = -2.6f;
    while (z < 0.4f) {
      const float w = 0.025f + 0.03f * B.Rand(), h = 0.18f + 0.12f * B.Rand();
      if (B.Rand() < 0.3f) { z += 0.15f + 0.2f * B.Rand(); continue; }
      const float v = B.Rand();
      B.Box(X + 0.18f, y + 0.02f + h * 0.5f, z, 0.11f, h * 0.5f, w, 0.2f + 0.7f * v, 0.2f + 0.5f * B.Rand(), 0.2f + 0.5f * B.Rand());
      z += w * 2 + 0.005f;
    }
  }
  B.Box(X + 0.1f, (F + kCeilY) * 0.5f, -1.0f, 0.1f, (kCeilY - F) * 0.5f, 0.03f, 0.10f, 0.10f, 0.12f);
  B.Box(X + 0.1f, (F + kCeilY) * 0.5f, -2.75f, 0.1f, (kCeilY - F) * 0.5f, 0.03f, 0.10f, 0.10f, 0.12f);
  B.Box(X + 0.1f, (F + kCeilY) * 0.5f, 0.75f, 0.1f, (kCeilY - F) * 0.5f, 0.03f, 0.10f, 0.10f, 0.12f);
  B.Plant(-3.7f, 1.9f, 1.5f, 0.5f);
  B.Plant(-3.9f, 3.1f, 0.9f);
  // cuadro abstracto en la pared sur
  B.Box(-1.5f, 0.1f, kHalfD - 0.03f, 0.45f, 0.65f, 0.02f, 0.9f, 0.9f, 0.92f);
  B.Box(-1.5f, 0.1f, kHalfD - 0.055f, 0.37f, 0.57f, 0.006f, 0.08f, 0.08f, 0.1f);
  B.Box(-1.62f, 0.2f, kHalfD - 0.065f, 0.12f, 0.25f, 0.004f, 0.6f, 0.6f, 0.65f);
  B.Box(-1.38f, -0.1f, kHalfD - 0.065f, 0.15f, 0.2f, 0.004f, 0.25f, 0.25f, 0.3f);
}

// Pared este: ventanal con ciudad de noche
template <class CV>
void BuildWindowWall(Builder<CV>& B) {
  const float F = kFloorY, C = kCeilY, X = kHalfW, D = kHalfD;
  // cielo en degradado, muy lejos
  const float lo[3] = {0.02f, 0.04f, 0.12f}, mid[3] = {0.12f, 0.22f, 0.52f}, hi[3] = {0.01f, 0.02f, 0.09f};
  float s1[12] = {70, -40, -110, 70, -40, 110, 70, -6, 110, 70, -6, -110};
  float s2[12] = {70, -6, -110, 70, -6, 110, 70, 70, 110, 70, 70, -110};
  B.Grad(s1, lo, mid);
  B.Grad(s2, mid, hi);
  // edificios
  for (int i = 0; i < 38; ++i) {
    const float bx = 12.0f + 40.0f * B.Rand(), bz = -30.0f + 60.0f * B.Rand();
    const float hx = 2.0f + 3.0f * B.Rand(), hz = 1.5f + 3.5f * B.Rand();
    const float top = -14.0f + 24.0f * B.Rand() * B.Rand() + (i % 9 == 0 ? 12.0f : 0.0f);
    const float bot = -45.0f;
    const float cy = (top + bot) * 0.5f, hy = (top - bot) * 0.5f;
    const float shade = 0.04f + 0.05f * B.Rand();
    B.Box(bx, cy, bz, hx, hy, hz, shade, shade * 1.4f, shade * 2.6f);
    const int nw = 11;
    for (int k = 0; k < nw; ++k) {
      const float wy = top - 1.0f - (top - bot - 6.0f) * B.Rand() * 0.45f;
      const float wz = bz + (B.Rand() * 2 - 1) * (hz - 0.4f);
      const float t = B.Rand();
      float r = 1.0f, g = 0.85f, bl = 0.55f;
      if (t > 0.65f) { r = 0.5f; g = 0.85f; bl = 1.0f; }
      B.Glow(bx - hx - 0.02f, wy, wz, 0.02f, 0.28f, 0.35f + 0.3f * B.Rand(), r, g, bl);
    }
    if (i % 9 == 0) {  // torres con punta luminosa
      B.Glow(bx - hx - 0.03f, top + 0.8f, bz, 0.05f, 1.0f, 0.06f, 0.4f, 0.85f, 1.0f);
      B.Glow(bx - hx - 0.03f, top - 0.4f, bz, 0.04f, 0.4f, hz * 0.8f, 0.5f, 0.8f, 1.0f);
    }
  }
  // balcon, baranda y marcos del ventanal
  B.Box(X + 0.9f, F - 0.05f, 0.0f, 0.9f, 0.05f, D, 0.08f, 0.08f, 0.1f);
  B.Box(X + 1.75f, F + 0.55f, 0.0f, 0.02f, 0.55f, D, 0.04f, 0.05f, 0.09f);
  B.Box(X + 1.75f, F + 1.1f, 0.0f, 0.03f, 0.02f, D, 0.04f, 0.04f, 0.05f);
  for (int i = 0; i <= 6; ++i) {
    const float z = -D + i * (2 * D / 6);
    B.Box(X - 0.03f, (F + C) * 0.5f + 0.02f, z, 0.04f, (C - F) * 0.5f - 0.07f, 0.035f, 0.03f, 0.03f, 0.04f);
  }
  B.Box(X - 0.03f, F + 0.16f, 0.0f, 0.04f, 0.02f, D, 0.03f, 0.03f, 0.04f);
  B.Box(X - 0.03f, C - 0.10f, 0.0f, 0.04f, 0.02f, D, 0.03f, 0.03f, 0.04f);
  B.Plant(X - 0.5f, -3.6f, 1.0f);
  B.Plant(X - 0.5f, 3.4f, 1.3f);
  // lampara de pie
  B.Box(4.0f, F + 0.8f, -3.2f, 0.015f, 0.8f, 0.015f, 0.05f, 0.05f, 0.06f);
  B.Box(4.0f, F + 1.62f, -3.2f, 0.32f, 0.06f, 0.32f, 0.04f, 0.04f, 0.05f);
  B.Box(4.0f, F + 1.55f, -3.2f, 0.28f, 0.012f, 0.28f, 1.0f, 0.85f, 0.55f, true);
}

// Muebles: sillon en L, mesa ratona, alfombra
template <class CV>
void BuildFurniture(Builder<CV>& B) {
  const float F = kFloorY;
  // alfombra oscura con cuadricula clara
  B.Box(1.3f, F + 0.006f, -0.6f, 2.1f, 0.006f, 1.7f, 0.15f, 0.14f, 0.18f);
  for (int i = -2; i <= 2; ++i) {
    B.Box(1.3f + i * 0.8f, F + 0.014f, -0.6f, 0.006f, 0.002f, 1.65f, 0.38f, 0.37f, 0.42f);
    B.Box(1.3f, F + 0.014f, -0.6f + i * 0.65f, 2.05f, 0.002f, 0.006f, 0.38f, 0.37f, 0.42f);
  }
  // sillon: base, asiento, respaldo, apoyabrazos, chaise
  const float sc[3] = {0.30f, 0.30f, 0.34f};
  B.Box(3.35f, F + 0.09f, -0.4f, 0.55f, 0.09f, 2.05f, 0.06f, 0.06f, 0.07f);
  B.Box(3.35f, F + 0.30f, -0.4f, 0.50f, 0.12f, 2.0f, sc[0], sc[1], sc[2]);
  B.Box(3.78f, F + 0.62f, -0.4f, 0.12f, 0.30f, 2.0f, sc[0] * 0.9f, sc[1] * 0.9f, sc[2] * 0.9f);
  B.Box(3.35f, F + 0.42f, -2.48f, 0.55f, 0.28f, 0.12f, sc[0] * 0.85f, sc[1] * 0.85f, sc[2] * 0.85f);
  B.Box(3.35f, F + 0.42f, 1.68f, 0.55f, 0.28f, 0.12f, sc[0] * 0.85f, sc[1] * 0.85f, sc[2] * 0.85f);
  B.Box(2.2f, F + 0.09f, 1.1f, 0.75f, 0.09f, 0.55f, 0.06f, 0.06f, 0.07f);
  B.Box(2.2f, F + 0.30f, 1.1f, 0.70f, 0.12f, 0.52f, sc[0], sc[1], sc[2]);
  B.Box(2.2f, F + 0.42f, 1.62f, 0.70f, 0.22f, 0.07f, sc[0] * 0.9f, sc[1] * 0.9f, sc[2] * 0.9f);
  // almohadones
  B.Box(3.55f, F + 0.62f, -1.6f, 0.10f, 0.20f, 0.22f, 0.12f, 0.12f, 0.15f);
  B.Box(3.55f, F + 0.62f, -0.6f, 0.10f, 0.20f, 0.22f, 0.62f, 0.62f, 0.66f);
  B.Box(3.55f, F + 0.62f, 0.4f, 0.10f, 0.20f, 0.22f, 0.10f, 0.10f, 0.13f);
  B.Box(3.55f, F + 0.62f, 1.2f, 0.10f, 0.20f, 0.22f, 0.45f, 0.45f, 0.5f);
  // mesa ratona negra con luz blanca abajo
  B.Box(1.3f, F + 0.30f, -0.6f, 0.72f, 0.03f, 0.50f, 0.04f, 0.04f, 0.06f);
  B.Box(1.3f, F + 0.16f, -0.6f, 0.66f, 0.14f, 0.44f, 0.07f, 0.07f, 0.09f);
  B.Box(1.3f, F + 0.04f, -0.6f, 0.68f, 0.01f, 0.46f, 0.7f, 0.75f, 1.0f, true);
  B.Box(1.5f, F + 0.36f, -0.6f, 0.13f, 0.03f, 0.1f, 0.12f, 0.12f, 0.14f);
  B.Box(1.5f, F + 0.40f, -0.6f, 0.13f, 0.01f, 0.1f, 0.85f, 0.85f, 0.88f);
  B.Box(1.1f, F + 0.36f, -0.45f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.06f);
  B.Box(1.1f, F + 0.42f, -0.45f, 0.012f, 0.012f, 0.012f, 1.0f, 0.8f, 0.4f, true);
  B.Plant(1.05f, -0.85f, 0.28f, 0.25f);
}

template <class CV>
void BuildLivingRoom(std::vector<CV>& out) {
  Builder<CV> B(out);
  BuildShell(B);
  BuildTvWall(B);
  BuildShelves(B);
  BuildWindowWall(B);
  BuildFurniture(B);
}

}  // namespace livingroom
}  // namespace vros
#endif  // VROS_LIVING_ROOM_H_
