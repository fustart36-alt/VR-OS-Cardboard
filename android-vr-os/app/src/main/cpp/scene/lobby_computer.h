// Computadora principal del lobby: escritorio, pantalla tactil grande y teclado 3D con teclas individuales.
#pragma once
#include <cmath>
#include <vector>
#include "scene/lobby_model.h"

namespace lobby {

struct PV { float x, y, z, u, v; };  // vertice texturizado

constexpr float kPitch = 0.085f;    // paso entre teclas
constexpr float kKbUnits = 11.6f;   // ancho del teclado en pasos
constexpr float kKeyH = 0.022f;     // altura de las teclas
constexpr float kTilt = 0.384f;     // inclinacion del teclado (22 grados)
constexpr float kScrW = 1.80f, kScrH = 1.0125f;
constexpr float kPcDX = -3.25f, kPcDZ = 3.58f;  // computadora en el centro de la sala
constexpr float kScrTilt = 0.1745f;  // pantalla inclinada hacia atras (10 grados)

struct Frame { V3 o, ex, ey, en; };
inline Frame KbFrame() {
  return {{3.25f + kPcDX, F + 0.31f, -3.92f + kPcDZ}, {1, 0, 0}, {0, std::sin(kTilt), -std::cos(kTilt)}, {0, std::cos(kTilt), std::sin(kTilt)}};
}
struct ScrFrame { V3 c, r, u, n; };
inline ScrFrame Scr() {
  return {{3.25f + kPcDX, -0.62f, -4.60f + kPcDZ}, {1, 0, 0}, {0, std::cos(kScrTilt), -std::sin(kScrTilt)}, {0, std::sin(kScrTilt), std::cos(kScrTilt)}};
}

struct KeyDef { char ch; float cu, cv, w; };  // ch: '<' borrar, '>' enter, ' ' espacio
inline const std::vector<KeyDef>& Keys() {
  static const std::vector<KeyDef> k = [] {
    std::vector<KeyDef> v;
    const float p = kPitch;
    auto row = [&](const char* s, float off, int r) {
      float x = off;
      for (; *s; ++s) { v.push_back({*s, (x + 0.5f - kKbUnits * 0.5f) * p, 0.47f - 0.085f * r, 1.0f}); x += 1.0f; }
    };
    row("1234567890", 0.0f, 0);
    v.push_back({'<', (10.8f - kKbUnits * 0.5f) * p, 0.47f, 1.6f});
    row("QWERTYUIOP", 0.3f, 1);
    v.push_back({'>', (10.95f - kKbUnits * 0.5f) * p, 0.385f, 1.3f});
    row("ASDFGHJKL", 0.6f, 2);
    row("ZXCVBNM", 1.1f, 3);
    v.push_back({' ', 0.0f, 0.47f - 0.085f * 4, 6.0f});
    return v;
  }();
  return k;
}
inline int KeyCount() { return static_cast<int>(Keys().size()); }

inline V3 PlateP(const Frame& f, float u, float v, float h) {
  return {f.o.x + f.ex.x * u + f.ey.x * v + f.en.x * h, f.o.y + f.ex.y * u + f.ey.y * v + f.en.y * h,
          f.o.z + f.ex.z * u + f.ey.z * v + f.en.z * h};
}

// Rectangulo del atlas de leyendas (1024x256: celdas de 64 px; especiales en la fila de abajo)
inline void AtlasRect(char ch, float* u0, float* v0, float* u1, float* v1) {
  static const char* kAtlas = "1234567890QWERTYUIOPASDFGHJKLZXCVBNM";
  if (ch == '<') { *u0 = 0.0f; *v0 = 0.75f; *u1 = 0.25f; *v1 = 1.0f; return; }
  if (ch == '>') { *u0 = 0.25f; *v0 = 0.75f; *u1 = 0.5f; *v1 = 1.0f; return; }
  if (ch == ' ') { *u0 = 0.5f; *v0 = 0.75f; *u1 = 0.75f; *v1 = 1.0f; return; }
  int i = 0;
  while (kAtlas[i] && kAtlas[i] != ch) ++i;
  *u0 = (i % 16) / 16.0f; *u1 = *u0 + 1.0f / 16.0f;
  *v0 = (i / 16) / 4.0f; *v1 = *v0 + 0.25f;
}

// Caja orientada (ejes ortonormales ex, ey, ez; semilados h*) con iluminacion calculada de antemano
template <class CV>
void OBox(std::vector<CV>& o, const Ctx& c, V3 ctr, V3 ex, V3 ey, V3 ez, float hx, float hy, float hz, C3 col) {
  using namespace monomodel;
  const V3 ax[3] = {ex, ey, ez};
  const float hs[3] = {hx, hy, hz};
  for (int a = 0; a < 3; ++a)
    for (int sg = -1; sg <= 1; sg += 2) {
      const int b = (a + 1) % 3, d = (a + 2) % 3;
      const V3 n = Mul(ax[a], static_cast<float>(sg));
      const V3 base = Add(ctr, Mul(n, hs[a]));
      const V3 ub = Mul(ax[b], hs[b]), vb = Mul(ax[d], hs[d]);
      const V3 p0 = Sub(Sub(base, ub), vb), p1 = Sub(Add(base, ub), vb), p2 = Add(Add(base, ub), vb), p3 = Add(Sub(base, ub), vb);
      const C3 c0 = Lit(c, col, p0, n), c1 = Lit(c, col, p1, n), c2 = Lit(c, col, p2, n), c3 = Lit(c, col, p3, n);
      if (sg > 0) { Tri(o, p0, c0, p1, c1, p2, c2); Tri(o, p0, c0, p2, c2, p3, c3); }
      else { Tri(o, p0, c0, p2, c2, p1, c1); Tri(o, p0, c0, p3, c3, p2, c2); }
    }
}

// Escritorio, soporte, marco de la pantalla y carcasa del teclado (estatico). Agrega colision del escritorio.
template <class CV>
void BuildComputer(std::vector<CV>& o, Ctx& c) {
  const float top = F + 0.30f;
  Box desk{1.90f + kPcDX, F, -4.98f + kPcDZ, 4.60f + kPcDX, top, -3.85f + kPcDZ, {0.20f, 0.12f, 0.08f}};
  c.boxes.push_back(desk);
  SideFaces(o, c, desk, false);
  TopFace(o, c, desk, {0.10f, 0.10f, 0.11f});
  const ScrFrame s = Scr();
  const V3 ez = s.n;
  OBox(o, c, monomodel::Sub(s.c, monomodel::Mul(s.n, 0.03f)), s.r, s.u, ez, kScrW * 0.5f + 0.05f, kScrH * 0.5f + 0.05f, 0.03f, {0.06f, 0.065f, 0.075f});
  OBox(o, c, {3.25f + kPcDX, top + 0.07f, -4.72f + kPcDZ}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0.09f, 0.07f, 0.06f, {0.07f, 0.075f, 0.085f});
  OBox(o, c, {3.25f + kPcDX, top + 0.006f, -4.70f + kPcDZ}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 0.30f, 0.006f, 0.20f, {0.07f, 0.075f, 0.085f});
  const Frame f = KbFrame();
  OBox(o, c, PlateP(f, 0.0f, 0.285f, -0.02f), f.ex, f.ey, f.en, kPitch * kKbUnits * 0.5f + 0.045f, 0.285f, 0.02f, {0.06f, 0.065f, 0.075f});
}

template <class V>
inline void ScreenQuad(std::vector<V>& q) {
  const ScrFrame s = Scr();
  const float w = kScrW * 0.5f, h = kScrH * 0.5f;
  auto P = [&](float a, float b, float u, float v) {
    const V3 p = {s.c.x + s.r.x * a + s.u.x * b + s.n.x * 0.002f, s.c.y + s.r.y * a + s.u.y * b + s.n.y * 0.002f,
                  s.c.z + s.r.z * a + s.u.z * b + s.n.z * 0.002f};
    return PV{p.x, p.y, p.z, u, v};
  };
  const PV bl = P(-w, -h, 0, 1), br = P(w, -h, 1, 1), tr = P(w, h, 1, 0), tl = P(-w, h, 0, 0);
  q.push_back(bl); q.push_back(br); q.push_back(tr);
  q.push_back(bl); q.push_back(tr); q.push_back(tl);
}

// Teclas dinamicas: laterales de color + leyendas texturizadas. press[i] en 0..1; aimed = tecla apuntada (-1 ninguna)
template <class CV>
void BuildKeys(std::vector<CV>& side, std::vector<PV>& tex, std::vector<PV>& tex_aim, const float* press, int aimed) {
  const Frame f = KbFrame();
  const auto& keys = Keys();
  const C3 cs{0.07f, 0.075f, 0.085f}, cf{0.12f, 0.125f, 0.14f};
  for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
    const KeyDef& k = keys[i];
    const float hw = k.w * kPitch * 0.5f - 0.0045f, hh = kPitch * 0.5f - 0.0045f;
    const float h = kKeyH - 0.012f * press[i];
    const V3 b0 = PlateP(f, k.cu - hw, k.cv + hh, 0.0f), b1 = PlateP(f, k.cu + hw, k.cv + hh, 0.0f);
    const V3 b2 = PlateP(f, k.cu + hw, k.cv - hh, 0.0f), b3 = PlateP(f, k.cu - hw, k.cv - hh, 0.0f);
    const V3 t0 = PlateP(f, k.cu - hw, k.cv + hh, h), t1 = PlateP(f, k.cu + hw, k.cv + hh, h);
    const V3 t2 = PlateP(f, k.cu + hw, k.cv - hh, h), t3 = PlateP(f, k.cu - hw, k.cv - hh, h);
    auto quad = [&](V3 a, V3 b, V3 c2, V3 d, C3 col) { Tri(side, a, col, b, col, c2, col); Tri(side, a, col, c2, col, d, col); };
    quad(b3, b2, t2, t3, cf);  // frente (hacia el jugador)
    quad(b1, b0, t0, t1, cs);
    quad(b0, b3, t3, t0, cs);
    quad(b2, b1, t1, t2, cs);
    float u0, v0, u1, v1;
    AtlasRect(k.ch, &u0, &v0, &u1, &v1);
    const float e = 0.0015f;
    const V3 n = f.en;
    auto up = [&](V3 p) { return V3{p.x + n.x * e, p.y + n.y * e, p.z + n.z * e}; };
    std::vector<PV>& dst = (i == aimed) ? tex_aim : tex;
    const V3 a = up(t0), b = up(t1), c2 = up(t2), d = up(t3);
    dst.push_back({a.x, a.y, a.z, u0, v0}); dst.push_back({d.x, d.y, d.z, u0, v1}); dst.push_back({c2.x, c2.y, c2.z, u1, v1});
    dst.push_back({a.x, a.y, a.z, u0, v0}); dst.push_back({c2.x, c2.y, c2.z, u1, v1}); dst.push_back({b.x, b.y, b.z, u1, v0});
  }
}

inline int KeyAt(float u, float v) {
  const auto& keys = Keys();
  for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
    const KeyDef& k = keys[i];
    if (std::fabs(u - k.cu) <= k.w * kPitch * 0.5f && std::fabs(v - k.cv) <= kPitch * 0.5f) return i;
  }
  return -1;
}

// Rayo contra el plano del teclado
inline int HitKey(V3 o, V3 d, float maxT) {
  const Frame f = KbFrame();
  const float den = monomodel::Dot(d, f.en);
  if (std::fabs(den) < 1e-4f) return -1;
  const float t = monomodel::Dot(monomodel::Sub(PlateP(f, 0, 0, kKeyH), o), f.en) / den;
  if (t < 0.05f || t > maxT) return -1;
  const V3 p = monomodel::Add(o, monomodel::Mul(d, t));
  const V3 r = monomodel::Sub(p, f.o);
  return KeyAt(monomodel::Dot(r, f.ex), monomodel::Dot(r, f.ey));
}

// Rayo contra la pantalla: coordenadas de textura (0..1). Devuelve false si no la toca.
inline bool HitScreen(V3 o, V3 d, float maxT, float* tu, float* tv) {
  const ScrFrame s = Scr();
  const float den = monomodel::Dot(d, s.n);
  if (den > -1e-4f) return false;
  const float t = monomodel::Dot(monomodel::Sub(s.c, o), s.n) / den;
  if (t < 0.05f || t > maxT) return false;
  const V3 r = monomodel::Sub(monomodel::Add(o, monomodel::Mul(d, t)), s.c);
  const float a = monomodel::Dot(r, s.r) / (kScrW * 0.5f), b = monomodel::Dot(r, s.u) / (kScrH * 0.5f);
  if (std::fabs(a) > 1.0f || std::fabs(b) > 1.0f) return false;
  *tu = (a + 1.0f) * 0.5f;
  *tv = (1.0f - b) * 0.5f;
  return true;
}

// Elemento de la pantalla bajo (tu,tv): 0..3 tarjetas (pagina de inicio), 4 = Volver (subpaginas), -1 nada
inline int ScreenTarget(float tu, float tv, int page) {
  if (page == 0) {
    for (int k = 0; k < 4; ++k) {
      const float x0 = 0.04f + (k % 2) * 0.48f, y0 = 0.20f + (k / 2) * 0.38f;
      if (tu >= x0 && tu <= x0 + 0.44f && tv >= y0 && tv <= y0 + 0.34f) return k;
    }
    return -1;
  }
  return (tu >= 0.04f && tu <= 0.30f && tv >= 0.84f && tv <= 0.96f) ? 4 : -1;
}

// Dedo (punta) contra el teclado: altura sobre el plano y tecla debajo
inline int PokeKey(V3 p, float* height) {
  const Frame f = KbFrame();
  const V3 r = monomodel::Sub(p, f.o);
  *height = monomodel::Dot(r, f.en);
  return KeyAt(monomodel::Dot(r, f.ex), monomodel::Dot(r, f.ey));
}
inline bool PokeScreen(V3 p, float* dist, float* tu, float* tv) {
  const ScrFrame s = Scr();
  const V3 r = monomodel::Sub(p, s.c);
  *dist = monomodel::Dot(r, s.n);
  const float a = monomodel::Dot(r, s.r) / (kScrW * 0.5f), b = monomodel::Dot(r, s.u) / (kScrH * 0.5f);
  if (std::fabs(a) > 1.0f || std::fabs(b) > 1.0f) return false;
  *tu = (a + 1.0f) * 0.5f;
  *tv = (1.0f - b) * 0.5f;
  return true;
}

}  // namespace lobby
