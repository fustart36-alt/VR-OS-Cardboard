// Lobby 3D del juego: sala central, pasillos y cuatro habitaciones. Solo geometria y cajas de colision (sin GL).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "scene/mono_model.h"

namespace lobby {
using monomodel::Box;
using monomodel::C3;
using monomodel::V3;

constexpr float F = monomodel::kFloorY;  // altura del suelo
constexpr float kWall = 0.30f;           // grosor de paredes
constexpr float kDoorW = 3.0f, kDoorH = 2.9f, kRoomH = 4.2f, kHallH = 2.9f;
constexpr float kRoomN = 12.0f;          // sala de entrenamiento 12 x 12
constexpr float kCenter = 4.0f;          // semilado de la sala central
constexpr float kHallLen = 5.0f;
constexpr float kTrainZ = -15.6f;        // centro de la sala de entrenamiento
constexpr float kSideC = 14.6f;          // centro de las salas este, oeste y sur

struct Ctx {
  std::vector<V3> lamps;
  std::vector<Box> boxes;
};

inline float Hs(float a, float b) { return monomodel::Hash3(a, b, 1.7f); }

// Iluminacion calculada de antemano: ambiente frio tenue + lamparas calidas del techo
inline C3 Lit(const Ctx& c, C3 base, V3 p, V3 n) {
  float warm = 0.0f;
  for (const V3& l : c.lamps) {
    const V3 d = monomodel::Sub(l, p);
    const float dd = monomodel::Dot(d, d);
    const float dl = std::sqrt(dd) + 1e-4f;
    const float nd = std::max(0.0f, monomodel::Dot(n, monomodel::Mul(d, 1.0f / dl)));
    warm += (0.25f + 0.75f * nd) * 1.5f / (1.0f + 0.10f * dd);
  }
  warm = std::min(warm, 1.10f);
  const float amb = 0.30f;
  return {std::min(1.0f, base.r * (amb * 0.85f + warm)), std::min(1.0f, base.g * (amb * 0.90f + warm * 0.84f)),
          std::min(1.0f, base.b * (amb * 1.05f + warm * 0.62f))};
}

template <class CV>
inline void Tri(std::vector<CV>& o, V3 a, C3 ca, V3 b, C3 cb, V3 c, C3 cc) {
  o.push_back({a.x, a.y, a.z, ca.r, ca.g, ca.b, 1.0f});
  o.push_back({b.x, b.y, b.z, cb.r, cb.g, cb.b, 1.0f});
  o.push_back({c.x, c.y, c.z, cc.r, cc.g, cc.b, 1.0f});
}

// Rejilla de celdas sobre un rectangulo p0 + u*s + v*t; col(centro,i,j) da el material de cada celda
template <class CV, class FC>
void Grid(std::vector<CV>& o, const Ctx& c, V3 p0, V3 u, V3 v, int nu, int nv, V3 n, FC col) {
  using namespace monomodel;
  auto at = [&](float s, float t) { return Add(p0, Add(Mul(u, s), Mul(v, t))); };
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) {
      const float s0 = static_cast<float>(i) / nu, s1 = static_cast<float>(i + 1) / nu;
      const float t0 = static_cast<float>(j) / nv, t1 = static_cast<float>(j + 1) / nv;
      const V3 a = at(s0, t0), b = at(s1, t0), cc = at(s1, t1), d = at(s0, t1);
      const C3 base = col(at((s0 + s1) * 0.5f, (t0 + t1) * 0.5f), i, j);
      const C3 la = Lit(c, base, a, n), lb = Lit(c, base, b, n), lc = Lit(c, base, cc, n), ld = Lit(c, base, d, n);
      Tri(o, a, la, b, lb, cc, lc);
      Tri(o, a, la, cc, lc, d, ld);
    }
}

inline C3 Wood(float i, float j, float k, float lo, float hi) {
  const float t = lo + (hi - lo) * Hs(i * 3.1f + k, j * 1.7f);
  return {0.17f * t, 0.105f * t, 0.065f * t};
}
inline const C3 kGraphite{0.07f, 0.075f, 0.085f};

// Suelo de tablas de madera oscura
template <class CV>
void Floor(std::vector<CV>& o, const Ctx& c, float x0, float z0, float x1, float z1) {
  const int nu = std::max(1, static_cast<int>(std::ceil((x1 - x0) / 0.5f)));
  const int nv = std::max(1, static_cast<int>(std::ceil((z1 - z0) / 3.0f)));
  Grid(o, c, {x0, F, z0}, {x1 - x0, 0, 0}, {0, 0, z1 - z0}, nu, nv, {0, 1, 0},
       [&](V3, int i, int j) { return Wood(static_cast<float>(i), static_cast<float>(j), 0.0f, 0.55f, 1.15f); });
}

// Techo con vigas de madera oscura
template <class CV>
void Ceil(std::vector<CV>& o, const Ctx& c, float x0, float z0, float x1, float z1, float y) {
  const int nu = std::max(1, static_cast<int>(std::ceil((x1 - x0) / 1.0f)));
  const int nv = std::max(1, static_cast<int>(std::ceil((z1 - z0) / 4.0f)));
  Grid(o, c, {x0, y, z0}, {x1 - x0, 0, 0}, {0, 0, z1 - z0}, nu, nv, {0, -1, 0}, [&](V3, int i, int j) {
    return (i % 3 == 0) ? C3{0.065f, 0.045f, 0.03f} : Wood(static_cast<float>(i), static_cast<float>(j), 5.0f, 0.4f, 0.8f);
  });
}

// Caras laterales de una caja: zocalo grafito, cuerpo de listones de madera, cornisa grafito
template <class CV>
void SideFaces(std::vector<CV>& o, const Ctx& c, const Box& b, bool trim, const C3* tint = nullptr) {
  struct S { V3 p; V3 u; V3 n; float len; };
  const float dx = b.x1 - b.x0, dz = b.z1 - b.z0;
  const S sides[4] = {{{b.x0, 0, b.z0}, {dx, 0, 0}, {0, 0, -1}, dx},  {{b.x0, 0, b.z1}, {dx, 0, 0}, {0, 0, 1}, dx},
                      {{b.x0, 0, b.z0}, {0, 0, dz}, {-1, 0, 0}, dz},  {{b.x1, 0, b.z0}, {0, 0, dz}, {1, 0, 0}, dz}};
  for (const S& s : sides) {
    if (s.len < 0.02f) continue;
    const int nu = std::max(1, static_cast<int>(std::ceil(s.len / 0.8f)));
    float y = b.y0;
    auto band = [&](float h, bool grit, int rows) {
      if (h < 0.01f) return;
      Grid(o, c, {s.p.x, y, s.p.z}, s.u, {0, h, 0}, nu, rows, s.n, [&](V3, int i, int j) {
        if (grit) return kGraphite;
        if (!tint && i % 3 == 2) return C3{0.10f, 0.105f, 0.115f};  // panel tecnico de metal grafito
        if (tint) return monomodel::Scale(*tint, 0.8f + 0.3f * Hs(static_cast<float>(i), static_cast<float>(j)));
        return Wood(static_cast<float>(i), static_cast<float>(j), 9.0f, 0.65f, 1.10f);
      });
      y += h;
    };
    const bool skirt = b.y0 <= F + 0.01f;
    if (skirt) band(0.18f, true, 1);
    const float top = b.y1 - ((trim && b.y1 - b.y0 > 1.0f) ? 0.16f : 0.0f);
    const float body = top - y;
    band(body, false, std::max(1, static_cast<int>(std::ceil(body / 1.4f))));
    if (trim && b.y1 - b.y0 > 1.0f) band(0.16f, true, 1);
  }
}

template <class CV>
void TopFace(std::vector<CV>& o, const Ctx& c, const Box& b, C3 col) {
  const int nu = std::max(1, static_cast<int>(std::ceil((b.x1 - b.x0) / 0.5f)));
  const int nv = std::max(1, static_cast<int>(std::ceil((b.z1 - b.z0) / 0.5f)));
  Grid(o, c, {b.x0, b.y1, b.z0}, {b.x1 - b.x0, 0, 0}, {0, 0, b.z1 - b.z0}, nu, nv, {0, 1, 0},
       [&](V3, int i, int j) { const float t = 0.9f + 0.2f * Hs(static_cast<float>(i), static_cast<float>(j)); return monomodel::Scale(col, t); });
}

template <class CV>
void AddWall(std::vector<CV>& o, Ctx& c, float x0, float y0, float z0, float x1, float y1, float z1) {
  if (x1 - x0 < 0.02f || z1 - z0 < 0.02f || y1 - y0 < 0.02f) return;
  Box b{x0, y0, z0, x1, y1, z1, {0.2f, 0.12f, 0.08f}};
  c.boxes.push_back(b);
  SideFaces(o, c, b, true);
}

// Luminaria: marco grafito y panel calido
template <class CV>
void Lamp(std::vector<CV>& o, V3 p) {
  using namespace monomodel;
  const float h = 0.55f, h2 = 0.42f;
  Tri(o, {p.x - h, p.y - 0.01f, p.z - h}, kGraphite, {p.x + h, p.y - 0.01f, p.z - h}, kGraphite, {p.x + h, p.y - 0.01f, p.z + h}, kGraphite);
  Tri(o, {p.x - h, p.y - 0.01f, p.z - h}, kGraphite, {p.x + h, p.y - 0.01f, p.z + h}, kGraphite, {p.x - h, p.y - 0.01f, p.z + h}, kGraphite);
  const C3 w{1.0f, 0.80f, 0.52f};
  Tri(o, {p.x - h2, p.y - 0.025f, p.z - h2}, w, {p.x + h2, p.y - 0.025f, p.z - h2}, w, {p.x + h2, p.y - 0.025f, p.z + h2}, w);
  Tri(o, {p.x - h2, p.y - 0.025f, p.z - h2}, w, {p.x + h2, p.y - 0.025f, p.z + h2}, w, {p.x - h2, p.y - 0.025f, p.z + h2}, w);
}

// Habitacion rectangular: suelo, techo, cuatro paredes (con hueco de puerta en los lados indicados)
template <class CV>
void Shell(std::vector<CV>& o, Ctx& c, float x0, float z0, float x1, float z1, float H, bool dN, bool dE, bool dS, bool dW,
           bool corners) {
  const float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, hd = kDoorW * 0.5f;
  const float top = F + H, e = corners ? kWall : 0.0f;
  Floor(o, c, x0, z0, x1, z1);
  Ceil(o, c, x0, z0, x1, z1, top);
  c.boxes.push_back({x0 - e, top, z0 - e, x1 + e, top + 0.3f, z1 + e, {0.1f, 0.07f, 0.05f}});
  auto lint = [&](float ax0, float az0, float ax1, float az1) {
    if (H > kDoorH + 0.05f) AddWall(o, c, ax0, F + kDoorH, az0, ax1, top, az1);
  };
  // Norte (-z) y Sur (+z)
  for (int side = 0; side < 2; ++side) {
    const bool door = side == 0 ? dN : dS;
    const float za = side == 0 ? z0 - kWall : z1, zb = side == 0 ? z0 : z1 + kWall;
    if (!corners && door) continue;
    if (door) {
      AddWall(o, c, x0 - e, F, za, cx - hd, top, zb);
      AddWall(o, c, cx + hd, F, za, x1 + e, top, zb);
      lint(cx - hd, za, cx + hd, zb);
    } else {
      AddWall(o, c, x0 - e, F, za, x1 + e, top, zb);
    }
  }
  // Este (+x) y Oeste (-x)
  for (int side = 0; side < 2; ++side) {
    const bool door = side == 0 ? dE : dW;
    const float xa = side == 0 ? x1 : x0 - kWall, xb = side == 0 ? x1 + kWall : x0;
    if (door) {
      AddWall(o, c, xa, F, z0, xb, top, cz - hd);
      AddWall(o, c, xa, F, cz + hd, xb, top, z1);
      lint(xa, cz - hd, xb, cz + hd);
    } else {
      AddWall(o, c, xa, F, z0, xb, top, z1);
    }
  }
}

// Franja de luz sobre una puerta (sala hacia dentro)
template <class CV>
void DoorStrip(std::vector<CV>& o, V3 center, bool alongX, float inward) {
  const C3 w{1.0f, 0.74f, 0.42f};
  const float hw = 1.45f, hh = 0.035f;
  if (alongX) {
    Tri(o, {center.x - hw, center.y - hh, center.z + inward}, w, {center.x + hw, center.y - hh, center.z + inward}, w,
        {center.x + hw, center.y + hh, center.z + inward}, w);
    Tri(o, {center.x - hw, center.y - hh, center.z + inward}, w, {center.x + hw, center.y + hh, center.z + inward}, w,
        {center.x - hw, center.y + hh, center.z + inward}, w);
  } else {
    Tri(o, {center.x + inward, center.y - hh, center.z - hw}, w, {center.x + inward, center.y - hh, center.z + hw}, w,
        {center.x + inward, center.y + hh, center.z + hw}, w);
    Tri(o, {center.x + inward, center.y - hh, center.z - hw}, w, {center.x + inward, center.y + hh, center.z + hw}, w,
        {center.x + inward, center.y + hh, center.z - hw}, w);
  }
}

// Todo el lobby. Devuelve la geometria visual en `o` y las cajas de colision en `boxes`.
template <class CV>
void BuildLobby(std::vector<CV>& o, std::vector<Box>& boxes, void (*extra)(std::vector<CV>&, Ctx&) = nullptr) {
  Ctx c;
  const float cl = F + kRoomH - 0.02f;  // altura de lamparas en salas
  const float hl = F + kHallH - 0.02f;
  const float rw = kCenter + kWall + kHallLen;  // 9.3: inicio de la pared de una sala lateral
  const float tn = kTrainZ;                     // centro de entrenamiento
  // Lamparas
  for (int sx = -1; sx <= 1; sx += 2)
    for (int sz = -1; sz <= 1; sz += 2) c.lamps.push_back({sx * 2.6f, cl, sz * 2.6f});
  for (int sx = -1; sx <= 1; sx += 2)
    for (int sz = -1; sz <= 1; sz += 2) c.lamps.push_back({sx * 3.0f, F + 5.0f - 0.02f, tn + sz * 3.5f});
  const V3 sideC[3] = {{kSideC, 0, 0}, {-kSideC, 0, 0}, {0, 0, kSideC}};
  for (const V3& s : sideC) {
    c.lamps.push_back({s.x - 2.0f, cl, s.z - 2.0f});
    c.lamps.push_back({s.x + 2.0f, cl, s.z + 2.0f});
    c.lamps.push_back({s.x, cl, s.z});
  }
  c.lamps.push_back({0, hl, -(kCenter + kWall + kHallLen * 0.5f)});
  c.lamps.push_back({0, hl, kCenter + kWall + kHallLen * 0.5f});
  c.lamps.push_back({kCenter + kWall + kHallLen * 0.5f, hl, 0});
  c.lamps.push_back({-(kCenter + kWall + kHallLen * 0.5f), hl, 0});
  // Sala central
  Shell(o, c, -kCenter, -kCenter, kCenter, kCenter, kRoomH, true, true, true, true, true);
  // Pasillos (sin esquinas propias)
  Shell(o, c, -1.5f, -rw + kWall * 0 - 0.0f, 1.5f, -(kCenter + kWall), kHallH, true, false, true, false, false);
  Shell(o, c, -1.5f, kCenter + kWall, 1.5f, rw, kHallH, true, false, true, false, false);
  Shell(o, c, kCenter + kWall, -1.5f, rw, 1.5f, kHallH, false, true, false, true, false);
  Shell(o, c, -rw, -1.5f, -(kCenter + kWall), 1.5f, kHallH, false, true, false, true, false);
  // Habitaciones
  const float tz0 = tn - kRoomN * 0.5f, tz1 = tn + kRoomN * 0.5f, tx = kRoomN * 0.5f;
  Shell(o, c, -tx, tz0, tx, tz1, 5.0f, false, false, true, false, true);   // entrenamiento (puerta al sur)
  Shell(o, c, rw + kWall, -5.0f, rw + kWall + 10.0f, 5.0f, kRoomH, false, false, false, true, true);  // personalizacion (puerta al oeste)
  Shell(o, c, -5.0f, rw + kWall, 5.0f, rw + kWall + 10.0f, kRoomH, true, false, false, false, true);  // segundo tubo (puerta al norte)
  Shell(o, c, -(rw + kWall + 10.0f), -5.0f, -(rw + kWall), 5.0f, kRoomH, false, true, false, false, true);  // reservada (puerta al este)
  // Luminarias y franjas sobre las puertas
  for (const V3& l : c.lamps) Lamp(o, {l.x, l.y + 0.02f, l.z});
  const float sy = F + kDoorH + 0.12f, in = 0.02f;
  DoorStrip(o, {0, sy, -kCenter}, true, in);
  DoorStrip(o, {0, sy, kCenter}, true, -in);
  DoorStrip(o, {kCenter, sy, 0}, false, -in);
  DoorStrip(o, {-kCenter, sy, 0}, false, in);
  // Obstaculos de la sala de entrenamiento: las estructuras de prueba, trasladadas
  for (int i = 0; i < monomodel::kBoxCount; ++i) {
    Box b = monomodel::kBoxes[i];
    b.z0 += tn; b.z1 += tn;
    c.boxes.push_back(b);
    SideFaces(o, c, b, false, &b.col);
    TopFace(o, c, b, b.col);
  }
  if (extra) extra(o, c);
  boxes = c.boxes;
}

}  // namespace lobby
