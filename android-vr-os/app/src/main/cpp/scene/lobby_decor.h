// Decoracion del lobby: ventanas con paisaje nocturno, plantas, bancos, alfombra, vigas y lampara colgante.
#pragma once
#include <cmath>
#include <vector>
#include "scene/lobby_computer.h"

namespace lobby {

template <class CV>
void Q4(std::vector<CV>& o, V3 a, V3 b, V3 c, V3 d, C3 ca, C3 cb, C3 cc, C3 cd) {
  Tri(o, a, ca, b, cb, c, cc);
  Tri(o, a, ca, c, cc, d, cd);
}

// Ventana decorativa sobre una pared. n = normal hacia el interior de la sala; ctr sobre el plano de la pared.
template <class CV>
void Window(std::vector<CV>& o, Ctx& c, V3 ctr, V3 n, float w, float h, int seed) {
  const V3 r{n.z, 0.0f, -n.x};
  auto P = [&](float a, float b, float d) { return V3{ctr.x + r.x * a + n.x * d, ctr.y + b, ctr.z + r.z * a + n.z * d}; };
  static const C3 tops[3] = {{0.02f, 0.04f, 0.12f}, {0.06f, 0.07f, 0.20f}, {0.10f, 0.16f, 0.30f}};
  static const C3 mids[3] = {{0.05f, 0.09f, 0.22f}, {0.35f, 0.22f, 0.30f}, {0.45f, 0.42f, 0.50f}};
  static const C3 hors[3] = {{0.18f, 0.22f, 0.38f}, {0.85f, 0.52f, 0.28f}, {0.95f, 0.72f, 0.48f}};
  const int k = ((seed % 3) + 3) % 3;
  const float hw = w * 0.5f, hh = h * 0.5f, yb = -hh, ym = -0.1f * h;
  // Cielo en dos franjas
  Q4(o, P(-hw, yb, 0.015f), P(hw, yb, 0.015f), P(hw, ym, 0.015f), P(-hw, ym, 0.015f), hors[k], hors[k], mids[k], mids[k]);
  Q4(o, P(-hw, ym, 0.015f), P(hw, ym, 0.015f), P(hw, hh, 0.015f), P(-hw, hh, 0.015f), mids[k], mids[k], tops[k], tops[k]);
  // Luna o sol
  const C3 sun = (k == 1) ? C3{1.0f, 0.70f, 0.35f} : C3{0.92f, 0.92f, 0.82f};
  const float mx = ((seed & 1) ? 0.22f : -0.20f) * w, my = (k == 1) ? -0.14f * h : 0.22f * h, mr = 0.08f * h;
  for (int i = 0; i < 10; ++i) {
    const float a0 = 6.2831853f * i / 10, a1 = 6.2831853f * (i + 1) / 10;
    Tri(o, P(mx, my, 0.03f), sun, P(mx + std::cos(a0) * mr, my + std::sin(a0) * mr, 0.03f), sun,
        P(mx + std::cos(a1) * mr, my + std::sin(a1) * mr, 0.03f), sun);
  }
  // Montanas lejanas
  const C3 mt{0.07f, 0.09f, 0.14f};
  float pa = -hw, pb = yb - 0.0f;
  float ph = yb + (0.12f + 0.14f * Hs(static_cast<float>(seed), 0.0f)) * h;
  for (int i = 1; i <= 5; ++i) {
    const float na = -hw + w * i / 5.0f;
    const float nh = yb + (0.10f + 0.20f * Hs(static_cast<float>(seed), static_cast<float>(i))) * h;
    Tri(o, P(pa, pb, 0.045f), mt, P(na, pb, 0.045f), mt, P(na, nh, 0.045f), mt);
    Tri(o, P(pa, pb, 0.045f), mt, P(na, nh, 0.045f), mt, P(pa, ph, 0.045f), mt);
    pa = na; ph = nh;
  }
  // Pinos
  const C3 tr{0.02f, 0.05f, 0.04f};
  for (int i = 0; i < 6; ++i) {
    const float a = -hw + w * (i + 0.5f + 0.25f * (Hs(static_cast<float>(seed), 10.0f + i) - 0.5f)) / 6.0f;
    const float th = (0.30f + 0.12f * Hs(static_cast<float>(seed), 20.0f + i)) * h, bw = 0.07f * h;
    Tri(o, P(a - bw, yb, 0.06f), tr, P(a + bw, yb, 0.06f), tr, P(a, yb + th * 0.62f, 0.06f), tr);
    Tri(o, P(a - bw * 0.7f, yb + th * 0.38f, 0.06f), tr, P(a + bw * 0.7f, yb + th * 0.38f, 0.06f), tr, P(a, yb + th, 0.06f), tr);
  }
  const C3 gr{0.015f, 0.03f, 0.025f};
  Q4(o, P(-hw, yb, 0.075f), P(hw, yb, 0.075f), P(hw, yb + 0.06f * h, 0.075f), P(-hw, yb + 0.06f * h, 0.075f), gr, gr, gr, gr);
  // Marco y travesanos (planos) y alfeizar
  const C3 fr{0.08f, 0.085f, 0.095f};
  const float t = 0.07f, m = 0.025f, d = 0.09f;
  auto bar = [&](float a0, float b0, float a1, float b1) { Q4(o, P(a0, b0, d), P(a1, b0, d), P(a1, b1, d), P(a0, b1, d), fr, fr, fr, fr); };
  bar(-hw - t, -hh - t, hw + t, -hh);
  bar(-hw - t, hh, hw + t, hh + t);
  bar(-hw - t, -hh, -hw, hh);
  bar(hw, -hh, hw + t, hh);
  bar(-m, -hh, m, hh);
  bar(-hw, 0.1f * h - m, hw, 0.1f * h + m);
  const V3 sc{ctr.x + n.x * 0.08f, ctr.y - hh - t - 0.035f, ctr.z + n.z * 0.08f};
  OBox(o, c, sc, r, {0, 1, 0}, n, hw + t + 0.06f, 0.035f, 0.10f, {0.20f, 0.12f, 0.07f});
}

// Planta en maceta con colision de la maceta
template <class CV>
void Plant(std::vector<CV>& o, Ctx& c, float x, float z, int seed) {
  Box pot{x - 0.3f, F, z - 0.3f, x + 0.3f, F + 0.55f, z + 0.3f, {0.14f, 0.145f, 0.16f}};
  c.boxes.push_back(pot);
  SideFaces(o, c, pot, false, &pot.col);
  TopFace(o, c, pot, {0.06f, 0.04f, 0.03f});
  const float y0 = F + 0.56f;
  for (int i = 0; i < 16; ++i) {
    const float a = 6.2831853f * i / 16 + Hs(static_cast<float>(seed), static_cast<float>(i)) * 0.4f;
    const float hgt = (i % 2 ? 0.9f : 1.35f) * (0.8f + 0.4f * Hs(static_cast<float>(seed + 7), static_cast<float>(i)));
    const float lean = (i % 2 ? 0.30f : 0.20f);
    const float cs = std::cos(a), sn = std::sin(a);
    const V3 b0{x + cs * 0.09f - sn * 0.045f, y0, z + sn * 0.09f + cs * 0.045f};
    const V3 b1{x + cs * 0.09f + sn * 0.045f, y0, z + sn * 0.09f - cs * 0.045f};
    const V3 tip{x + cs * (0.09f + lean), y0 + hgt, z + sn * (0.09f + lean)};
    const C3 cb = Lit(c, {0.04f, 0.10f, 0.06f}, b0, {0, 1, 0}), ct = Lit(c, {0.14f, 0.30f, 0.14f}, tip, {0, 1, 0});
    Tri(o, b0, cb, b1, cb, tip, ct);
  }
}

template <class CV>
void Bench(std::vector<CV>& o, Ctx& c, float x0, float z0, float x1, float z1) {
  Box b{x0, F, z0, x1, F + 0.45f, z1, {0.30f, 0.21f, 0.14f}};
  c.boxes.push_back(b);
  SideFaces(o, c, b, false, &b.col);
  TopFace(o, c, b, {0.17f, 0.12f, 0.09f});
}

template <class CV>
void BuildDecor(std::vector<CV>& o, Ctx& c) {
  const float K = kCenter, wy = F + 2.0f;
  // Ventanas de la sala central (junto a cada puerta)
  for (int s = -1; s <= 1; s += 2) {
    Window(o, c, {s * 2.75f, wy, -K}, {0, 0, 1}, 1.5f, 1.5f, s + 3);
    Window(o, c, {s * 2.75f, wy, K}, {0, 0, -1}, 1.5f, 1.5f, s + 5);
    Window(o, c, {K, wy, s * 2.75f}, {-1, 0, 0}, 1.5f, 1.5f, s + 7);
    Window(o, c, {-K, wy, s * 2.75f}, {1, 0, 0}, 1.5f, 1.5f, s + 9);
  }
  // Sala de personalizacion: ventana grande detras del tubo y cuatro laterales
  Window(o, c, {19.6f, F + 2.2f, 0.0f}, {-1, 0, 0}, 3.2f, 1.7f, 4);
  for (int s = -1; s <= 1; s += 2)
    for (int i = 0; i < 2; ++i) Window(o, c, {12.6f + 4.0f * i, wy, s * 5.0f}, {0, 0, static_cast<float>(-s)}, 1.5f, 1.5f, 11 + i + s);
  // Sala de entrenamiento
  for (int s = -1; s <= 1; s += 2) Window(o, c, {s * 1.8f, F + 3.0f, -21.6f}, {0, 0, 1}, 2.0f, 1.6f, 13 + s);
  Window(o, c, {6.0f, F + 3.0f, -12.6f}, {-1, 0, 0}, 2.0f, 1.6f, 17);
  Window(o, c, {6.0f, F + 3.0f, -16.1f}, {-1, 0, 0}, 2.0f, 1.6f, 18);
  // Plantas y bancos
  for (int sx = -1; sx <= 1; sx += 2)
    for (int sz = -1; sz <= 1; sz += 2) {
      Plant(o, c, sx * (K - 0.45f), sz * (K - 0.45f), sx * 3 + sz + 20);
      Plant(o, c, 14.6f + sx * 4.4f, sz * 4.4f, sx * 5 + sz + 30);
      Bench(o, c, sx > 0 ? 1.85f : -3.05f, sz > 0 ? K - 0.45f : -K + 0.02f, sx > 0 ? 3.05f : -1.85f, sz > 0 ? K - 0.02f : -K + 0.45f);
    }
  // Alfombra y anillo de brujula en el suelo de la sala central
  const float fy = F + 0.012f;
  Grid(o, c, {-2.2f, fy, -2.2f}, {4.4f, 0, 0}, {0, 0, 3.6f}, 5, 4, {0, 1, 0}, [&](V3, int i, int j) {
    return monomodel::Scale(C3{0.11f, 0.075f, 0.07f}, 0.85f + 0.3f * Hs(static_cast<float>(i), static_cast<float>(j) + 3.0f));
  });
  const C3 am{0.45f, 0.30f, 0.14f};
  auto strip = [&](float x0, float z0, float x1, float z1) {
    Q4(o, {x0, fy + 0.004f, z0}, {x1, fy + 0.004f, z0}, {x1, fy + 0.004f, z1}, {x0, fy + 0.004f, z1}, am, am, am, am);
  };
  strip(-2.1f, -2.1f, 2.1f, -2.06f); strip(-2.1f, 1.36f, 2.1f, 1.4f - 0.0f);
  strip(-2.1f, -2.1f, -2.06f, 1.4f); strip(2.06f, -2.1f, 2.1f, 1.4f);
  for (int i = 0; i < 28; ++i) {
    const float a0 = 6.2831853f * i / 28, a1 = 6.2831853f * (i + 1) / 28, r0 = 3.0f, r1 = 3.06f;
    Q4(o, {std::cos(a0) * r0, fy + 0.004f, std::sin(a0) * r0}, {std::cos(a1) * r0, fy + 0.004f, std::sin(a1) * r0},
       {std::cos(a1) * r1, fy + 0.004f, std::sin(a1) * r1}, {std::cos(a0) * r1, fy + 0.004f, std::sin(a0) * r1}, am, am, am, am);
  }
  // Vigas del techo y lampara colgante sobre el escritorio
  const C3 beam{0.20f, 0.12f, 0.07f};
  for (int s = -1; s <= 1; s += 2) OBox(o, c, {0, F + kRoomH - 0.11f, s * 1.3f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, K, 0.09f, 0.12f, beam);
  const float py = F + 3.4f, pz = -0.83f;
  OBox(o, c, {0, py, pz}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0.8f, 0.025f, 0.25f, {1.0f, 0.80f, 0.52f});
  for (int s = -1; s <= 1; s += 2) OBox(o, c, {s * 0.6f, (py + F + kRoomH) * 0.5f, pz}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0.006f, (F + kRoomH - py) * 0.5f, 0.006f, kGraphite);
}

}  // namespace lobby
