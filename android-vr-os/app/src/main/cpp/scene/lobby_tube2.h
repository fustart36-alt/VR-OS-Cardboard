// Segundo tubo (sala sur): decorativo, con un pino pequeno detras del vidrio. Sin funcion.
#pragma once
#include <cmath>
#include <vector>
#include "scene/lobby_custom.h"

namespace lobby {

constexpr float kTube2Z = 14.6f;

template <class CV>
void Cone(std::vector<CV>& o, const Ctx& c, float cx, float cz, float r, float y0, float y1, C3 col, int seg) {
  for (int i = 0; i < seg; ++i) {
    const float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg, am = 0.5f * (a0 + a1);
    const V3 n{std::cos(am) * 0.8f, 0.6f, std::sin(am) * 0.8f};
    const V3 b0{cx + std::cos(a0) * r, y0, cz + std::sin(a0) * r}, b1{cx + std::cos(a1) * r, y0, cz + std::sin(a1) * r};
    const V3 ap{cx, y1, cz};
    const float v = 0.85f + 0.3f * Hs(static_cast<float>(i), y0 * 7.0f);
    const C3 k = monomodel::Scale(col, v);
    Tri(o, b0, Lit(c, k, b0, n), b1, Lit(c, k, b1, n), ap, Lit(c, k, ap, n));
  }
}

template <class CV>
void BuildTube2(std::vector<CV>& o, Ctx& c) {
  const float z = kTube2Z;
  const C3 g{0.07f, 0.075f, 0.085f};
  Cyl(o, c, 0.0f, z, kTubeR + 0.18f, F, F + kPlinthH, g, 28);
  Cyl(o, c, 0.0f, z, kTubeR + 0.18f, kTubeTop, kTubeTop + 0.25f, g, 28);
  const C3 w{1.0f, 0.74f, 0.42f};
  for (int i = 0; i < 28; ++i) {
    const float a0 = 6.2831853f * i / 28, a1 = 6.2831853f * (i + 1) / 28;
    const float r0 = kTubeR * 0.86f, r1 = kTubeR * 0.96f, y = F + kPlinthH + 0.004f;
    const V3 p0{std::cos(a0) * r0, y, z + std::sin(a0) * r0}, p1{std::cos(a0) * r1, y, z + std::sin(a0) * r1};
    const V3 p2{std::cos(a1) * r1, y, z + std::sin(a1) * r1}, p3{std::cos(a1) * r0, y, z + std::sin(a1) * r0};
    Tri(o, p0, w, p1, w, p2, w);
    Tri(o, p0, w, p2, w, p3, w);
  }
  for (int k = 0; k < 4; ++k) {
    const float a = 0.785398f + 1.570796f * k;
    Cyl(o, c, std::cos(a) * (kTubeR + 0.02f), z + std::sin(a) * (kTubeR + 0.02f), 0.035f, F + kPlinthH, kTubeTop, g, 8);
  }
  c.boxes.push_back({-kTubeR - 0.18f, F, z - kTubeR - 0.18f, kTubeR + 0.18f, kTubeTop + 0.25f, z + kTubeR + 0.18f, g});
  // Contenido: tierra, tronco y copa de pino
  Cyl(o, c, 0.0f, z, 0.85f, F + kPlinthH, F + kPlinthH + 0.06f, {0.05f, 0.035f, 0.03f}, 20);
  Cyl(o, c, 0.0f, z, 0.07f, F + kPlinthH + 0.06f, F + 1.9f, {0.20f, 0.12f, 0.07f}, 8);
  const C3 pine{0.05f, 0.16f, 0.09f};
  Cone(o, c, 0.0f, z, 0.78f, F + 1.15f, F + 2.0f, pine, 12);
  Cone(o, c, 0.0f, z, 0.56f, F + 1.75f, F + 2.6f, pine, 12);
  Cone(o, c, 0.0f, z, 0.34f, F + 2.35f, F + 3.15f, pine, 12);
  // Ventanas y plantas de la sala
  Window(o, c, {-2.8f, F + 2.0f, 19.6f}, {0, 0, -1}, 1.5f, 1.5f, 40);
  Window(o, c, {2.8f, F + 2.0f, 19.6f}, {0, 0, -1}, 1.5f, 1.5f, 41);
  for (int sx = -1; sx <= 1; sx += 2) {
    Plant(o, c, sx * 4.4f, 19.0f, sx + 50);
    Plant(o, c, sx * 4.4f, 10.4f, sx + 52);
  }
}

template <class CV>
void BuildGlass2(std::vector<CV>& g) {
  const int seg = 28;
  const float y0 = F + kPlinthH, y1 = kTubeTop, r = kTubeR - 0.02f, z = kTube2Z;
  for (int i = 0; i < seg; ++i) {
    const float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg;
    const float shine = (i % 7 == 0) ? 0.22f : 0.07f;
    const V3 p00{std::cos(a0) * r, y0, z + std::sin(a0) * r}, p01{std::cos(a0) * r, y1, z + std::sin(a0) * r};
    const V3 p10{std::cos(a1) * r, y0, z + std::sin(a1) * r}, p11{std::cos(a1) * r, y1, z + std::sin(a1) * r};
    auto v = [&](V3 p) { g.push_back({p.x, p.y, p.z, 0.60f, 0.82f, 0.95f, shine}); };
    v(p00); v(p10); v(p11); v(p00); v(p11); v(p01);
  }
}

}  // namespace lobby
