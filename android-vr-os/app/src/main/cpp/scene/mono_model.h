// Mono capuchino y sala de pruebas. Solo geometria (sin GL), plantillas para cualquier tipo de vertice.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace monomodel {

constexpr float kHalf = 6.0f;  // la sala mide 12 x 12 m
constexpr float kFloorY = -1.6f;
constexpr float kCeilY = 3.4f;

struct V3 { float x, y, z; };
struct C3 { float r, g, b; };

inline V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 Mul(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Len(V3 a) { return std::sqrt(Dot(a, a)); }
inline V3 Norm(V3 a) { const float l = Len(a) + 1e-9f; return {a.x / l, a.y / l, a.z / l}; }
inline V3 Lerp(V3 a, V3 b, float t) { return Add(a, Mul(Sub(b, a), t)); }

inline float Hash3(float a, float b, float c) {
  const float s = std::sin(a * 12.9898f + b * 78.233f + c * 37.719f) * 43758.5453f;
  return s - std::floor(s);
}
inline float Smooth(float e0, float e1, float x) {
  const float t = std::min(1.0f, std::max(0.0f, (x - e0) / (e1 - e0)));
  return t * t * (3.0f - 2.0f * t);
}
inline C3 Mix(C3 a, C3 b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
inline C3 Scale(C3 a, float s) { return {a.r * s, a.g * s, a.b * s}; }

// Transformacion local->mundo (ejes ortonormales; puede ser un reflejo para la mano izquierda)
struct Xf { V3 o{0, 0, 0}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}; };
inline Xf g_xf;
inline float g_jit = 1.0f;
struct XfScope {
  Xf prev;
  explicit XfScope(const Xf& x) : prev(g_xf) { g_xf = x; }
  ~XfScope() { g_xf = prev; }
};

template <class CV>
inline void Put(std::vector<CV>& o, V3 p, V3 n, C3 c) {
  const Xf& t = g_xf;
  const V3 pw = Add(t.o, Add(Mul(t.x, p.x), Add(Mul(t.y, p.y), Mul(t.z, p.z))));
  const V3 nw = Norm(Add(Mul(t.x, n.x), Add(Mul(t.y, n.y), Mul(t.z, n.z))));
  const float d = nw.x * 0.35f + nw.y * 0.75f + nw.z * 0.55f;
  const float shade = 0.55f + 0.50f * std::max(0.0f, d);
  const float j = 1.0f + (Hash3(p.x * 91.0f, p.y * 77.0f, p.z * 63.0f) - 0.5f) * 0.10f * g_jit;  // pelaje suave
  const float k = shade * j;
  o.push_back({pw.x, pw.y, pw.z, std::min(1.0f, c.r * k), std::min(1.0f, c.g * k), std::min(1.0f, c.b * k), 1.0f});
}

// Elipsoide; f(nx,ny,nz) devuelve el color segun la normal
template <class CV, class F>
void Ellipsoid(std::vector<CV>& o, V3 c, V3 r, F f, int lon = 12, int lat = 8) {
  auto emit = [&](int i, int j) {
    const float th = 3.14159265f * static_cast<float>(j) / lat;
    const float ph = 6.2831853f * static_cast<float>(i) / lon;
    const float ux = std::sin(th) * std::sin(ph), uy = std::cos(th), uz = std::sin(th) * std::cos(ph);
    const V3 n = Norm({ux / r.x, uy / r.y, uz / r.z});
    Put(o, {c.x + r.x * ux, c.y + r.y * uy, c.z + r.z * uz}, n, f(n.x, n.y, n.z));
  };
  for (int j = 0; j < lat; ++j)
    for (int i = 0; i < lon; ++i) {
      emit(i, j); emit(i + 1, j); emit(i + 1, j + 1);
      emit(i, j); emit(i + 1, j + 1); emit(i, j + 1);
    }
}

template <class CV>
void Ball(std::vector<CV>& o, V3 c, float rad, C3 col, int lon = 8, int lat = 6) {
  Ellipsoid(o, c, {rad, rad, rad}, [&](float, float, float) { return col; }, lon, lat);
}

// Cilindro conico a->b; f(nx,ny,nz) = color segun la normal
template <class CV, class F>
void LimbF(std::vector<CV>& o, V3 a, V3 b, float ra, float rb, F f, int seg = 8, bool caps = false) {
  const V3 d = Norm(Sub(b, a));
  const V3 t = std::fabs(d.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
  const V3 u = Norm(Cross(d, t));
  const V3 w = Cross(d, u);
  auto ring = [&](int i, bool top) {
    const float ph = 6.2831853f * static_cast<float>(i) / seg;
    const V3 nr = Add(Mul(u, std::cos(ph)), Mul(w, std::sin(ph)));
    const V3 base = top ? b : a;
    const float rr = top ? rb : ra;
    Put(o, Add(base, Mul(nr, rr)), nr, f(nr.x, nr.y, nr.z));
  };
  for (int i = 0; i < seg; ++i) {
    ring(i, false); ring(i + 1, false); ring(i + 1, true);
    ring(i, false); ring(i + 1, true); ring(i, true);
  }
  if (caps) {
    Ellipsoid(o, a, {ra, ra, ra}, f, seg, 4);
    Ellipsoid(o, b, {rb, rb, rb}, f, seg, 4);
  }
}
template <class CV>
void Limb(std::vector<CV>& o, V3 a, V3 b, float ra, float rb, C3 col, int seg = 8, bool caps = true) {
  LimbF(o, a, b, ra, rb, [&](float, float, float) { return col; }, seg, caps);
}

// Mechones de pelo: puntas finas sobre una superficie
template <class CV>
void Tuft(std::vector<CV>& o, V3 base, V3 dir, float len, float w, C3 col) {
  (void)o; (void)base; (void)dir; (void)len; (void)w; (void)col;  // sin mechones: pelaje suave
}
template <class CV, class F>
void FurEllipsoid(std::vector<CV>& o, V3 c, V3 r, int count, float len, float w, F f) {
  for (int i = 0; i < count; ++i) {
    const float y = 1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / count;
    const float rad = std::sqrt(std::max(0.0f, 1.0f - y * y));
    const float th = 2.39996323f * static_cast<float>(i);
    const V3 n{std::cos(th) * rad, y, std::sin(th) * rad};
    C3 col{0, 0, 0};
    if (!f(n.x, n.y, n.z, &col)) continue;
    const V3 p{c.x + n.x * r.x, c.y + n.y * r.y, c.z + n.z * r.z};
    const V3 dir = Norm(Add(Mul(n, 0.55f), V3{0.0f, -0.45f, 0.0f}));
    Tuft(o, p, dir, len, w, Scale(col, 1.10f));
  }
}
template <class CV>
void FurLimb(std::vector<CV>& o, V3 a, V3 b, float ra, float rb, int count, float len, C3 col) {
  const V3 d = Norm(Sub(b, a));
  const V3 t = std::fabs(d.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
  const V3 u = Norm(Cross(d, t));
  const V3 w = Cross(d, u);
  for (int k = 0; k < count; ++k) {
    const float s = (static_cast<float>(k) + 0.5f) / count;
    const float ph = 2.39996323f * static_cast<float>(k);
    const V3 nr = Add(Mul(u, std::cos(ph)), Mul(w, std::sin(ph)));
    const float rr = ra + (rb - ra) * s;
    const V3 p = Add(Lerp(a, b, s), Mul(nr, rr));
    Tuft(o, p, Norm(Add(Mul(d, 0.8f), Mul(nr, 0.35f))), len, 0.011f, Scale(col, 1.12f));
  }
}

// ---- Paleta ----
struct Pal {
  C3 dark{0.20f, 0.13f, 0.11f}, rust{0.30f, 0.20f, 0.18f}, tan{0.80f, 0.62f, 0.42f}, cream{0.90f, 0.76f, 0.54f};
  C3 skin{0.82f, 0.58f, 0.50f}, skinD{0.58f, 0.38f, 0.33f}, hand{0.40f, 0.29f, 0.27f}, palm{0.55f, 0.42f, 0.40f};
  C3 nail{0.55f, 0.45f, 0.38f};
};
inline Pal& PM() { static Pal p; return p; }
inline const Pal& P() { return PM(); }

// ---- Torso (mitad superior, sin piernas) ----
template <class CV>
void BuildTorso(std::vector<CV>& o) {
  const Pal& k = P();
  auto bodyCol = [&](float nx, float ny, float nz) {
    const float width = 0.45f + 0.70f * Smooth(-0.9f, 0.5f, ny);  // babero crema en V: ancho arriba, punta abajo
    const float bib = Smooth(0.10f, 0.50f, nz) * (1.0f - Smooth(width * 0.6f, width, std::fabs(nx)));
    return Mix(Mix(k.dark, k.rust, Smooth(0.2f, 0.9f, ny) * 0.5f), k.tan, bib);
  };
  Ellipsoid(o, {0.0f, -0.12f, 0.0f}, {0.17f, 0.24f, 0.14f}, bodyCol, 18, 12);
  Ellipsoid(o, {0.0f, 0.15f, 0.0f}, {0.095f, 0.085f, 0.075f}, [&](float, float, float) { return k.dark; }, 10, 6);
  FurEllipsoid(o, {0.0f, -0.12f, 0.0f}, {0.19f, 0.27f, 0.135f}, 90, 0.022f, 0.008f,
               [&](float nx, float ny, float nz, C3* c) {
                 if (ny < -0.75f) return false;
                 *c = bodyCol(nx, ny, nz);
                 return true;
               });
}

// ---- Cabeza ----
template <class CV>
void BuildHead(std::vector<CV>& o) {
  const Pal& k = P();
  const V3 hc{0.0f, 0.30f, 0.02f};
  const size_t start = o.size();
  auto headCol = [&](float nx, float ny, float nz) {
    // Gorro oscuro con pico crema en la frente; sienes oscuras hacia los lados
    const float cap = Smooth(0.42f, 0.62f, ny - 0.22f * nz + 0.40f * std::fabs(nx));
    const float face = Smooth(0.0f, 0.30f, nz) * (1.0f - cap);
    return Mix(Mix(k.dark, k.cream, face), Mix(k.dark, k.rust, 0.35f), cap);
  };
  Ellipsoid(o, hc, {0.127f, 0.117f, 0.117f}, headCol, 22, 16);
  FurEllipsoid(o, hc, {0.127f, 0.117f, 0.117f}, 150, 0.030f, 0.010f, [&](float nx, float ny, float nz, C3* c) {
    if (nz > 0.80f && ny < 0.5f) return false;  // sin pelos sobre la cara
    *c = headCol(nx, ny, nz);
    return true;
  });
  for (int s = -1; s <= 1; s += 2) {
    const float sd = static_cast<float>(s);
    // Mejillas esponjosas (golilla crema)
    Ellipsoid(o, {sd * 0.098f, 0.252f, 0.055f}, {0.044f, 0.050f, 0.044f}, [&](float, float, float) { return k.cream; }, 10, 7);
    FurEllipsoid(o, {sd * 0.098f, 0.252f, 0.055f}, {0.044f, 0.050f, 0.044f}, 26, 0.030f, 0.010f,
                 [&](float nx, float ny, float nz, C3* c) { *c = k.cream; return nx * sd > -0.2f && nz < 0.7f; });
    // Orejas
    Ellipsoid(o, {sd * 0.130f, 0.30f, 0.005f}, {0.022f, 0.038f, 0.032f}, [&](float, float, float) { return k.skin; }, 10, 7);
    Ellipsoid(o, {sd * 0.135f, 0.30f, 0.012f}, {0.014f, 0.026f, 0.021f}, [&](float, float, float) { return k.skinD; }, 8, 5);
    // Ojos grandes y brillantes
    const float ex = sd * 0.048f, ey = 0.322f;
    Ellipsoid(o, {ex, ey, 0.104f}, {0.044f, 0.042f, 0.030f}, [&](float, float, float) { return k.skinD; }, 10, 7);
    Ball(o, {ex, ey, 0.114f}, 0.031f, {0.16f, 0.06f, 0.04f}, 12, 8);
    Ball(o, {ex, ey, 0.122f}, 0.025f, {0.34f, 0.17f, 0.09f}, 10, 7);
    Ball(o, {ex, ey, 0.133f}, 0.014f, {0.02f, 0.01f, 0.01f}, 8, 5);
    Ball(o, {ex + 0.010f, ey + 0.011f, 0.142f}, 0.009f, {1.0f, 1.0f, 1.0f}, 6, 4);
    Ball(o, {ex - 0.007f, ey - 0.008f, 0.140f}, 0.0045f, {0.9f, 0.9f, 1.0f}, 5, 3);
    // Parpado superior
    Ellipsoid(o, {ex, ey + 0.016f, 0.116f}, {0.031f, 0.014f, 0.022f}, [&](float, float, float) { return k.skinD; }, 8, 5);
    // Cejas curiosas
    Limb(o, {sd * 0.082f, ey + 0.036f, 0.099f}, {sd * 0.022f, ey + 0.049f, 0.117f}, 0.0085f, 0.0065f, k.dark, 5, false);
    // Narinas
    Ball(o, {sd * 0.013f, 0.262f, 0.158f}, 0.0065f, {0.20f, 0.08f, 0.06f}, 5, 4);
  }
  // Hocico rosado y puente de la nariz
  Ellipsoid(o, {0.0f, 0.262f, 0.122f}, {0.050f, 0.040f, 0.036f}, [&](float, float ny, float) {
    return Mix(k.skin, C3{0.92f, 0.74f, 0.64f}, Smooth(-0.3f, 0.8f, ny));
  }, 14, 10);
  Ellipsoid(o, {0.0f, 0.292f, 0.112f}, {0.020f, 0.030f, 0.020f}, [&](float, float, float) { return Mix(k.skin, k.cream, 0.4f); }, 8, 5);
  // Sonrisa suave
  for (int i = 0; i < 7; ++i) {
    const float x0 = -0.038f + 0.0108f * static_cast<float>(i), x1 = x0 + 0.0108f;
    auto yy = [](float x) { return 0.229f + 0.55f * x * x; };
    auto zz = [](float x) { return 0.147f - 1.2f * x * x; };
    Limb(o, {x0, yy(x0), zz(x0)}, {x1, yy(x1), zz(x1)}, 0.0042f, 0.0042f, {0.30f, 0.12f, 0.10f}, 4, false);
  }
  Ellipsoid(o, {0.0f, 0.205f, 0.075f}, {0.045f, 0.030f, 0.040f}, [&](float, float, float) { return k.cream; }, 10, 6);
  for (size_t i = start; i < o.size(); ++i) {  // cabeza mas grande y expresiva
    o[i].x = hc.x + (o[i].x - hc.x) * 1.6f;
    o[i].y = hc.y + (o[i].y - hc.y) * 1.6f + 0.07f;
    o[i].z = hc.z + (o[i].z - hc.z) * 1.6f;
  }
}

// ---- Cabeza v2: mas parecida al capuchino de la foto ----
template <class CV>
void BuildHead2(std::vector<CV>& o) {
  const Pal& k = P();
  const V3 hc{0.0f, 0.37f, 0.02f};
  auto skull = [&](float nx, float ny, float nz) {
    const float peak = 0.20f * std::max(0.0f, 1.0f - std::fabs(nx) / 0.30f);  // pico de viuda
    const float t = ny - 0.25f * nz + 0.10f * std::fabs(nx);
    const float cap = Smooth(0.38f - peak - 0.05f, 0.38f - peak + 0.05f, t);
    const float back = Smooth(0.10f, -0.30f, nz);
    const C3 dk = Mix(k.dark, k.rust, 0.25f);
    return Mix(Mix(k.cream, dk, cap), dk, back);
  };
  Ellipsoid(o, {hc.x, hc.y - 0.17f, hc.z - 0.02f}, {0.10f, 0.07f, 0.09f}, [&](float, float, float) { return k.dark; }, 12, 8);
  Ellipsoid(o, hc, {0.19f, 0.175f, 0.18f}, skull, 28, 20);
  g_jit = 0.03f;
  for (int s = -1; s <= 1; s += 2) {
    const float sd = static_cast<float>(s);
    const float ex = sd * 0.062f, ey = hc.y + 0.018f;
    Ellipsoid(o, {sd * 0.145f, hc.y - 0.045f, hc.z + 0.045f}, {0.052f, 0.072f, 0.062f}, [&](float, float, float) { return k.cream; }, 14, 10);
    Ellipsoid(o, {sd * 0.170f, hc.y + 0.020f, hc.z + 0.000f}, {0.030f, 0.050f, 0.050f}, [&](float, float, float) { return Mix(k.cream, k.tan, 0.4f); }, 10, 8);
    Ellipsoid(o, {sd * 0.192f, hc.y, hc.z - 0.005f}, {0.026f, 0.048f, 0.040f}, [&](float, float, float) { return k.skin; }, 12, 8);
    Ellipsoid(o, {sd * 0.198f, hc.y, hc.z + 0.001f}, {0.017f, 0.032f, 0.026f}, [&](float, float, float) { return k.skinD; }, 10, 6);
    Ellipsoid(o, {ex, ey, hc.z + 0.150f}, {0.037f, 0.035f, 0.020f}, [&](float, float, float) { return Mix(k.skinD, k.skin, 0.4f); }, 12, 8);
    Ball(o, {ex, ey, hc.z + 0.158f}, 0.026f, {0.09f, 0.045f, 0.035f}, 14, 10);
    Ball(o, {ex, ey, hc.z + 0.167f}, 0.0165f, {0.30f, 0.15f, 0.08f}, 12, 8);
    Ball(o, {ex, ey, hc.z + 0.176f}, 0.0090f, {0.02f, 0.01f, 0.01f}, 8, 6);
    Ball(o, {ex + sd * 0.004f, ey + 0.009f, hc.z + 0.182f}, 0.0060f, {1.0f, 1.0f, 1.0f}, 6, 4);
    Ellipsoid(o, {ex, ey + 0.030f, hc.z + 0.158f}, {0.030f, 0.011f, 0.016f}, [&](float, float, float) { return k.skin; }, 10, 6);
    Limb(o, {sd * 0.095f, ey + 0.048f, hc.z + 0.146f}, {sd * 0.030f, ey + 0.052f, hc.z + 0.168f}, 0.007f, 0.006f, Mix(k.skinD, k.dark, 0.3f), 5, false);
    Ball(o, {sd * 0.013f, hc.y - 0.050f, hc.z + 0.182f}, 0.0065f, {0.22f, 0.10f, 0.08f}, 6, 4);
  }
  Ellipsoid(o, {0.0f, hc.y - 0.062f, hc.z + 0.140f}, {0.062f, 0.046f, 0.045f}, [&](float, float ny, float) {
    return Mix(C3{0.84f, 0.62f, 0.55f}, C3{0.93f, 0.76f, 0.68f}, Smooth(-0.4f, 0.8f, ny));
  }, 16, 12);
  Ellipsoid(o, {0.0f, hc.y - 0.008f, hc.z + 0.166f}, {0.022f, 0.040f, 0.016f}, [&](float, float, float) { return Mix(k.cream, k.skin, 0.35f); }, 8, 6);
  Ellipsoid(o, {0.0f, hc.y - 0.118f, hc.z + 0.118f}, {0.050f, 0.030f, 0.040f}, [&](float, float, float) { return Mix(k.cream, k.skin, 0.45f); }, 10, 8);
  for (int i = 0; i < 12; ++i) {  // sonrisa suave, esquinas hacia arriba, pegada al hocico
    auto pt = [&](float x) {
      const float y = hc.y - 0.094f + 3.6f * x * x;
      const float dy = (y - (hc.y - 0.062f)) / 0.046f;
      const float r = std::max(0.0f, 1.0f - (x / 0.062f) * (x / 0.062f) - dy * dy);
      return V3{x, y, hc.z + 0.140f + 0.045f * std::sqrt(r) + 0.001f};
    };
    const float x0 = -0.048f + 0.008f * i;
    Limb(o, pt(x0), pt(x0 + 0.008f), 0.0030f, 0.0030f, {0.48f, 0.26f, 0.22f}, 4, false);
  }
  g_jit = 1.0f;
}

// ---- Brazo largo y musculoso (S hombro, E codo, W muneca) ----
template <class CV>
void BuildArm(std::vector<CV>& o, V3 S, V3 E, V3 W, bool fur = true) {
  const Pal& k = P();
  auto armCol = [&](float nx, float ny, float nz) {
    return Mix(k.dark, k.rust, Smooth(0.0f, 0.9f, ny) * 0.6f + Smooth(0.3f, 0.9f, nz) * 0.15f);
  };
  Ellipsoid(o, S, {0.125f, 0.125f, 0.125f}, armCol, 12, 8);
  LimbF(o, S, E, 0.116f, 0.090f, armCol, 12, false);
  LimbF(o, Lerp(S, E, 0.18f), Lerp(S, E, 0.72f), 0.124f, 0.108f, armCol, 12, false);  // biceps
  Ellipsoid(o, E, {0.092f, 0.092f, 0.092f}, armCol, 10, 7);
  LimbF(o, E, W, 0.092f, 0.066f, armCol, 12, false);
  LimbF(o, Lerp(E, W, 0.10f), Lerp(E, W, 0.55f), 0.104f, 0.088f, armCol, 12, false);  // antebrazo
  Ellipsoid(o, W, {0.068f, 0.068f, 0.068f}, armCol, 10, 7);
  if (fur) {
    FurLimb(o, S, E, 0.095f, 0.076f, 22, 0.034f, k.dark);
    FurLimb(o, E, W, 0.076f, 0.056f, 20, 0.032f, k.dark);
  }
}

// ---- Mano grande. Marco local: origen en la muneca, +Y hacia los dedos, +X hacia el pulgar, +Z sale de la palma.
// curl[0]=pulgar, [1..4]=indice..menique (0 abierto, 1 cerrado). Para la mano izquierda pasar un marco reflejado.
template <class CV>
void BuildHand(std::vector<CV>& o, const Xf& xf, const float curl[5]) {
  const Pal& k = P();
  XfScope scope(xf);
  auto handCol = [&](float, float, float nz) { return Mix(k.hand, k.palm, Smooth(0.25f, 0.75f, nz)); };
  Ellipsoid(o, {0.0f, 0.055f, -0.002f}, {0.060f, 0.070f, 0.027f}, handCol, 12, 8);
  Ellipsoid(o, {0.0f, 0.0f, 0.0f}, {0.046f, 0.042f, 0.034f}, handCol, 8, 6);
  const float fx[4] = {0.036f, 0.012f, -0.012f, -0.034f};
  const float len[4][3] = {{0.050f, 0.032f, 0.026f}, {0.056f, 0.036f, 0.028f}, {0.050f, 0.032f, 0.026f}, {0.040f, 0.026f, 0.022f}};
  for (int f = 0; f < 4; ++f) {
    const float c = std::min(1.0f, std::max(0.0f, curl[f + 1]));
    const float splay = fx[f] * 1.6f;
    const float ang[3] = {c * 1.30f, c * 1.55f, c * 1.05f};
    V3 p{fx[f], 0.105f, 0.0f};
    float th = 0.0f;
    const float rad[4] = {0.0195f, 0.0170f, 0.0150f, 0.0125f};
    for (int j = 0; j < 3; ++j) {
      th += ang[j];
      V3 dir = Norm({splay * (j == 0 ? 1.0f : 0.4f), std::cos(th), std::sin(th)});
      const V3 q = Add(p, Mul(dir, len[f][j]));
      LimbF(o, p, q, rad[j], rad[j + 1], handCol, 6, false);
      Ball(o, q, rad[j + 1] * 1.04f, k.hand, 6, 4);
      p = q;
    }
    Ellipsoid(o, Add(p, V3{0.0f, 0.0f, -0.0075f}), {0.0085f, 0.0075f, 0.0035f}, [&](float, float, float) { return k.nail; }, 6, 4);
  }
  // Pulgar
  {
    const float c = std::min(1.0f, std::max(0.0f, curl[0]));
    V3 p{0.048f, 0.026f, 0.004f};
    const float tl[3] = {0.034f, 0.034f, 0.028f};
    const float rad[4] = {0.0235f, 0.0205f, 0.0170f, 0.0140f};
    float cc = 0.0f;
    for (int j = 0; j < 3; ++j) {
      cc += (j == 0 ? 0.35f : 0.65f) * c;
      V3 dir = Norm({0.78f - 1.15f * cc, 0.62f - 0.25f * cc, 0.06f + 0.95f * cc});
      const V3 q = Add(p, Mul(dir, tl[j]));
      LimbF(o, p, q, rad[j], rad[j + 1], handCol, 6, false);
      Ball(o, q, rad[j + 1] * 1.04f, k.hand, 6, 4);
      p = q;
    }
    Ellipsoid(o, Add(p, V3{0.0f, 0.0f, -0.0075f}), {0.0095f, 0.0085f, 0.0035f}, [&](float, float, float) { return k.nail; }, 6, 4);
  }
}

// Codo por cinematica inversa de dos huesos. Devuelve la muneca alcanzable (recortada) en *Wout.
inline V3 SolveElbow(V3 S, V3 Wt, float L1, float L2, V3 pole, V3* Wout) {
  V3 d = Sub(Wt, S);
  float dist = Len(d);
  const V3 dir = dist > 1e-5f ? Mul(d, 1.0f / dist) : V3{0, 0, -1};
  dist = std::min(std::max(dist, 0.12f), (L1 + L2) * 0.995f);
  *Wout = Add(S, Mul(dir, dist));
  const float a = (L1 * L1 - L2 * L2 + dist * dist) / (2.0f * dist);
  const float h = std::sqrt(std::max(0.0f, L1 * L1 - a * a));
  V3 p = Sub(pole, Mul(dir, Dot(pole, dir)));
  if (Len(p) < 1e-4f) p = {0, -1, 0};
  return Add(Add(S, Mul(dir, a)), Mul(Norm(p), h));
}

// Mono de exhibicion (con cabeza, brazos y manos en reposo), mirando hacia +Z
template <class CV>
void BuildMonkey(std::vector<CV>& o) {
  BuildTorso(o);
  BuildHead2(o);
  for (int s = -1; s <= 1; s += 2) {
    const float sd = static_cast<float>(s);
    const V3 S{sd * 0.21f, 0.07f, 0.0f};
    V3 W{sd * 0.40f, -0.60f, 0.24f}, Wc;
    const V3 E = SolveElbow(S, W, 0.37f, 0.39f, V3{sd * 0.6f, -0.8f, -0.3f}, &Wc);
    BuildArm(o, S, E, Wc);
    Xf xf;
    xf.o = Wc;
    const V3 yy = Norm(Sub(W, E));
    V3 zd = V3{0.0f, 0.15f, -1.0f};
    zd = Norm(Sub(zd, Mul(yy, Dot(zd, yy))));  // palma hacia el cuerpo, dorso hacia el frente
    const V3 xr = Cross(yy, zd);
    const bool isRight = s < 0;                // el mono mira a +Z: su derecha es -X
    xf.y = Mul(yy, 1.5f);
    xf.x = Mul(isRight ? xr : Mul(xr, -1.0f), 1.5f);
    xf.z = Mul(zd, 1.5f);
    const float curl[5] = {0.25f, 0.25f, 0.3f, 0.3f, 0.35f};
    BuildHand(o, xf, curl);
  }
}

// ---- Habitacion de pruebas: 6 x 6 m, suelo plano, cuatro paredes, luces de techo ----
template <class CV>
void Quad(std::vector<CV>& o, V3 a, V3 b, V3 c, V3 d, C3 ca, C3 cb, C3 cc, C3 cd) {
  auto p = [&](V3 v, C3 k) { o.push_back({v.x, v.y, v.z, k.r, k.g, k.b, 1.0f}); };
  p(a, ca); p(b, cb); p(c, cc);
  p(a, ca); p(c, cc); p(d, cd);
}

template <class CV>
void BuildTestRoom(std::vector<CV>& o) {
  const float h = kHalf, fy = kFloorY, cy = kCeilY;
  for (int i = 0; i < 12; ++i)
    for (int j = 0; j < 12; ++j) {
      const float x0 = -h + static_cast<float>(i), z0 = -h + static_cast<float>(j);
      const C3 c = ((i + j) & 1) ? C3{0.30f, 0.33f, 0.40f} : C3{0.22f, 0.25f, 0.32f};
      Quad(o, {x0, fy, z0}, {x0 + 1, fy, z0}, {x0 + 1, fy, z0 + 1}, {x0, fy, z0 + 1}, c, c, c, c);
    }
  for (int k = 0; k < 24; ++k) {
    const float a0 = 6.2831853f * k / 24.0f, a1 = 6.2831853f * (k + 1) / 24.0f;
    const C3 c{0.13f, 0.83f, 0.93f};
    Quad(o, {0.55f * std::cos(a0), fy + 0.004f, 0.55f * std::sin(a0)}, {0.65f * std::cos(a0), fy + 0.004f, 0.65f * std::sin(a0)},
         {0.65f * std::cos(a1), fy + 0.004f, 0.65f * std::sin(a1)}, {0.55f * std::cos(a1), fy + 0.004f, 0.55f * std::sin(a1)}, c, c, c, c);
  }
  const C3 low{0.20f, 0.23f, 0.33f}, high{0.46f, 0.52f, 0.66f}, trim{0.13f, 0.62f, 0.72f};
  struct W { V3 a, b; };
  const W walls[4] = {{{-h, 0, -h}, {h, 0, -h}}, {{h, 0, -h}, {h, 0, h}}, {{h, 0, h}, {-h, 0, h}}, {{-h, 0, h}, {-h, 0, -h}}};
  for (const W& w : walls) {
    Quad(o, {w.a.x, fy, w.a.z}, {w.b.x, fy, w.b.z}, {w.b.x, cy, w.b.z}, {w.a.x, cy, w.a.z}, low, low, high, high);
    Quad(o, {w.a.x, fy + 0.55f, w.a.z}, {w.b.x, fy + 0.55f, w.b.z}, {w.b.x, fy + 0.62f, w.b.z}, {w.a.x, fy + 0.62f, w.a.z}, trim, trim, trim, trim);
    Quad(o, {w.a.x, fy, w.a.z}, {w.b.x, fy, w.b.z}, {w.b.x, fy + 0.12f, w.b.z}, {w.a.x, fy + 0.12f, w.a.z},
         {0.10f, 0.11f, 0.16f}, {0.10f, 0.11f, 0.16f}, {0.10f, 0.11f, 0.16f}, {0.10f, 0.11f, 0.16f});
  }
  const C3 ceil{0.55f, 0.58f, 0.68f};
  Quad(o, {-h, cy, -h}, {h, cy, -h}, {h, cy, h}, {-h, cy, h}, ceil, ceil, ceil, ceil);
  for (int s = 0; s < 4; ++s) {
    const float lx = (s & 1) ? 3.0f : -3.0f, lz = (s & 2) ? 3.0f : -3.0f;
    const C3 w{1.0f, 0.98f, 0.90f};
    Quad(o, {lx - 0.5f, cy - 0.01f, lz - 0.5f}, {lx + 0.5f, cy - 0.01f, lz - 0.5f}, {lx + 0.5f, cy - 0.01f, lz + 0.5f}, {lx - 0.5f, cy - 0.01f, lz + 0.5f}, w, w, w, w);
  }
}

// ---- Estructuras de prueba (cajas alineadas a los ejes): escalera, plataformas, pilares, losa flotante, muro bajo ----
struct Box { float x0, y0, z0, x1, y1, z1; C3 col; };
constexpr float kF = kFloorY;
inline const Box kBoxes[] = {
    {2.4f, kF, -5.0f, 3.3f, kF + 0.5f, -3.0f, {0.62f, 0.50f, 0.36f}},
    {3.3f, kF, -5.0f, 4.2f, kF + 1.0f, -3.0f, {0.56f, 0.46f, 0.34f}},
    {4.2f, kF, -5.0f, 5.1f, kF + 1.5f, -3.0f, {0.50f, 0.42f, 0.32f}},
    {5.1f, kF, -5.0f, 6.0f, kF + 2.0f, -3.0f, {0.44f, 0.38f, 0.30f}},
    {-5.5f, kF, 2.5f, -2.5f, kF + 1.6f, 5.5f, {0.40f, 0.52f, 0.62f}},
    {-3.3f, kF, -3.3f, -2.7f, kCeilY, -2.7f, {0.70f, 0.38f, 0.30f}},
    {-0.3f, kF, 3.7f, 0.3f, kCeilY, 4.3f, {0.70f, 0.38f, 0.30f}},
    {3.7f, kF, 3.2f, 4.3f, kCeilY, 3.8f, {0.70f, 0.38f, 0.30f}},
    {2.0f, 0.8f, 2.0f, 4.0f, 1.0f, 4.0f, {0.35f, 0.62f, 0.45f}},
    {-1.0f, kF, -4.6f, 1.0f, kF + 0.9f, -4.4f, {0.55f, 0.55f, 0.62f}},
};
constexpr int kBoxCount = sizeof(kBoxes) / sizeof(kBoxes[0]);

template <class CV>
void BuildTestBoxes(std::vector<CV>& o) {
  for (int i = 0; i < kBoxCount; ++i) {
    const Box& b = kBoxes[i];
    const C3 top = Scale(b.col, 1.15f), side = Scale(b.col, 0.85f), side2 = Scale(b.col, 0.68f), bot = Scale(b.col, 0.45f);
    auto q = [&](V3 a, V3 bb, V3 c, V3 d, C3 k) { Quad(o, a, bb, c, d, k, k, k, k); };
    q({b.x0, b.y1, b.z0}, {b.x1, b.y1, b.z0}, {b.x1, b.y1, b.z1}, {b.x0, b.y1, b.z1}, top);
    q({b.x0, b.y0, b.z0}, {b.x1, b.y0, b.z0}, {b.x1, b.y0, b.z1}, {b.x0, b.y0, b.z1}, bot);
    q({b.x0, b.y0, b.z0}, {b.x1, b.y0, b.z0}, {b.x1, b.y1, b.z0}, {b.x0, b.y1, b.z0}, side);
    q({b.x0, b.y0, b.z1}, {b.x1, b.y0, b.z1}, {b.x1, b.y1, b.z1}, {b.x0, b.y1, b.z1}, side);
    q({b.x0, b.y0, b.z0}, {b.x0, b.y0, b.z1}, {b.x0, b.y1, b.z1}, {b.x0, b.y1, b.z0}, side2);
    q({b.x1, b.y0, b.z0}, {b.x1, b.y0, b.z1}, {b.x1, b.y1, b.z1}, {b.x1, b.y1, b.z0}, side2);
  }
}

}  // namespace monomodel

