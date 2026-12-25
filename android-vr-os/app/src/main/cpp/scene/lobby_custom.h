// Sala de personalizacion: tubo transparente con el personaje, consola tactil y paleta de colores.
#pragma once
#include <cmath>
#include <vector>
#include "scene/lobby_computer.h"
#include "scene/lobby_train.h"
#include "scene/lobby_decor.h"

namespace lobby {

constexpr float kTubeX = 17.2f, kTubeR = 1.0f, kPlinthH = 0.30f;
constexpr float kTubeTop = F + 3.3f;
constexpr float kCusW = 1.30f, kCusH = 0.65f, kCusTilt = 0.35f;

inline ScrFrame CusScr() {
  return {{15.2f, F + 0.62f, 0.0f}, {0, 0, 1}, {std::sin(kCusTilt), std::cos(kCusTilt), 0}, {-std::cos(kCusTilt), std::sin(kCusTilt), 0}};
}
inline V3 MonkeyPos() { return {kTubeX, F + 1.55f, 0.0f}; }

// Paletas: pelaje (oscuro, claro) y pecho/cara (tono medio, tono claro)
constexpr int kNumPal = 8;
inline const float (*FurPal())[6] {
  static const float k[kNumPal][6] = {
      {0.20f, 0.13f, 0.11f, 0.30f, 0.20f, 0.18f}, {0.10f, 0.10f, 0.12f, 0.20f, 0.20f, 0.23f},
      {0.32f, 0.13f, 0.08f, 0.48f, 0.22f, 0.12f}, {0.45f, 0.32f, 0.14f, 0.62f, 0.46f, 0.22f},
      {0.55f, 0.55f, 0.58f, 0.72f, 0.72f, 0.75f}, {0.10f, 0.20f, 0.14f, 0.18f, 0.32f, 0.22f},
      {0.12f, 0.18f, 0.30f, 0.20f, 0.30f, 0.46f}, {0.22f, 0.13f, 0.30f, 0.36f, 0.22f, 0.48f}};
  return k;
}
inline const float (*ChestPal())[6] {
  static const float k[kNumPal][6] = {
      {0.80f, 0.62f, 0.42f, 0.90f, 0.76f, 0.54f}, {0.78f, 0.78f, 0.78f, 0.95f, 0.95f, 0.93f},
      {0.45f, 0.46f, 0.50f, 0.62f, 0.63f, 0.67f}, {0.85f, 0.55f, 0.20f, 0.95f, 0.72f, 0.35f},
      {0.80f, 0.55f, 0.55f, 0.92f, 0.75f, 0.72f}, {0.45f, 0.72f, 0.62f, 0.65f, 0.86f, 0.78f},
      {0.45f, 0.62f, 0.82f, 0.68f, 0.80f, 0.92f}, {0.10f, 0.10f, 0.11f, 0.20f, 0.20f, 0.22f}};
  return k;
}
inline void ApplyAppearance(int fur, int chest) {
  fur = std::min(std::max(fur, 0), kNumPal - 1);
  chest = std::min(std::max(chest, 0), kNumPal - 1);
  monomodel::Pal& p = monomodel::PM();
  const float* f = FurPal()[fur];
  const float* c = ChestPal()[chest];
  p.dark = {f[0], f[1], f[2]}; p.rust = {f[3], f[4], f[5]};
  p.tan = {c[0], c[1], c[2]}; p.cream = {c[3], c[4], c[5]};
}

template <class CV>
void Cyl(std::vector<CV>& o, const Ctx& c, float cx, float cz, float r, float y0, float y1, C3 col, int seg) {
  for (int i = 0; i < seg; ++i) {
    const float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg;
    const V3 n0{std::cos(a0), 0, std::sin(a0)}, n1{std::cos(a1), 0, std::sin(a1)};
    const V3 p00{cx + n0.x * r, y0, cz + n0.z * r}, p01{cx + n0.x * r, y1, cz + n0.z * r};
    const V3 p10{cx + n1.x * r, y0, cz + n1.z * r}, p11{cx + n1.x * r, y1, cz + n1.z * r};
    const C3 c00 = Lit(c, col, p00, n0), c01 = Lit(c, col, p01, n0), c10 = Lit(c, col, p10, n1), c11 = Lit(c, col, p11, n1);
    Tri(o, p00, c00, p10, c10, p11, c11);
    Tri(o, p00, c00, p11, c11, p01, c01);
    const V3 up{0, 1, 0};
    const C3 ct = Lit(c, col, V3{cx, y1, cz}, up);
    Tri(o, V3{cx, y1, cz}, ct, p01, c01, p11, c11);
  }
}

template <class CV>
void BuildCustomRoom(std::vector<CV>& o, Ctx& c) {
  // Tubo: plinto, anillo de luz, tapa y colision
  const C3 g{0.07f, 0.075f, 0.085f};
  Cyl(o, c, kTubeX, 0.0f, kTubeR + 0.18f, F, F + kPlinthH, g, 28);
  Cyl(o, c, kTubeX, 0.0f, kTubeR + 0.18f, kTubeTop, kTubeTop + 0.25f, g, 28);
  const C3 w{1.0f, 0.74f, 0.42f};
  for (int i = 0; i < 28; ++i) {  // anillo luminoso sobre el plinto
    const float a0 = 6.2831853f * i / 28, a1 = 6.2831853f * (i + 1) / 28;
    const float r0 = kTubeR * 0.86f, r1 = kTubeR * 0.96f, y = F + kPlinthH + 0.004f;
    const V3 p0{kTubeX + std::cos(a0) * r0, y, std::sin(a0) * r0}, p1{kTubeX + std::cos(a0) * r1, y, std::sin(a0) * r1};
    const V3 p2{kTubeX + std::cos(a1) * r1, y, std::sin(a1) * r1}, p3{kTubeX + std::cos(a1) * r0, y, std::sin(a1) * r0};
    Tri(o, p0, w, p1, w, p2, w);
    Tri(o, p0, w, p2, w, p3, w);
  }
  for (int k = 0; k < 4; ++k) {  // montantes de metal
    const float a = 0.785398f + 1.570796f * k;
    Cyl(o, c, kTubeX + std::cos(a) * (kTubeR + 0.02f), std::sin(a) * (kTubeR + 0.02f), 0.035f, F + kPlinthH, kTubeTop, g, 8);
  }
  c.boxes.push_back({kTubeX - kTubeR - 0.18f, F, -kTubeR - 0.18f, kTubeX + kTubeR + 0.18f, kTubeTop + 0.25f, kTubeR + 0.18f, g});
  // Consola tactil
  Box base{14.90f, F, -0.95f, 15.70f, F + 0.28f, 0.95f, {0.20f, 0.12f, 0.08f}};
  c.boxes.push_back(base);
  SideFaces(o, c, base, false);
  TopFace(o, c, base, {0.10f, 0.10f, 0.11f});
  const ScrFrame s = CusScr();
  OBox(o, c, monomodel::Sub(s.c, monomodel::Mul(s.n, 0.03f)), s.r, s.u, s.n, kCusW * 0.5f + 0.04f, kCusH * 0.5f + 0.04f, 0.03f,
       {0.06f, 0.065f, 0.075f});
}

template <class CV>
void BuildGlass2(std::vector<CV>& g);
// Vidrio del tubo (transparente): se dibuja con mezcla y sin escribir profundidad
template <class CV>
void BuildGlass(std::vector<CV>& g) {
  const int seg = 28;
  const float y0 = F + kPlinthH, y1 = kTubeTop, r = kTubeR - 0.02f;
  for (int i = 0; i < seg; ++i) {
    const float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg;
    const float shine = (i % 7 == 0) ? 0.22f : 0.07f;
    const V3 p00{kTubeX + std::cos(a0) * r, y0, std::sin(a0) * r}, p01{kTubeX + std::cos(a0) * r, y1, std::sin(a0) * r};
    const V3 p10{kTubeX + std::cos(a1) * r, y0, std::sin(a1) * r}, p11{kTubeX + std::cos(a1) * r, y1, std::sin(a1) * r};
    auto v = [&](V3 p) { g.push_back({p.x, p.y, p.z, 0.60f, 0.82f, 0.95f, shine}); };
    v(p00); v(p10); v(p11); v(p00); v(p11); v(p01);
  }
  BuildGlass2(g);
}

template <class CV>
void BuildTube2(std::vector<CV>& o, Ctx& c);

template <class CV>
void BuildLobbyExtras(std::vector<CV>& o, Ctx& c) {
  c.lamps.push_back({0, F + 3.4f, -0.83f});
  BuildComputer(o, c);
  BuildCustomRoom(o, c);
  BuildTraining(o, c);
  BuildDecor(o, c);
  BuildTube2(o, c);
}

template <class V>
inline void CusQuad(std::vector<V>& q) {
  const ScrFrame s = CusScr();
  const float w = kCusW * 0.5f, h = kCusH * 0.5f;
  auto P = [&](float a, float b, float u, float v) {
    return PV{s.c.x + s.r.x * a + s.u.x * b + s.n.x * 0.002f, s.c.y + s.r.y * a + s.u.y * b + s.n.y * 0.002f,
              s.c.z + s.r.z * a + s.u.z * b + s.n.z * 0.002f, u, v};
  };
  const PV bl = P(-w, -h, 0, 1), br = P(w, -h, 1, 1), tr = P(w, h, 1, 0), tl = P(-w, h, 0, 0);
  q.push_back(bl); q.push_back(br); q.push_back(tr);
  q.push_back(bl); q.push_back(tr); q.push_back(tl);
}

// Muestra bajo (tu,tv): parte*8 + indice, o -1
inline int CusTarget(float tu, float tv) {
  for (int p = 0; p < 2; ++p) {
    const float y0 = p == 0 ? 0.30f : 0.67f;
    if (tv < y0 || tv > y0 + 0.20f) continue;
    for (int i = 0; i < kNumPal; ++i) {
      const float x0 = 0.05f + i * 0.1125f;
      if (tu >= x0 && tu <= x0 + 0.10f) return p * 8 + i;
    }
  }
  return -1;
}

inline bool CusHit(V3 o, V3 d, float maxT, float* tu, float* tv) {
  const ScrFrame s = CusScr();
  const float den = monomodel::Dot(d, s.n);
  if (den > -1e-4f) return false;
  const float t = monomodel::Dot(monomodel::Sub(s.c, o), s.n) / den;
  if (t < 0.05f || t > maxT) return false;
  const V3 r = monomodel::Sub(monomodel::Add(o, monomodel::Mul(d, t)), s.c);
  const float a = monomodel::Dot(r, s.r) / (kCusW * 0.5f), b = monomodel::Dot(r, s.u) / (kCusH * 0.5f);
  if (std::fabs(a) > 1.0f || std::fabs(b) > 1.0f) return false;
  *tu = (a + 1.0f) * 0.5f;
  *tv = (1.0f - b) * 0.5f;
  return true;
}
inline bool CusPoke(V3 p, float* dist, float* tu, float* tv) {
  const ScrFrame s = CusScr();
  const V3 r = monomodel::Sub(p, s.c);
  *dist = monomodel::Dot(r, s.n);
  const float a = monomodel::Dot(r, s.r) / (kCusW * 0.5f), b = monomodel::Dot(r, s.u) / (kCusH * 0.5f);
  if (std::fabs(a) > 1.0f || std::fabs(b) > 1.0f) return false;
  *tu = (a + 1.0f) * 0.5f;
  *tv = (1.0f - b) * 0.5f;
  return true;
}

}  // namespace lobby
