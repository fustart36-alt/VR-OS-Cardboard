#include "scene/vr_home_room_scene.h"
#include "scene/living_room.h"
#include "scene/mono_model.h"
#include "scene/lobby_model.h"

#include <android/log.h>
#include <algorithm>
#include <cmath>

#define LOG_TAG "VROS_SCENE"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace vros {

// Tamaño de la imagen de cámara y del esqueleto (sube el número para agrandar)
constexpr float kHandViewScale = 3.0f;

namespace {

constexpr float kPi = 3.1415926535f;
constexpr float kDwellSelectSeconds = 0.7f;  // apoyar el dedo sobre el botón ~0,7 s lo presiona

const char* kColorVertexShader = R"(
  uniform mat4 uMvp;
  attribute vec3 aPosition;
  attribute vec4 aColor;
  varying vec4 vColor;
  void main() {
    vColor = aColor;
    gl_Position = uMvp * vec4(aPosition, 1.0);
  }
)";

const char* kColorFragmentShader = R"(
  precision mediump float;
  varying vec4 vColor;
  void main() {
    gl_FragColor = vColor;
  }
)";

const char* kPanelVertexShader = R"(
  uniform mat4 uMvp;
  attribute vec3 aPosition;
  attribute vec2 aTexCoord;
  varying vec2 vTexCoord;
  void main() {
    vTexCoord = aTexCoord;
    gl_Position = uMvp * vec4(aPosition, 1.0);
  }
)";

const char* kPanelFragmentShader = R"(
  precision mediump float;
  uniform sampler2D uTexture;
  uniform float uHighlight;
  varying vec2 vTexCoord;
  void main() {
    vec4 texColor = texture2D(uTexture, vTexCoord);
    // Borde sutil brillante cuando la mirada apunta al botón 3D
    float edgeX = min(vTexCoord.x, 1.0 - vTexCoord.x);
    float edgeY = min(vTexCoord.y, 1.0 - vTexCoord.y);
    float border = (edgeX < 0.025 || edgeY < 0.05) ? 1.0 : 0.0;
    vec3 glow = vec3(0.13, 0.83, 0.93) * border * uHighlight;
    gl_FragColor = vec4(texColor.rgb + glow * 0.85, texColor.a);
  }
)";

void PushQuad(
    std::vector<VrHomeRoomScene::ColorVertex>& out,
    const Vec3& a,
    const Vec3& b,
    const Vec3& c,
    const Vec3& d,
    float r,
    float g,
    float bl,
    float al = 1.0f) {
  out.push_back({a.x, a.y, a.z, r, g, bl, al});
  out.push_back({b.x, b.y, b.z, r, g, bl, al});
  out.push_back({c.x, c.y, c.z, r, g, bl, al});

  out.push_back({a.x, a.y, a.z, r, g, bl, al});
  out.push_back({c.x, c.y, c.z, r, g, bl, al});
  out.push_back({d.x, d.y, d.z, r, g, bl, al});
}

void PushBox(
    std::vector<VrHomeRoomScene::ColorVertex>& out,
    const Vec3& center,
    float sx,
    float sy,
    float sz,
    float r,
    float g,
    float b) {
  float hx = sx * 0.5f;
  float hy = sy * 0.5f;
  float hz = sz * 0.5f;

  Vec3 p000{center.x - hx, center.y - hy, center.z - hz};
  Vec3 p100{center.x + hx, center.y - hy, center.z - hz};
  Vec3 p110{center.x + hx, center.y + hy, center.z - hz};
  Vec3 p010{center.x - hx, center.y + hy, center.z - hz};

  Vec3 p001{center.x - hx, center.y - hy, center.z + hz};
  Vec3 p101{center.x + hx, center.y - hy, center.z + hz};
  Vec3 p111{center.x + hx, center.y + hy, center.z + hz};
  Vec3 p011{center.x - hx, center.y + hy, center.z + hz};

  // Caras con sombreado direccional suave para realzar el volumen 3D
  PushQuad(out, p001, p101, p111, p011, r * 1.05f, g * 1.05f, b * 1.05f);
  PushQuad(out, p100, p000, p010, p110, r * 0.85f, g * 0.85f, b * 0.85f);
  PushQuad(out, p000, p001, p011, p010, r * 0.92f, g * 0.92f, b * 0.92f);
  PushQuad(out, p101, p100, p110, p111, r * 0.78f, g * 0.78f, b * 0.78f);
  PushQuad(out, p011, p111, p110, p010, r * 1.15f, g * 1.15f, b * 1.15f);
  PushQuad(out, p000, p100, p101, p001, r * 0.65f, g * 0.65f, b * 0.65f);
}

void PushOctahedron(
    std::vector<VrHomeRoomScene::ColorVertex>& out,
    float radius) {
  Vec3 top{0.0f, radius, 0.0f};
  Vec3 bottom{0.0f, -radius, 0.0f};
  Vec3 front{0.0f, 0.0f, radius};
  Vec3 back{0.0f, 0.0f, -radius};
  Vec3 left{-radius, 0.0f, 0.0f};
  Vec3 right{radius, 0.0f, 0.0f};

  auto addTri = [&](const Vec3& a, const Vec3& b, const Vec3& c, float r, float g, float bl) {
    out.push_back({a.x, a.y, a.z, r, g, bl, 1.0f});
    out.push_back({b.x, b.y, b.z, r, g, bl, 1.0f});
    out.push_back({c.x, c.y, c.z, r, g, bl, 1.0f});
  };

  addTri(top, left, front, 0.14f, 0.84f, 0.94f);
  addTri(top, front, right, 0.11f, 0.66f, 0.86f);
  addTri(top, right, back, 0.25f, 0.45f, 0.92f);
  addTri(top, back, left, 0.18f, 0.56f, 0.88f);

  addTri(bottom, front, left, 0.08f, 0.44f, 0.62f);
  addTri(bottom, right, front, 0.07f, 0.36f, 0.56f);
  addTri(bottom, back, right, 0.14f, 0.28f, 0.60f);
  addTri(bottom, left, back, 0.10f, 0.32f, 0.54f);
}


// Punta del índice y gesto de pellizco, en espacio de la cabeza (en metros), a partir de los 21 puntos de la mano.
bool ComputeHandPointing(const std::vector<float>& hp, Vec3* tip, Vec3* dir, Vec3* side, float* pinch_ratio, Vec3* thumb = nullptr) {
  if (hp.size() < 63) return false;
  constexpr float kHFov = 65.0f * 3.14159265f / 180.0f;  // igual que en el dibujo de la mano 3D
  constexpr float kAspect = 0.75f;
  constexpr float kPalmWidthM = 0.08f;
  const float tan_half = std::tan(kHFov * 0.5f);
  const float* lm = hp.data();
  float dx = lm[17 * 3 + 0] - lm[5 * 3 + 0];
  float dy = (lm[17 * 3 + 1] - lm[5 * 3 + 1]) * kAspect;
  float palm = std::sqrt(dx * dx + dy * dy);
  if (palm < 0.02f) return false;
  float dist = std::clamp(kPalmWidthM / (palm * 2.0f * tan_half), 0.2f, 1.2f);
  float wm = 2.0f * dist * tan_half;
  *tip = Vec3((lm[8 * 3 + 0] - 0.5f) * wm, (0.5f - lm[8 * 3 + 1]) * wm * kAspect, -(dist + lm[8 * 3 + 2] * wm));
  float ex = (lm[8 * 3 + 0] - lm[5 * 3 + 0]) * wm;
  float ey = (lm[5 * 3 + 1] - lm[8 * 3 + 1]) * wm * kAspect;
  float finger_len = 1.1f * kPalmWidthM;
  float ez2 = finger_len * finger_len - ex * ex - ey * ey;
  float ez = ez2 > 0.0f ? std::sqrt(ez2) : 0.0f;
  *dir = Vec3(ex, ey, -ez).Normalized();
  auto pt = [&](int j) {
    return Vec3((lm[j * 3 + 0] - 0.5f) * wm, (0.5f - lm[j * 3 + 1]) * wm * kAspect, -(dist + lm[j * 3 + 2] * wm));
  };
  *side = Vec3::Cross(pt(5) - pt(0), pt(17) - pt(0));
  if (thumb) *thumb = pt(4);
  float tx = lm[4 * 3 + 0] - lm[8 * 3 + 0];
  float ty = (lm[4 * 3 + 1] - lm[8 * 3 + 1]) * kAspect;
  *pinch_ratio = std::sqrt(tx * tx + ty * ty) / palm;
  return true;
}

// Pose de una mano en el espacio de la cabeza: muneca, eje de los dedos (Y), eje hacia el pulgar (X) y cierre de cada dedo
bool MonoHandPose(const float* lm, Vec3* wrist, Vec3* ya, Vec3* xa, float* curl, float* sx) {
  constexpr float kHFov = 65.0f * 3.14159265f / 180.0f;
  constexpr float kAspect = 0.75f;
  constexpr float kPalmWidthM = 0.08f;
  const float tan_half = std::tan(kHFov * 0.5f);
  const float dx = lm[17 * 3 + 0] - lm[5 * 3 + 0];
  const float dy = (lm[17 * 3 + 1] - lm[5 * 3 + 1]) * kAspect;
  const float palm = std::sqrt(dx * dx + dy * dy);
  if (palm < 0.02f) return false;
  const float dist = std::clamp(kPalmWidthM / (palm * 2.0f * tan_half), 0.2f, 1.2f);
  const float wm = 2.0f * dist * tan_half;
  auto pt = [&](int j) {
    return Vec3((lm[j * 3 + 0] - 0.5f) * wm, (0.5f - lm[j * 3 + 1]) * wm * kAspect, -(dist + lm[j * 3 + 2] * wm));
  };
  const Vec3 w0 = pt(0);
  Vec3 y = pt(9) - w0;
  if (y.Length() < 1e-5f) return false;
  y = y.Normalized();
  Vec3 lat = pt(5) - pt(17);
  lat = lat - y * Vec3::Dot(lat, y);
  if (lat.Length() < 1e-5f) return false;
  *wrist = w0;
  *ya = y;
  *xa = lat.Normalized();
  static const int tips[5] = {4, 8, 12, 16, 20};
  static const int mcps[5] = {2, 5, 9, 13, 17};
  for (int i = 0; i < 5; ++i) {
    const float a = (pt(tips[i]) - w0).Length();
    const float b = (pt(mcps[i]) - w0).Length() + 1e-5f;
    curl[i] = std::clamp((1.95f - a / b) / 0.85f, 0.0f, 1.0f);
  }
  *sx = lm[0];
  return true;
}

// ---- Piezas de ajedrez: perfiles de revolucion + cajas, en unidades de casilla ----
struct PV { float x, y, z; int tone; };  // tone 0 color base, 1 detalle dorado/celeste, 2 oscuro
using PMesh = std::vector<PV>;
struct ProfPt { float r, y; int tone; };

void AddRevolve(PMesh& m, const std::vector<ProfPt>& p, int seg, float cx = 0.0f, float cz = 0.0f) {
  const float tp = 6.2831853f;
  for (size_t i = 0; i + 1 < p.size(); ++i) {
    for (int k = 0; k < seg; ++k) {
      float a0 = tp * k / seg, a1 = tp * (k + 1) / seg;
      float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
      int t = p[i].tone;
      PV A{cx + p[i].r * c0, p[i].y, cz + p[i].r * s0, t};
      PV B{cx + p[i].r * c1, p[i].y, cz + p[i].r * s1, t};
      PV C{cx + p[i + 1].r * c0, p[i + 1].y, cz + p[i + 1].r * s0, t};
      PV D{cx + p[i + 1].r * c1, p[i + 1].y, cz + p[i + 1].r * s1, t};
      m.push_back(A); m.push_back(B); m.push_back(C);
      m.push_back(B); m.push_back(D); m.push_back(C);
    }
  }
  const ProfPt& t = p.back();
  if (t.r > 0.001f) {
    for (int k = 0; k < seg; ++k) {
      float a0 = tp * k / seg, a1 = tp * (k + 1) / seg;
      m.push_back({cx, t.y, cz, t.tone});
      m.push_back({cx + t.r * std::cos(a0), t.y, cz + t.r * std::sin(a0), t.tone});
      m.push_back({cx + t.r * std::cos(a1), t.y, cz + t.r * std::sin(a1), t.tone});
    }
  }
}

void AddBox(PMesh& m, float cx, float cy, float cz, float hx, float hy, float hz, int tone,
            float rz = 0.0f, float rx = 0.0f) {
  float cr = std::cos(rz), sr = std::sin(rz), cX = std::cos(rx), sX = std::sin(rx);
  PV c[8];
  for (int i = 0; i < 8; ++i) {
    float x = ((i & 1) ? hx : -hx), y = ((i & 2) ? hy : -hy), z = ((i & 4) ? hz : -hz);
    float x1 = x * cr - y * sr, y1 = x * sr + y * cr;
    float y2 = y1 * cX - z * sX, z2 = y1 * sX + z * cX;
    c[i] = {cx + x1, cy + y2, cz + z2, tone};
  }
  static const int f[6][4] = {{0,2,6,4},{1,5,7,3},{0,4,5,1},{2,3,7,6},{0,1,3,2},{4,6,7,5}};
  for (const auto& q : f) {
    m.push_back(c[q[0]]); m.push_back(c[q[1]]); m.push_back(c[q[2]]);
    m.push_back(c[q[0]]); m.push_back(c[q[2]]); m.push_back(c[q[3]]);
  }
}

void PieceBase(std::vector<ProfPt>& p) {
  p = {{0.40f, 0.00f, 0}, {0.40f, 0.06f, 1}, {0.34f, 0.08f, 0}, {0.30f, 0.12f, 0}};
}

const PMesh& PieceMesh(int type) {
  static PMesh meshes[7];
  static bool built = false;
  if (!built) {
    built = true;
    const int sg = 10;
    std::vector<ProfPt> p;
    // Peon: cuello fino, collar dorado y cabeza redonda
    PieceBase(p);
    p.insert(p.end(), {{0.17f,0.32f,0},{0.12f,0.42f,0},{0.23f,0.44f,1},{0.23f,0.48f,1},{0.11f,0.50f,0},
                       {0.17f,0.54f,0},{0.22f,0.62f,0},{0.19f,0.72f,0},{0.10f,0.78f,0},{0.0f,0.80f,0}});
    AddRevolve(meshes[chess::kPawn], p, sg);
    // Torre: cuerpo recto, borde dorado y 4 almenas
    PieceBase(p);
    p.insert(p.end(), {{0.27f,0.22f,0},{0.25f,0.55f,0},{0.35f,0.58f,1},{0.35f,0.70f,1},{0.28f,0.72f,2},{0.28f,0.74f,2}});
    AddRevolve(meshes[chess::kRook], p, sg);
    AddBox(meshes[chess::kRook], 0.21f, 0.82f, 0.0f, 0.08f, 0.08f, 0.10f, 0);
    AddBox(meshes[chess::kRook], -0.21f, 0.82f, 0.0f, 0.08f, 0.08f, 0.10f, 0);
    AddBox(meshes[chess::kRook], 0.0f, 0.82f, 0.21f, 0.10f, 0.08f, 0.08f, 0);
    AddBox(meshes[chess::kRook], 0.0f, 0.82f, -0.21f, 0.10f, 0.08f, 0.08f, 0);
    // Caballo: cuerpo bajo + cabeza angular con hocico, orejas, crin y ojos
    PieceBase(p);
    p.insert(p.end(), {{0.27f,0.25f,0},{0.24f,0.42f,0},{0.30f,0.45f,1},{0.30f,0.49f,1},{0.22f,0.51f,0}});
    AddRevolve(meshes[chess::kKnight], p, sg);
    PMesh& k = meshes[chess::kKnight];
    AddBox(k, 0.0f, 0.68f, -0.03f, 0.12f, 0.17f, 0.15f, 0, 0.0f, 0.22f);
    AddBox(k, 0.0f, 0.90f, 0.10f, 0.11f, 0.10f, 0.17f, 0, 0.0f, 0.35f);
    AddBox(k, 0.0f, 0.82f, 0.31f, 0.085f, 0.075f, 0.12f, 0, 0.0f, 0.45f);
    AddBox(k, 0.0f, 0.80f, -0.14f, 0.035f, 0.20f, 0.06f, 1, 0.0f, 0.15f);
    AddBox(k, 0.06f, 1.02f, 0.0f, 0.03f, 0.07f, 0.03f, 0);
    AddBox(k, -0.06f, 1.02f, 0.0f, 0.03f, 0.07f, 0.03f, 0);
    AddBox(k, 0.112f, 0.92f, 0.13f, 0.012f, 0.022f, 0.022f, 2);
    AddBox(k, -0.112f, 0.92f, 0.13f, 0.012f, 0.022f, 0.022f, 2);
    // Alfil: mitra alta con ranura, collar dorado y bolita
    PieceBase(p);
    p.insert(p.end(), {{0.28f,0.14f,0},{0.16f,0.40f,0},{0.12f,0.55f,0},{0.24f,0.58f,1},{0.24f,0.62f,1},{0.11f,0.64f,0},
                       {0.17f,0.72f,0},{0.21f,0.84f,0},{0.17f,0.96f,0},{0.08f,1.05f,0},{0.0f,1.08f,0}});
    AddRevolve(meshes[chess::kBishop], p, sg);
    p = {{0.05f,1.08f,1},{0.07f,1.13f,1},{0.05f,1.18f,1},{0.0f,1.20f,1}};
    AddRevolve(meshes[chess::kBishop], p, 8);
    AddBox(meshes[chess::kBishop], 0.0f, 0.90f, 0.11f, 0.20f, 0.014f, 0.05f, 2, 0.6f, 0.0f);
    // Reina: cuerpo alto, collar, corona con 8 puntas y bola central
    PieceBase(p);
    p.insert(p.end(), {{0.30f,0.14f,0},{0.20f,0.35f,0},{0.14f,0.65f,0},{0.28f,0.70f,1},{0.28f,0.76f,1},{0.15f,0.78f,0},
                       {0.26f,0.90f,0},{0.30f,1.00f,0},{0.22f,1.02f,2}});
    AddRevolve(meshes[chess::kQueen], p, sg);
    for (int i = 0; i < 8; ++i) {
      float a = 6.2831853f * i / 8.0f;
      std::vector<ProfPt> sp = {{0.06f, 1.00f, 1}, {0.0f, 1.17f, 1}};
      AddRevolve(meshes[chess::kQueen], sp, 5, 0.23f * std::cos(a), 0.23f * std::sin(a));
    }
    p = {{0.08f,1.02f,1},{0.10f,1.10f,1},{0.07f,1.18f,1},{0.0f,1.22f,1}};
    AddRevolve(meshes[chess::kQueen], p, 8);
    // Rey: el mas alto, corona plana y cruz dorada
    PieceBase(p);
    p.insert(p.end(), {{0.30f,0.14f,0},{0.20f,0.35f,0},{0.15f,0.70f,0},{0.28f,0.75f,1},{0.28f,0.81f,1},{0.16f,0.83f,0},
                       {0.25f,0.95f,0},{0.27f,1.08f,0},{0.20f,1.10f,2}});
    AddRevolve(meshes[chess::kKing], p, sg);
    AddBox(meshes[chess::kKing], 0.0f, 1.32f, 0.0f, 0.045f, 0.20f, 0.045f, 1);
    AddBox(meshes[chess::kKing], 0.0f, 1.36f, 0.0f, 0.15f, 0.045f, 0.045f, 1);
  }
  return meshes[type];
}

// ---- Teclado y barra del navegador VR ----
struct WebKey { std::string out; float x0, x1; int row; };
const std::vector<WebKey>& WebKeys() {
  static std::vector<WebKey> keys;
  if (!keys.empty()) return keys;
  const std::vector<std::vector<std::string>> rows = {
      {"1","2","3","4","5","6","7","8","9","0","<"},
      {"q","w","e","r","t","y","u","i","o","p"},
      {"a","s","d","f","g","h","j","k","l","\xC3\xB1"},
      {"z","x","c","v","b","n","m",",",".","-"}};
  for (int r = 0; r < 4; ++r) {
    const float w = 11.0f / static_cast<float>(rows[r].size());
    for (size_t i = 0; i < rows[r].size(); ++i)
      keys.push_back({rows[r][i], static_cast<float>(i) * w, static_cast<float>(i + 1) * w, r});
  }
  keys.push_back({".com", 0.0f, 2.5f, 4});
  keys.push_back({" ", 2.5f, 7.5f, 4});
  keys.push_back({"/", 7.5f, 9.0f, 4});
  keys.push_back({"\n", 9.0f, 11.0f, 4});
  return keys;
}
const float kBarX0[7] = {0.000f, 0.095f, 0.235f, 0.385f, 0.750f, 0.835f, 0.920f};
const float kBarX1[7] = {0.090f, 0.230f, 0.380f, 0.745f, 0.830f, 0.915f, 1.000f};
const float kWebPageW = 0.60f, kWebPageH = 0.375f, kWebBarH = 0.05f, kWebKeysW = 0.60f, kWebKeysH = 0.218f;
const float kWebBarY = 0.2165f, kWebKeysY = -0.3085f;
const float kWebDotX = 0.33f, kWebDotY = -0.40f;

}  // namespace

VrHomeRoomScene::VrHomeRoomScene() {
  BuildRoomGeometry();
  BuildFloatingMenuLayout();
}

VrHomeRoomScene::~VrHomeRoomScene() {
  ChessStopBot();
  ReleaseGl();
}

GLuint VrHomeRoomScene::CompileShader(GLenum type, const char* source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);
  GLint compiled = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (!compiled) {
    char log[512];
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    LOGE("Error compilando shader: %s", log);
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}

GLuint VrHomeRoomScene::LinkProgram(const char* vert_src, const char* frag_src) {
  GLuint vs = CompileShader(GL_VERTEX_SHADER, vert_src);
  GLuint fs = CompileShader(GL_FRAGMENT_SHADER, frag_src);
  if (vs == 0 || fs == 0) return 0;

  GLuint program = glCreateProgram();
  glAttachShader(program, vs);
  glAttachShader(program, fs);
  glLinkProgram(program);

  glDeleteShader(vs);
  glDeleteShader(fs);

  GLint linked = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[512];
    glGetProgramInfoLog(program, sizeof(log), nullptr, log);
    LOGE("Error enlazando programa GL: %s", log);
    glDeleteProgram(program);
    return 0;
  }
  return program;
}

void VrHomeRoomScene::InitializeGl() {
  ReleaseGl();

  color_program_ = LinkProgram(kColorVertexShader, kColorFragmentShader);
  color_pos_attr_ = glGetAttribLocation(color_program_, "aPosition");
  color_col_attr_ = glGetAttribLocation(color_program_, "aColor");
  color_mvp_uniform_ = glGetUniformLocation(color_program_, "uMvp");

  panel_program_ = LinkProgram(kPanelVertexShader, kPanelFragmentShader);
  panel_pos_attr_ = glGetAttribLocation(panel_program_, "aPosition");
  panel_uv_attr_ = glGetAttribLocation(panel_program_, "aTexCoord");
  panel_mvp_uniform_ = glGetUniformLocation(panel_program_, "uMvp");
  panel_tex_uniform_ = glGetUniformLocation(panel_program_, "uTexture");
  panel_highlight_uniform_ = glGetUniformLocation(panel_program_, "uHighlight");

  glGenTextures(kTexSlotCount, textures_);
  uint8_t fallback_pixel[4] = {15, 25, 45, 255};
  for (int i = 0; i < kTexSlotCount; ++i) {
    glBindTexture(GL_TEXTURE_2D, textures_[i]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, fallback_pixel);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
}

void VrHomeRoomScene::ReleaseGl() {
  if (color_program_ != 0) {
    glDeleteProgram(color_program_);
    color_program_ = 0;
  }
  if (panel_program_ != 0) {
    glDeleteProgram(panel_program_);
    panel_program_ = 0;
  }
  if (textures_[0] != 0) {
    glDeleteTextures(kTexSlotCount, textures_);
    for (int i = 0; i < kTexSlotCount; ++i) {
      textures_[i] = 0;
    }
  }
}

void VrHomeRoomScene::UploadPanelTexture(
    int32_t slot_id,
    int32_t width,
    int32_t height,
    const uint8_t* rgba_pixels) {
  if (slot_id < 0 || slot_id >= kTexSlotCount || rgba_pixels == nullptr) return;
  if (textures_[slot_id] == 0) return;

  glBindTexture(GL_TEXTURE_2D, textures_[slot_id]);
  glTexImage2D(
      GL_TEXTURE_2D,
      0,
      GL_RGBA,
      width,
      height,
      0,
      GL_RGBA,
      GL_UNSIGNED_BYTE,
      rgba_pixels);
  glBindTexture(GL_TEXTURE_2D, 0);
  if (slot_id == kTexCamera) camera_texture_ready_ = true;
}

void VrHomeRoomScene::BuildRoomGeometry() {
  room_triangles_.clear();
  room_grid_lines_.clear();
  beacon_triangles_.clear();
  PushOctahedron(beacon_triangles_, 0.24f);
  livingroom::BuildLivingRoom(room_triangles_);
  return;

  constexpr float kHalfW = 5.2f;
  constexpr float kHalfD = 5.2f;
  constexpr float kFloorY = -1.6f;
  constexpr float kCeilY = 2.9f;

  // Suelo base oscuro
  PushQuad(
      room_triangles_,
      {-kHalfW, kFloorY, kHalfD},
      {kHalfW, kFloorY, kHalfD},
      {kHalfW, kFloorY, -kHalfD},
      {-kHalfW, kFloorY, -kHalfD},
      0.03f, 0.05f, 0.10f);

  // Techo base oscuro
  PushQuad(
      room_triangles_,
      {-kHalfW, kCeilY, -kHalfD},
      {kHalfW, kCeilY, -kHalfD},
      {kHalfW, kCeilY, kHalfD},
      {-kHalfW, kCeilY, kHalfD},
      0.025f, 0.04f, 0.08f);

  // Pared Norte (-Z, detrás del menú flotante)
  PushQuad(
      room_triangles_,
      {-kHalfW, kFloorY, -kHalfD},
      {kHalfW, kFloorY, -kHalfD},
      {kHalfW, kCeilY, -kHalfD},
      {-kHalfW, kCeilY, -kHalfD},
      0.05f, 0.08f, 0.15f);

  // Pared Sur (+Z, detrás del usuario al girar 180°)
  PushQuad(
      room_triangles_,
      {kHalfW, kFloorY, kHalfD},
      {-kHalfW, kFloorY, kHalfD},
      {-kHalfW, kCeilY, kHalfD},
      {kHalfW, kCeilY, kHalfD},
      0.045f, 0.07f, 0.135f);

  // Pared Oeste (-X, izquierda)
  PushQuad(
      room_triangles_,
      {-kHalfW, kFloorY, kHalfD},
      {-kHalfW, kFloorY, -kHalfD},
      {-kHalfW, kCeilY, -kHalfD},
      {-kHalfW, kCeilY, kHalfD},
      0.04f, 0.068f, 0.13f);

  // Pared Este (+X, derecha)
  PushQuad(
      room_triangles_,
      {kHalfW, kFloorY, -kHalfD},
      {kHalfW, kFloorY, kHalfD},
      {kHalfW, kCeilY, kHalfD},
      {kHalfW, kCeilY, -kHalfD},
      0.04f, 0.068f, 0.13f);

  // Franjas luminosas horizontales en las 4 paredes (referencia de horizonte 360°)
  const float stripY0 = -0.06f;
  const float stripY1 = 0.02f;
  const float inset = kHalfW - 0.02f;
  PushQuad(room_triangles_, {-inset, stripY0, -inset}, {inset, stripY0, -inset},
           {inset, stripY1, -inset}, {-inset, stripY1, -inset}, 0.09f, 0.56f, 0.72f);
  PushQuad(room_triangles_, {inset, stripY0, inset}, {-inset, stripY0, inset},
           {-inset, stripY1, inset}, {inset, stripY1, inset}, 0.25f, 0.34f, 0.78f);
  PushQuad(room_triangles_, {-inset, stripY0, inset}, {-inset, stripY0, -inset},
           {-inset, stripY1, -inset}, {-inset, stripY1, inset}, 0.10f, 0.45f, 0.65f);
  PushQuad(room_triangles_, {inset, stripY0, -inset}, {inset, stripY0, inset},
           {inset, stripY1, inset}, {inset, stripY1, -inset}, 0.10f, 0.45f, 0.65f);

  // Paneles de luz en el techo
  PushQuad(room_triangles_, {-2.6f, kCeilY - 0.02f, -1.8f}, {2.6f, kCeilY - 0.02f, -1.8f},
           {2.6f, kCeilY - 0.02f, -1.55f}, {-2.6f, kCeilY - 0.02f, -1.55f}, 0.35f, 0.75f, 0.90f);
  PushQuad(room_triangles_, {-2.6f, kCeilY - 0.02f, 1.55f}, {2.6f, kCeilY - 0.02f, 1.55f},
           {2.6f, kCeilY - 0.02f, 1.8f}, {-2.6f, kCeilY - 0.02f, 1.8f}, 0.30f, 0.55f, 0.85f);

  // 4 columnas estructurales 3D en las esquinas para paralaje binocular fuerte
  const float colDist = 4.25f;
  const float colCenterY = (kFloorY + kCeilY) * 0.5f;
  const float colH = kCeilY - kFloorY;
  PushBox(room_triangles_, {-colDist, colCenterY, -colDist}, 0.48f, colH, 0.48f, 0.09f, 0.15f, 0.26f);
  PushBox(room_triangles_, {colDist, colCenterY, -colDist}, 0.48f, colH, 0.48f, 0.09f, 0.15f, 0.26f);
  PushBox(room_triangles_, {-colDist, colCenterY, colDist}, 0.48f, colH, 0.48f, 0.09f, 0.15f, 0.26f);
  PushBox(room_triangles_, {colDist, colCenterY, colDist}, 0.48f, colH, 0.48f, 0.09f, 0.15f, 0.26f);

  // Pedestales 3D laterales y traseros (visibles al girar la cabeza 90° y 180°)
  PushBox(room_triangles_, {-2.8f, kFloorY + 0.45f, -3.2f}, 0.65f, 0.90f, 0.65f, 0.11f, 0.18f, 0.32f);
  PushBox(room_triangles_, {2.9f, kFloorY + 0.45f, 2.7f}, 0.65f, 0.90f, 0.65f, 0.11f, 0.18f, 0.32f);
  PushBox(room_triangles_, {-2.6f, kFloorY + 0.35f, 3.1f}, 0.80f, 0.70f, 0.80f, 0.10f, 0.16f, 0.28f);

  // Cuadrícula 3D del suelo (1 m por celda) para percepción clara de profundidad
  const float gridY = kFloorY + 0.01f;
  for (int i = -5; i <= 5; ++i) {
    float coord = static_cast<float>(i);
    float intensity = (i == 0) ? 0.55f : 0.22f;
    room_grid_lines_.push_back({coord, gridY, -5.0f, 0.08f, intensity * 0.95f, intensity * 1.15f, 1.0f});
    room_grid_lines_.push_back({coord, gridY, 5.0f, 0.08f, intensity * 0.95f, intensity * 1.15f, 1.0f});

    room_grid_lines_.push_back({-5.0f, gridY, coord, 0.08f, intensity * 0.95f, intensity * 1.15f, 1.0f});
    room_grid_lines_.push_back({5.0f, gridY, coord, 0.08f, intensity * 0.95f, intensity * 1.15f, 1.0f});
  }

  PushOctahedron(beacon_triangles_, 0.24f);
}

void VrHomeRoomScene::BuildFloatingMenuLayout() {
  buttons_.clear();
  const float baseZ = -2.55f;
  const float navW = 0.46f, navH = 0.164f, navY = -0.52f;
  const float barX = 0.0f, barW = 1.13f, barH = 0.16f;
  auto nav = [&](int id, TextureSlot slot, float x, VrMenuSection sec, bool sel) {
    buttons_.push_back({id, slot, {x, navY, baseZ}, 0.0f, navW, navH, true, sel,
                        VrSystemAction::kSectionChanged, sec, true, false});
  };
  auto bar = [&](int id, TextureSlot slot, int row, VrSystemAction act, VrMenuSection owner, bool game) {
    buttons_.push_back({id, slot, {barX, 0.50f - 0.185f * row, baseZ}, 0.0f, barW, barH, false, false,
                        act, owner, false, game});
  };
  auto tile = [&](int id, TextureSlot slot, int idx, VrMenuSection owner, bool game) {
    buttons_.push_back({id, slot, {-0.75f + 0.5f * static_cast<float>(idx), 0.12f, baseZ}, 0.0f, 0.42f, 0.42f,
                        false, false, VrSystemAction::kNone, owner, false, game});
  };
  nav(1, kTexBtnHome, -0.765f, VrMenuSection::kHome, true);
  nav(2, kTexBtnGames, -0.255f, VrMenuSection::kGames, false);
  nav(3, kTexBtnApps, 0.255f, VrMenuSection::kApps, false);
  nav(4, kTexBtnVrSettings, 0.765f, VrMenuSection::kVrSettings, false);
  buttons_.push_back({7, kTexHomeBanner, {0.0f, 0.30f, baseZ}, 0.0f, 1.70f, 0.46f, false, false,
                      VrSystemAction::kNone, VrMenuSection::kHome, false, false});
  bar(5, kTexBtnRecenter, 3, VrSystemAction::kRecenterHead, VrMenuSection::kHome, false);
  bar(6, kTexBtnScanQr, 4, VrSystemAction::kScanCardboardQr, VrMenuSection::kHome, false);
  bar(10, kTexActionLeft, 0, VrSystemAction::kIpdDecrease, VrMenuSection::kVrSettings, false);
  bar(11, kTexActionRight, 1, VrSystemAction::kIpdIncrease, VrMenuSection::kVrSettings, false);
  bar(12, kTexActionScaleMinus, 2, VrSystemAction::kScaleDecrease, VrMenuSection::kVrSettings, false);
  bar(13, kTexActionScalePlus, 3, VrSystemAction::kScaleIncrease, VrMenuSection::kVrSettings, false);
  bar(14, kTexActionReset, 4, VrSystemAction::kResetCalibration, VrMenuSection::kVrSettings, false);
  tile(15, kTexHeader, 0, VrMenuSection::kGames, true);
  tile(18, kTexAppGoogle, 0, VrMenuSection::kApps, false);
  buttons_.back().app_cmd = 1;
  tile(19, kTexAppYoutube, 1, VrMenuSection::kApps, false);
  buttons_.back().app_cmd = 2;
  tile(17, kTexChessBar, 1, VrMenuSection::kGames, false);
  buttons_.back().chess_cmd = 40;
  tile(26, kTexMonoTile, 2, VrMenuSection::kGames, false);
  buttons_.back().app_cmd = 3;
  auto opt = [&](int id, TextureSlot slot, float x, int row, int cmd, bool sel) {
    buttons_.push_back({id, slot, {x, 0.50f - 0.185f * row, baseZ}, 0.0f, 0.36f, barH, false, sel,
                        VrSystemAction::kNone, VrMenuSection::kChessSetup, false, false, cmd});
  };
  opt(20, kTexCsWhite, barX - 0.40f, 0, 1, true);
  opt(21, kTexCsBlack, barX, 0, 2, false);
  opt(22, kTexCsRandom, barX + 0.40f, 0, 3, false);
  opt(23, kTexCsEasy, barX - 0.40f, 1, 11, false);
  opt(24, kTexCsMedium, barX, 1, 12, true);
  opt(25, kTexCsHard, barX + 0.40f, 1, 13, false);
  buttons_.push_back({26, kTexCsPlay, {barX, 0.50f - 0.185f * 2, baseZ}, 0.0f, barW, barH, false, false,
                      VrSystemAction::kNone, VrMenuSection::kChessSetup, false, false, 20});
  UpdateWingButtonVisibility();
}

void VrHomeRoomScene::UpdateWingButtonVisibility() {
  for (auto& btn : buttons_) {
    if (btn.changes_section) {
      btn.selected = (btn.target_section == (active_section_ == VrMenuSection::kChessSetup ? VrMenuSection::kGames : active_section_));
    } else {
      btn.visible = (btn.target_section == active_section_);
    }
  }
}

Vec3 VrHomeRoomScene::MenuToWorld(float lx, float ly, float lz) const {
  const float s = menu_scale_ * kMenuBase;
  const float cs = std::cos(menu_yaw_);
  const float sn = std::sin(menu_yaw_);
  return Vec3(menu_pos_.x + (cs * lx + sn * lz) * s, menu_pos_.y + ly * s,
              menu_pos_.z + (-sn * lx + cs * lz) * s);
}

void VrHomeRoomScene::SetMenuScale(float scale) {
  menu_scale_ = std::clamp(scale, 0.75f, 1.35f);
}

void VrHomeRoomScene::NavigateBackToHome() {
  if (web_active_) CloseWeb();
  if (mono_active_) ExitMono();
  game_active_ = false;
  game_over_timer_ = 0.0f;
  active_section_ = VrMenuSection::kHome;
  UpdateWingButtonVisibility();
}

void VrHomeRoomScene::StartGame() {
  game_active_ = true;
  game_over_timer_ = 0.0f;
  game_score_ = 0;
  game_time_left_ = 45.0f;
  game_spawn_timer_ = 0.5f;
  for (auto& t : game_targets_) t.alive = false;
}

VrSystemAction VrHomeRoomScene::UpdateGame(
    float dt, const Vec3& head_forward, const GazeRay& ray, bool shoot) {
  hovered_button_id_ = -1;
  hover_dwell_seconds_ = 0.0f;
  reticle_distance_ = 2.45f;
  game_flash_ = std::max(0.0f, game_flash_ - dt);

  if (!game_active_) {  // pantalla de resultado
    game_over_timer_ -= dt;
    if (game_over_timer_ <= 0.0f) game_over_timer_ = 0.0f;
    return VrSystemAction::kNone;
  }

  game_time_left_ -= dt;
  if (game_time_left_ <= 0.0f) {
    game_time_left_ = 0.0f;
    game_active_ = false;
    game_over_timer_ = 6.0f;
    return VrSystemAction::kNone;
  }

  auto rand01 = [&]() {
    game_rng_ = game_rng_ * 1664525u + 1013904223u;
    return static_cast<float>(game_rng_ >> 8) / 16777216.0f;
  };

  game_spawn_timer_ -= dt;
  if (game_spawn_timer_ <= 0.0f) {
    game_spawn_timer_ = 0.9f;
    for (auto& t : game_targets_) {
      if (!t.alive) {
        float yaw = std::atan2(head_forward.x, -head_forward.z) + (rand01() - 0.5f) * 1.6f;
        float radius = 2.2f + rand01() * 1.0f;
        t.pos = Vec3(std::sin(yaw) * radius, -0.3f + rand01() * 1.0f, -std::cos(yaw) * radius);
        t.age = 0.0f;
        t.pop = -1.0f;
        t.alive = true;
        break;
      }
    }
  }

  for (auto& t : game_targets_) {
    if (!t.alive) continue;
    t.age += dt;
    if (t.pop >= 0.0f) {
      t.pop += dt;
      if (t.pop > 0.25f) t.alive = false;
    } else if (t.age > 4.0f) {
      t.alive = false;
    }
  }

  if (shoot) game_flash_ = 0.12f;

  // Apuntar y disparar: el blanco más cercano que cruza el rayo de la mano
  int best = -1;
  float best_dist = 999.0f;
  for (int i = 0; i < kGameTargetCount; ++i) {
    const auto& t = game_targets_[i];
    if (!t.alive || t.pop >= 0.0f) continue;
    Vec3 to_t = t.pos - ray.origin;
    float proj = Vec3::Dot(to_t, ray.direction);
    if (proj < 0.2f || proj >= best_dist) continue;
    Vec3 closest = ray.origin + ray.direction * proj;
    if ((closest - t.pos).Length() < 0.45f) {
      best = i;
      best_dist = proj;
    }
  }
  if (best >= 0) {
    hovered_button_id_ = 999;
    reticle_distance_ = std::max(0.6f, best_dist - 0.06f);
    if (shoot) {
      game_targets_[best].pop = 0.0f;
      ++game_score_;
    }
  }
  return VrSystemAction::kNone;
}

VrSystemAction VrHomeRoomScene::Update(
    float dt_seconds,
    const GazeRay& head_gaze_ray,
    bool trigger_pressed) {
  (void)head_gaze_ray;
  elapsed_seconds_ += dt_seconds;

  // Puntero de la mano: rayo desde el ojo que pasa por la punta del índice (sin mano no hay puntero)
  GazeRay gaze_ray{};
  gaze_ray.direction = Vec3(0.0f, 0.0f, 0.0f);
  bool pinch_click = false;
  bool hand_ok = false;
  Vec3 hand_tip_w, hand_pinch_w, hand_eye_o, tip_dir_w, pinch_dir_w;
  hand_ray_active_ = false;
  {
    std::vector<float> hp;
    {
      std::lock_guard<std::mutex> lock(hand_mutex_);
      hp = hand_landmarks_;
    }
    Vec3 tip;
    Vec3 dir_head;
    Vec3 side_head;
    Vec3 thumb_head;
    float pinch_ratio = 1.0f;
    if (ComputeHandPointing(hp, &tip, &dir_head, &side_head, &pinch_ratio, &thumb_head)) {
      const Mat4& hv = head_view_;
      auto to_world_dir = [&](const Vec3& v) {
        return Vec3(hv.m[0] * v.x + hv.m[1] * v.y + hv.m[2] * v.z,
                    hv.m[4] * v.x + hv.m[5] * v.y + hv.m[6] * v.z,
                    hv.m[8] * v.x + hv.m[9] * v.y + hv.m[10] * v.z);
      };
      GazeRay head_ray = ExtractGazeRayFromHeadView(hv);
      if (!ray_valid_) {
        live_dir_head_ = dir_head;
        hist_count_ = 0;
        ray_frozen_ = false;
      } else {
        live_dir_head_ = (live_dir_head_ * 0.6f + dir_head * 0.4f).Normalized();
      }
      live_tip_head_ = tip;
      hist_head_ = (hist_head_ + 1) % kHistSize;
      hist_tip_[hist_head_] = live_tip_head_;
      hist_dir_[hist_head_] = live_dir_head_;
      hist_time_[hist_head_] = elapsed_seconds_;
      if (hist_count_ < kHistSize) ++hist_count_;

      if (ray_frozen_) {
        if (pinch_ratio > 0.7f) ray_frozen_ = false;
      } else if (ray_valid_ && pinch_ratio < 0.6f) {
        int pick = hist_head_;
        for (int k = 0; k < hist_count_; ++k) {
          int idx = (hist_head_ - k + kHistSize) % kHistSize;
          if (elapsed_seconds_ - hist_time_[idx] > 0.25f) break;
          pick = idx;
        }
        ray_tip_head_ = hist_tip_[pick];
        ray_dir_head_ = hist_dir_[pick];
        ray_frozen_ = true;
      }
      if (!ray_frozen_) {
        ray_tip_head_ = live_tip_head_;
        ray_dir_head_ = live_dir_head_;
        Vec3 s = side_head - ray_dir_head_ * Vec3::Dot(side_head, ray_dir_head_);
        if (s.Length() > 1e-4f) {
          Vec3 u = s.Normalized();
          if (Vec3::Dot(u, gun_up_head_) < 0.0f) u = u * -1.0f;
          gun_up_head_ = (gun_up_head_ * 0.4f + u * 0.6f).Normalized();
        }
      }
      ray_valid_ = true;
      gaze_ray.origin = head_ray.origin + to_world_dir(ray_tip_head_);
      gaze_ray.direction = to_world_dir(ray_dir_head_).Normalized();
      hand_ray_active_ = true;
      {
        // Dedo y pulgar para tocar y agarrar: la direccion sale de lo que se VE en pantalla
        const float* lm = hp.data();
        auto vis = [&](int j) {
          return Vec3((lm[j * 3 + 0] - 0.5f) * 1.25f * kHandViewScale,
                      (0.5f - lm[j * 3 + 1]) * 0.9f * kHandViewScale, -1.2f);
        };
        Vec3 tv = camera_texture_ready_ ? vis(8) : tip;
        Vec3 pv = camera_texture_ready_ ? vis(4) : thumb_head;
        if (!touch_valid_) {
          tip_s_head_ = tip; thumb_s_head_ = thumb_head; tipvis_s_ = tv; thumbvis_s_ = pv;
        } else {
          tip_s_head_ = tip_s_head_ * 0.2f + tip * 0.8f;
          thumb_s_head_ = thumb_s_head_ * 0.2f + thumb_head * 0.8f;
          tipvis_s_ = tipvis_s_ * 0.2f + tv * 0.8f;
          thumbvis_s_ = thumbvis_s_ * 0.2f + pv * 0.8f;
        }
        touch_valid_ = true;
        hand_ok = true;
        hand_eye_o = head_ray.origin;
        hand_tip_w = head_ray.origin + to_world_dir(tip_s_head_);
        hand_pinch_w = head_ray.origin + to_world_dir((tip_s_head_ + thumb_s_head_) * 0.5f);
        tip_dir_w = to_world_dir(tipvis_s_).Normalized();
        pinch_dir_w = to_world_dir((tipvis_s_ + thumbvis_s_) * 0.5f).Normalized();
      }
      bool pinched = hand_pinched_ ? (pinch_ratio < 0.6f) : (pinch_ratio < 0.35f);
      pinch_click = pinched && !hand_pinched_;
      hand_pinched_ = pinched;
    } else {
      touch_valid_ = false;
      hand_pinched_ = false;
      ray_valid_ = false;
      ray_frozen_ = false;
    }
  }
  last_gaze_ray_ = gaze_ray;

  if (game_active_ || game_over_timer_ > 0.0f) {
    grabbing_ = false;
    return UpdateGame(dt_seconds, head_gaze_ray.direction, gaze_ray, pinch_click || trigger_pressed);
  }

  if (mono_active_) {
    grabbing_ = false;
    return UpdateMono(dt_seconds, hand_ok, hand_eye_o, tip_dir_w, hand_tip_w);
  }
  if (web_active_) {
    grabbing_ = false;
    return UpdateWeb(dt_seconds, hand_ok, hand_eye_o, tip_dir_w, hand_tip_w);
  }
  if (chess_active_) {
    grabbing_ = false;
    return UpdateChess(dt_seconds, hand_ok, hand_eye_o, pinch_dir_w, hand_tip_w);
  }
  // ---- Menú táctil: panel móvil en el espacio, se toca con la punta del índice ----
  const GazeRay head_ray_m = ExtractGazeRayFromHeadView(head_view_);
  if (!menu_placed_) {
    Vec3 f(head_ray_m.direction.x, 0.0f, head_ray_m.direction.z);
    f = (f.Length() < 0.2f) ? Vec3(0.0f, 0.0f, -1.0f) : f.Normalized();
    menu_pos_ = Vec3(head_ray_m.origin.x + f.x * 0.55f, head_ray_m.origin.y - 0.02f,
                     head_ray_m.origin.z + f.z * 0.55f);
    menu_yaw_ = std::atan2(-f.x, -f.z);
    menu_placed_ = true;
    grabbing_ = false;
    touching_ = true;
  }
  touch_cooldown_ = std::max(0.0f, touch_cooldown_ - dt_seconds);
  bool touch_click = false;
  if (grabbing_) {
    if (!hand_ok || !hand_pinched_) {
      grabbing_ = false;
      touching_ = true;
    } else {
      Vec3 np = menu_pos_ * 0.45f + (hand_pinch_w + grab_offset_) * 0.55f;
      Vec3 dv = np - head_ray_m.origin;
      if (dv.Length() > 0.05f) np = head_ray_m.origin + dv.Normalized() * grab_dist_;
      menu_pos_ = np;
      menu_yaw_ = std::atan2(head_ray_m.origin.x - menu_pos_.x, head_ray_m.origin.z - menu_pos_.z);
    }
  }
  const Vec3 mn(std::sin(menu_yaw_), 0.0f, std::cos(menu_yaw_));
  const Vec3 mr(std::cos(menu_yaw_), 0.0f, -std::sin(menu_yaw_));
  const Vec3 mup(0.0f, 1.0f, 0.0f);
  const float ms = menu_scale_ * kMenuBase;
  if (!grabbing_ && hand_ok && pinch_click) {
    GazeRay pr;
    pr.origin = hand_eye_o;
    pr.direction = pinch_dir_w;
    float dd = 0.0f;
    if (std::fabs(Vec3::Dot(hand_pinch_w - menu_pos_, mn)) < 0.30f &&
        IntersectRayQuad(pr, MenuToWorld(0.0f, -0.78f, 0.0f), mr, mup, 0.35f * ms, 0.12f * ms, &dd)) {
      grabbing_ = true;
      grab_offset_ = menu_pos_ - hand_pinch_w;
      grab_dist_ = (menu_pos_ - head_ray_m.origin).Length();
    }
  }
  GazeRay menu_ray{};
  menu_ray.direction = Vec3(0.0f, 0.0f, 0.0f);
  if (!hand_ok) {
    touching_ = true;
  } else if (!grabbing_) {
    const float depth = Vec3::Dot(hand_tip_w - menu_pos_, mn);
    if (depth > -0.25f && depth < 0.30f) {
      menu_ray.origin = hand_eye_o;
      menu_ray.direction = tip_dir_w;
    }
    if (touching_) {
      if (depth > 0.11f) touching_ = false;
    } else if (depth <= 0.06f && depth > -0.25f && touch_cooldown_ <= 0.0f) {
      touching_ = true;
      touch_click = true;
    }
  }

  int32_t hit_id = -1;
  float nearest_dist = 999.0f;
  FloatingButton3D* hit_button = nullptr;
  for (auto& btn : buttons_) {
    if (!btn.visible) continue;
    float dist = 0.0f;
    if (IntersectRayQuad(menu_ray, MenuToWorld(btn.base_position.x, btn.base_position.y, 0.0f), mr, mup,
                         btn.width * ms * 0.55f, btn.height * ms * 0.55f, &dist)) {
      if (dist < nearest_dist) {
        nearest_dist = dist;
        hit_id = btn.id;
        hit_button = &btn;
      }
    }
  }

  // Comprobar si también apunta al objetivo 3D interactivo de prueba en la habitación
  bool hit_target_orb = false;
  if (target_demo_active_) {
    Vec3 to_orb = target_orb_pos_ - menu_ray.origin;
    float proj = Vec3::Dot(to_orb, menu_ray.direction);
    if (proj > 0.2f && proj < nearest_dist) {
      Vec3 closest = menu_ray.origin + menu_ray.direction * proj;
      if ((closest - target_orb_pos_).Length() < 0.34f) {
        hit_target_orb = true;
        nearest_dist = proj;
        hit_id = 999;
        hit_button = nullptr;
      }
    }
  }

  if (hit_id != -1) {
    reticle_distance_ = std::max(0.6f, nearest_dist - 0.06f);
    if (hit_id == hovered_button_id_) {
      if (!dwell_consumed_) {
        hover_dwell_seconds_ += dt_seconds;
      }
    } else {
      hovered_button_id_ = hit_id;
      hover_dwell_seconds_ = 0.0f;
      dwell_consumed_ = false;
    }
  } else {
    hovered_button_id_ = -1;
    hover_dwell_seconds_ = 0.0f;
    dwell_consumed_ = false;
    reticle_distance_ = 2.45f;
  }

  if (hit_button != nullptr && hit_button->changes_section && hit_button->id <= 4 &&
      hit_button->target_section != active_section_ && hover_dwell_seconds_ >= 0.2f) {
    active_section_ = hit_button->target_section;
    UpdateWingButtonVisibility();
    touching_ = true;
  }

  const bool activated =
      (hit_id != -1) &&
      (trigger_pressed || touch_click || (!dwell_consumed_ && hover_dwell_seconds_ >= kDwellSelectSeconds));

  if (!activated) {
    return VrSystemAction::kNone;
  }

  dwell_consumed_ = true;
  hover_dwell_seconds_ = 0.0f;
  touch_cooldown_ = 0.4f;

  // Interacción con el orbe 3D de prueba espacial (salta a otra dirección 360° de la habitación)
  if (hit_target_orb) {
    target_orb_angle_step_ = (target_orb_angle_step_ + 1) % 6;
    float angle = target_orb_angle_step_ * (kPi / 3.0f) + 0.5f;
    float radius = 3.0f;
    target_orb_pos_ = {
        std::sin(angle) * radius,
        0.1f + 0.55f * std::sin(angle * 2.0f),
        -std::cos(angle) * radius};
    return VrSystemAction::kNone;
  }

  if (hit_button != nullptr) {
    if (hit_button->app_cmd != 0) {
      HandleAppCommand(hit_button->app_cmd);
      return VrSystemAction::kNone;
    }
    if (hit_button->chess_cmd != 0) {
      HandleChessCommand(hit_button->chess_cmd);
      return VrSystemAction::kNone;
    }
    if (hit_button->toggles_target_demo) {
      StartGame();
      return VrSystemAction::kSectionChanged;
    }
    if (hit_button->changes_section) {
      active_section_ = hit_button->target_section;
      UpdateWingButtonVisibility();
      return VrSystemAction::kSectionChanged;
    }
    if (hit_button->system_action == VrSystemAction::kRecenterHead) menu_placed_ = false;
    return hit_button->system_action;
  }

  return VrSystemAction::kNone;
}

// ================= Ajedrez =================
void VrHomeRoomScene::HandleChessCommand(int cmd) {
  auto sel = [&](int lo, int hi, int chosen) {
    for (auto& bt : buttons_)
      if (bt.chess_cmd >= lo && bt.chess_cmd <= hi) bt.selected = (bt.chess_cmd == chosen);
  };
  if (cmd >= 1 && cmd <= 3) { chess_color_choice_ = cmd - 1; sel(1, 3, cmd); }
  else if (cmd >= 11 && cmd <= 13) { chess_level_ = cmd - 11; sel(11, 13, cmd); }
  else if (cmd == 20) StartChess();
  else if (cmd == 40) { active_section_ = VrMenuSection::kChessSetup; UpdateWingButtonVisibility(); }
}

void VrHomeRoomScene::ChessStopBot() {
  chess_cancel_.store(true);
  if (chess_thread_.joinable()) chess_thread_.join();
  chess_bot_state_.store(0);
  chess_cancel_.store(false);
}

void VrHomeRoomScene::ChessStartBot() {
  ChessStopBot();
  chess_bot_state_.store(1);
  const chess::State st = chess_state_;
  const int level = chess_level_;
  chess_thread_ = std::thread([this, st, level]() {
    chess::Move mv;
    if (chess::ChooseMove(st, level, &chess_cancel_, &mv)) {
      chess_bot_move_ = mv;
      chess_bot_state_.store(2);
    } else {
      chess_bot_state_.store(0);
    }
  });
}

void VrHomeRoomScene::StartChess() {
  ChessStopBot();
  chess_player_white_ = (chess_color_choice_ == 0) || (chess_color_choice_ == 2 && (std::rand() & 1));
  chess::SetStart(&chess_state_);
  chess_status_ = chess::kOngoing;
  chess_in_check_ = false;
  chess_selected_ = -1;
  chess_last_from_ = chess_last_to_ = chess_anim_from_ = chess_anim_to_ = -1;
  chess_anim_t_ = 1.0f;
  const GazeRay hr = ExtractGazeRayFromHeadView(head_view_);
  Vec3 f(hr.direction.x, 0.0f, hr.direction.z);
  f = (f.Length() < 0.2f) ? Vec3(0.0f, 0.0f, -1.0f) : f.Normalized();
  menu_yaw_ = std::atan2(-f.x, -f.z);
  const float tilt = 0.61f;  // ~35 grados hacia el jugador
  cb_right_ = Vec3(std::cos(menu_yaw_), 0.0f, -std::sin(menu_yaw_));
  cb_far_ = (f * std::cos(tilt) + Vec3(0.0f, std::sin(tilt), 0.0f)).Normalized();
  cb_up_ = Vec3::Cross(cb_right_, cb_far_).Normalized();
  cb_pos_ = Vec3(hr.origin.x + f.x * 0.66f, hr.origin.y - 0.12f, hr.origin.z + f.z * 0.66f);
  chess_hover_ = -1;
  hover_dwell_seconds_ = 0.0f;
  dwell_consumed_ = true;
  ch_touching_ = true;
  chess_prev_pinch_ = false;
  chess_dragging_ = false;
  chess_active_ = true;
  if (!chess_player_white_) ChessStartBot();
}

void VrHomeRoomScene::ExitChess() {
  ChessStopBot();
  chess_active_ = false;
  active_section_ = VrMenuSection::kChessSetup;
  UpdateWingButtonVisibility();
  menu_placed_ = false;
}

void VrHomeRoomScene::ChessPlay(const chess::Move& m) {
  chess_anim_from_ = m.from;
  chess_anim_to_ = m.to;
  chess_anim_t_ = 0.0f;
  chess_last_from_ = m.from;
  chess_last_to_ = m.to;
  chess_selected_ = -1;
  chess::Apply(chess_state_, m);
  chess_status_ = chess::GetStatus(chess_state_);
  chess_in_check_ = chess::InCheck(chess_state_, chess_state_.side);
  const int bot_side = chess_player_white_ ? 1 : 0;
  if (chess_status_ == chess::kOngoing && chess_state_.side == bot_side) ChessStartBot();
}

void VrHomeRoomScene::ChessSquareActivated(int sq) {
  if (chess_status_ != chess::kOngoing || chess_bot_state_.load() != 0 || chess_anim_t_ < 1.0f) return;
  const int my_side = chess_player_white_ ? 0 : 1;
  if (chess_state_.side != my_side) return;
  const int p = chess_state_.sq[sq];
  if (p && ((p >> 3) & 1) == my_side) {
    chess_selected_ = (chess_selected_ == sq) ? -1 : sq;
    return;
  }
  if (chess_selected_ >= 0) {
    chess::MoveList l;
    chess::GenLegal(chess_state_, &l);
    for (int i = 0; i < l.n; ++i) {
      if (l.m[i].from == chess_selected_ && l.m[i].to == sq && (l.m[i].promo == 0 || l.m[i].promo == chess::kQueen)) {
        ChessPlay(l.m[i]);
        return;
      }
    }
  }
  chess_selected_ = -1;
}

bool VrHomeRoomScene::ChessPlaneHit(const Vec3& o, const Vec3& d, float h, Vec3* hit, int* sq) const {
  const float den = Vec3::Dot(d, cb_up_);
  if (std::fabs(den) < 1e-4f) return false;
  const float t = Vec3::Dot(cb_pos_ + cb_up_ * h - o, cb_up_) / den;
  if (t <= 0.05f) return false;
  const Vec3 p = o + d * t;
  if (hit) *hit = p;
  if (sq) {
    *sq = -1;
    const Vec3 q = p - cb_pos_;
    const float u = Vec3::Dot(q, cb_right_) / cb_sq_;
    const float v = Vec3::Dot(q, cb_far_) / cb_sq_;
    if (std::fabs(u) < 4.0f && std::fabs(v) < 4.0f) {
      const int vf = static_cast<int>(std::floor(u + 4.0f));
      const int vr = static_cast<int>(std::floor(v + 4.0f));
      *sq = (chess_player_white_ ? vr : 7 - vr) * 8 + (chess_player_white_ ? vf : 7 - vf);
    }
  }
  return true;
}

// Pieza cuyo cuerpo (segmento vertical) pasa mas cerca del rayo
int VrHomeRoomScene::ChessPickPiece(const Vec3& o, const Vec3& d, float max_dist) const {
  const float s = cb_sq_;
  int best = -1;
  float bd = max_dist * s;
  for (int sq = 0; sq < 64; ++sq) {
    if (!chess_state_.sq[sq]) continue;
    const int f = sq & 7, r = sq >> 3;
    const float lx = ((chess_player_white_ ? f : 7 - f) - 3.5f) * s;
    const float lz = ((chess_player_white_ ? r : 7 - r) - 3.5f) * s;
    const Vec3 A = cb_pos_ + cb_right_ * lx + cb_far_ * lz;
    const Vec3 v = cb_up_ * (1.1f * s);
    const Vec3 w0 = o - A;
    const float b = Vec3::Dot(d, v), c = Vec3::Dot(v, v), dd = Vec3::Dot(d, w0), e = Vec3::Dot(v, w0);
    const float den = c - b * b;
    float tc = (std::fabs(den) > 1e-9f) ? (e - b * dd) / den : 0.0f;
    tc = std::clamp(tc, 0.0f, 1.0f);
    const float sc = std::max(0.0f, b * tc - dd);
    const float dist = (o + d * sc - (A + v * tc)).Length();
    if (dist < bd) { bd = dist; best = sq; }
  }
  return best;
}

bool VrHomeRoomScene::ChessFindMove(int from, int to, chess::Move* out) const {
  chess::MoveList l;
  chess::GenLegal(chess_state_, &l);
  for (int i = 0; i < l.n; ++i) {
    if (l.m[i].from == from && l.m[i].to == to && (l.m[i].promo == 0 || l.m[i].promo == chess::kQueen)) {
      if (out) *out = l.m[i];
      return true;
    }
  }
  return false;
}

int VrHomeRoomScene::ChessPick(const Vec3& o, const Vec3& d) const {
  int sq = ChessPickPiece(o, d, 0.22f);
  if (sq >= 0) return sq;
  int ps = -1;
  ChessPlaneHit(o, d, 0.004f, nullptr, &ps);
  if (chess_selected_ >= 0 && ps >= 0 && ChessFindMove(chess_selected_, ps, nullptr)) return ps;
  sq = ChessPickPiece(o, d, 0.40f);
  return sq >= 0 ? sq : ps;
}

Vec3 VrHomeRoomScene::ChessBannerPos() const {
  return cb_pos_ + cb_far_ * (4.35f * cb_sq_) + Vec3(0.0f, 0.08f, 0.0f);
}
Vec3 VrHomeRoomScene::ChessExitPos() const { return ChessBannerPos() + cb_right_ * 0.26f; }

VrSystemAction VrHomeRoomScene::UpdateChess(float dt, bool hand_ok, const Vec3& eye_o,
                                            const Vec3& pin_dir, const Vec3& tip_w) {
  (void)tip_w;
  chess_anim_t_ = std::min(1.0f, chess_anim_t_ + dt / 0.28f);
  if (chess_bot_state_.load() == 2 && chess_anim_t_ >= 1.0f) {
    if (chess_thread_.joinable()) chess_thread_.join();
    chess_bot_state_.store(0);
    ChessPlay(chess_bot_move_);
  }
  const bool pinched = hand_ok && hand_pinched_;
  const bool rising = pinched && !chess_prev_pinch_;
  const bool falling = !pinched && chess_prev_pinch_;
  chess_prev_pinch_ = pinched;
  const bool my_turn = chess_status_ == chess::kOngoing && chess_bot_state_.load() == 0 &&
                       chess_anim_t_ >= 1.0f && chess_state_.side == (chess_player_white_ ? 0 : 1);
  int hover = -1;
  if (hand_ok) {
    hover = ChessPick(eye_o, pin_dir);
    GazeRay r;
    r.origin = eye_o;
    r.direction = pin_dir;
    float dist = 0.0f;
    const Vec3 mr(std::cos(menu_yaw_), 0.0f, -std::sin(menu_yaw_));
    if (IntersectRayQuad(r, ChessExitPos(), mr, Vec3(0.0f, 1.0f, 0.0f), 0.5f * 0.15f * 1.2f, 0.5f * 0.054f * 1.6f, &dist)) hover = 100;
  }
  if (rising) {
    if (hover == 100) {
      ExitChess();
      return VrSystemAction::kSectionChanged;
    }
    chess::Move m;
    if (my_turn && hover >= 0 && hover < 64) {
      const int p = chess_state_.sq[hover];
      if (chess_selected_ >= 0 && ChessFindMove(chess_selected_, hover, &m)) {
        ChessPlay(m);
      } else if (p && ((p >> 3) & 1) == (chess_player_white_ ? 0 : 1)) {
        chess_selected_ = hover;
        chess_dragging_ = true;
        chess_drag_sq_ = hover;
        ChessPlaneHit(eye_o, pin_dir, 0.03f, &chess_drag_pos_, &chess_drag_sq_);
      } else {
        chess_selected_ = -1;
      }
    }
  }
  if (chess_dragging_ && pinched) {
    ChessPlaneHit(eye_o, pin_dir, 0.03f, &chess_drag_pos_, &chess_drag_sq_);
    hover = chess_drag_sq_;
  }
  if (falling && chess_dragging_) {
    chess_dragging_ = false;
    chess::Move m;
    const int t = chess_drag_sq_;
    if (my_turn && chess_selected_ >= 0 && t >= 0 && t != chess_selected_ && ChessFindMove(chess_selected_, t, &m)) ChessPlay(m);
    else if (t != chess_selected_) chess_selected_ = -1;
  }
  if (!hand_ok || !pinched) chess_dragging_ = false;
  if (hover == 100) {
    if (chess_hover_ == 100) {
      if (!dwell_consumed_) hover_dwell_seconds_ += dt;
    } else {
      hover_dwell_seconds_ = 0.0f;
      dwell_consumed_ = false;
    }
    if (!dwell_consumed_ && hover_dwell_seconds_ >= 0.6f) {
      ExitChess();
      return VrSystemAction::kSectionChanged;
    }
  } else {
    hover_dwell_seconds_ = 0.6f;
  }
  chess_hover_ = hover;
  BuildChessMesh();
  return VrSystemAction::kNone;
}

void VrHomeRoomScene::BuildChessMesh() {
  std::vector<ColorVertex>& V = chess_mesh_;
  V.clear();
  V.reserve(40000);
  const float s = cb_sq_;
  auto W = [&](float lx, float ly, float lz) { return cb_pos_ + cb_right_ * lx + cb_up_ * ly + cb_far_ * lz; };
  auto tri = [&](const Vec3& a, const Vec3& b, const Vec3& c, float r, float g, float bl, float sh) {
    V.push_back({a.x, a.y, a.z, r * sh, g * sh, bl * sh, 1.0f});
    V.push_back({b.x, b.y, b.z, r * sh, g * sh, bl * sh, 1.0f});
    V.push_back({c.x, c.y, c.z, r * sh, g * sh, bl * sh, 1.0f});
  };
  auto quad = [&](const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float r, float g, float bl, float sh) {
    tri(a, b, c, r, g, bl, sh);
    tri(a, c, d, r, g, bl, sh);
  };
  const bool white = chess_player_white_;
  auto center = [&](int sq, float* lx, float* lz) {
    int f = sq & 7, r = sq >> 3;
    *lx = ((white ? f : 7 - f) - 3.5f) * s;
    *lz = ((white ? r : 7 - r) - 3.5f) * s;
  };
  // marco de madera
  {
    const float h = 4.35f * s, t = -0.014f;
    quad(W(-h, -0.001f, -h), W(h, -0.001f, -h), W(h, -0.001f, h), W(-h, -0.001f, h), 0.20f, 0.11f, 0.06f, 1.0f);
    quad(W(-h, t, -h), W(h, t, -h), W(h, 0, -h), W(-h, 0, -h), 0.20f, 0.11f, 0.06f, 0.7f);
    quad(W(-h, t, h), W(h, t, h), W(h, 0, h), W(-h, 0, h), 0.20f, 0.11f, 0.06f, 0.7f);
    quad(W(-h, t, -h), W(-h, t, h), W(-h, 0, h), W(-h, 0, -h), 0.20f, 0.11f, 0.06f, 0.8f);
    quad(W(h, t, -h), W(h, t, h), W(h, 0, h), W(h, 0, -h), 0.20f, 0.11f, 0.06f, 0.8f);
  }
  for (int sq = 0; sq < 64; ++sq) {
    float lx, lz;
    center(sq, &lx, &lz);
    const bool dark = (((sq & 7) + (sq >> 3)) % 2) == 0;
    const float h = s * 0.5f;
    if (dark) quad(W(lx - h, 0, lz - h), W(lx + h, 0, lz - h), W(lx + h, 0, lz + h), W(lx - h, 0, lz + h), 0.42f, 0.27f, 0.16f, 1.0f);
    else quad(W(lx - h, 0, lz - h), W(lx + h, 0, lz - h), W(lx + h, 0, lz + h), W(lx - h, 0, lz + h), 0.86f, 0.73f, 0.53f, 1.0f);
  }
  auto hl = [&](int sq, float frac, float y, float r, float g, float bl) {
    if (sq < 0 || sq > 63) return;
    float lx, lz;
    center(sq, &lx, &lz);
    const float h = s * 0.5f * frac;
    quad(W(lx - h, y, lz - h), W(lx + h, y, lz - h), W(lx + h, y, lz + h), W(lx - h, y, lz + h), r, g, bl, 1.0f);
  };
  auto disc = [&](int sq, float r0, float r1, float y, float r, float g, float bl) {
    float lx, lz;
    center(sq, &lx, &lz);
    const int n = 20;
    for (int k = 0; k < n; ++k) {
      const float a0 = 6.2831853f * k / n, a1 = 6.2831853f * (k + 1) / n;
      const Vec3 p0 = W(lx + std::cos(a0) * r1 * s, y, lz + std::sin(a0) * r1 * s);
      const Vec3 p1 = W(lx + std::cos(a1) * r1 * s, y, lz + std::sin(a1) * r1 * s);
      if (r0 <= 0.0f) {
        tri(W(lx, y, lz), p0, p1, r, g, bl, 1.0f);
      } else {
        const Vec3 q0 = W(lx + std::cos(a0) * r0 * s, y, lz + std::sin(a0) * r0 * s);
        const Vec3 q1 = W(lx + std::cos(a1) * r0 * s, y, lz + std::sin(a1) * r0 * s);
        quad(q0, p0, p1, q1, r, g, bl, 1.0f);
      }
    }
  };
  hl(chess_last_from_, 1.0f, 0.003f, 0.75f, 0.70f, 0.25f);
  hl(chess_last_to_, 1.0f, 0.003f, 0.80f, 0.75f, 0.28f);
  if (chess_in_check_) hl(chess::FindKing(chess_state_, chess_state_.side), 1.0f, 0.0032f, 0.85f, 0.20f, 0.20f);
  if (chess_selected_ >= 0) {
    hl(chess_selected_, 1.0f, 0.0034f, 0.30f, 0.80f, 0.35f);
    chess::MoveList l;
    chess::GenLegal(chess_state_, &l);
    for (int i = 0; i < l.n; ++i) {
      if (l.m[i].from != chess_selected_ || (l.m[i].promo && l.m[i].promo != chess::kQueen)) continue;
      if (l.m[i].flags & chess::kFlagCapture) disc(l.m[i].to, 0.40f, 0.50f, 0.006f, 0.95f, 0.25f, 0.20f);
      else disc(l.m[i].to, 0.0f, 0.20f, 0.006f, 0.20f, 0.85f, 1.0f);
    }
  }
  if (chess_hover_ >= 0 && chess_hover_ < 64) {
    hl(chess_hover_, 0.35f + 0.65f * std::clamp(hover_dwell_seconds_ / 0.6f, 0.0f, 1.0f), 0.005f, 0.25f, 0.85f, 1.0f);
  }
  // piezas
  const Vec3 L = Vec3(0.35f, 0.85f, 0.4f).Normalized();
  for (int sq = 0; sq < 64; ++sq) {
    const int p = chess_state_.sq[sq];
    if (!p) continue;
    const int type = p & 7;
    const bool black = ((p >> 3) & 1) != 0;
    float lx, lz, ly = 0.0f;
    center(sq, &lx, &lz);
    if (sq == chess_anim_to_ && chess_anim_t_ < 1.0f && chess_anim_from_ >= 0) {
      float fx, fz;
      center(chess_anim_from_, &fx, &fz);
      const float t = chess_anim_t_, e = t * t * (3.0f - 2.0f * t);
      lx = fx + (lx - fx) * e;
      lz = fz + (lz - fz) * e;
      ly = 0.9f * s * std::sin(3.14159265f * t);
    }
    if (sq == chess_selected_) ly += 0.28f * s;
    const float fs = ((!black) == white) ? 1.0f : -1.0f;
    const PMesh& m = PieceMesh(type);
    const float mc[3] = {black ? 0.17f : 0.93f, black ? 0.17f : 0.90f, black ? 0.21f : 0.80f};
    const float ac[3] = {black ? 0.10f : 0.88f, black ? 0.72f : 0.68f, black ? 0.82f : 0.15f};
    const float dc[3] = {black ? 0.55f : 0.45f, black ? 0.55f : 0.38f, black ? 0.62f : 0.30f};
    Vec3 base = cb_pos_ + cb_right_ * lx + cb_up_ * ly + cb_far_ * lz;
    if (chess_dragging_ && sq == chess_selected_) base = chess_drag_pos_;
    auto T = [&](const PV& v) { return base + cb_right_ * (fs * v.x * s) + cb_up_ * (v.y * s) + cb_far_ * (fs * v.z * s); };
    for (size_t i = 0; i + 2 < m.size(); i += 3) {
      const Vec3 a = T(m[i]), b = T(m[i + 1]), c = T(m[i + 2]);
      const Vec3 n = Vec3::Cross(b - a, c - a);
      const float nl = n.Length();
      float sh = 0.6f;
      if (nl > 1e-9f) sh = 0.45f + 0.55f * std::fabs(Vec3::Dot(n * (1.0f / nl), L));
      const float* col = m[i].tone == 0 ? mc : (m[i].tone == 1 ? ac : dc);
      tri(a, b, c, col[0], col[1], col[2], sh);
    }
  }
}

// ================= Juego del mono =================
void VrHomeRoomScene::StartMono() {
  if (mono_room_.empty()) {
    lobby::BuildLobby(mono_room_, mono_boxes_, &lobby::BuildLobbyExtras<ColorVertex>);
    lob_glass_.clear();
    lobby::BuildGlass(lob_glass_);
    cus_screen_.clear();
    lobby::CusQuad(cus_screen_);
    cus_hover_ = -1; cus_sent_.clear();
    lob_screen_.clear();
    lobby::ScreenQuad(lob_screen_);
    lob_page_ = 0; lob_hover_ = -1; lob_aim_key_ = -1; lob_msg_ = 0;
    lob_code_.clear(); lob_sent_.clear();
    for (float& pr : lob_press_) pr = 0.0f;
    monomodel::BuildMonkey(mono_monkey_);
    monomodel::BuildTorso(mono_torso_);
  }
  mono_half_ = 80.0f;  // los limites ahora son las cajas del lobby
  mono_ceil_ = 80.0f;
  for (auto& hs : mono_hand_) hs = MonoHandState();
  mono_body_init_ = false;
  PushWebEvent("hands:2");
  PushWebEvent("touch:1");
  touch_vis_.store(true);
  touch_btn_prev_ = 0;
  touch_recent_ = 0.0f;
  const GazeRay hr = ExtractGazeRayFromHeadView(head_view_);
  Vec3 f(hr.direction.x, 0.0f, hr.direction.z);
  f = (f.Length() < 0.2f) ? Vec3(0.0f, 0.0f, -1.0f) : f.Normalized();
  mono_yaw_ = std::atan2(-f.x, -f.z);
  mono_off_ = Vec3(-hr.origin.x, monomodel::kFloorY + 0.9f - hr.origin.y, 2.8f - hr.origin.z);  // aparece en la sala central
  mono_vel_ = Vec3();
  mono_grab_v_ = Vec3();
  mono_pos_ = Vec3(f.x * 1.9f, -0.25f, f.z * 1.9f);
  mono_exit_pos_ = Vec3(hr.origin.x + f.x * 0.70f, hr.origin.y + 0.40f, hr.origin.z + f.z * 0.70f);
  mono_touching_ = true;
  mono_prev_pinch_ = false;
  mono_cooldown_ = 0.6f;
  mono_hover_exit_ = false;
  hover_dwell_seconds_ = 0.0f;
  dwell_consumed_ = true;
  grabbing_ = false;
  mono_active_ = true;
}

void VrHomeRoomScene::ExitMono() {
  mono_active_ = false;
  PushWebEvent("hands:1");
  PushWebEvent("touch:0");
  active_section_ = VrMenuSection::kGames;
  UpdateWingButtonVisibility();
  menu_placed_ = false;
}

void VrHomeRoomScene::UpdateMonoBody(float dt) {
  using monomodel::V3;
  std::vector<float> hp;
  {
    std::lock_guard<std::mutex> lock(hand_mutex_);
    hp = hand_landmarks_;
  }
  const Mat4& hv = head_view_;
  auto to_world_dir = [&](const Vec3& v) {
    return Vec3(hv.m[0] * v.x + hv.m[1] * v.y + hv.m[2] * v.z,
                hv.m[4] * v.x + hv.m[5] * v.y + hv.m[6] * v.z,
                hv.m[8] * v.x + hv.m[9] * v.y + hv.m[10] * v.z);
  };
  const GazeRay hr = ExtractGazeRayFromHeadView(hv);
  const Vec3 head = hr.origin;
  // El cuerpo gira detras de la cabeza, con retraso suave
  Vec3 f(hr.direction.x, 0.0f, hr.direction.z);
  if (f.Length() > 0.35f) {
    f = f.Normalized();
    const float target = std::atan2(f.x, f.z);
    if (!mono_body_init_) {
      mono_body_yaw_ = target;
      mono_body_init_ = true;
    } else {
      float d = target - mono_body_yaw_;
      while (d > 3.14159265f) d -= 6.2831853f;
      while (d < -3.14159265f) d += 6.2831853f;
      mono_body_yaw_ += d * std::min(1.0f, dt * 2.5f);
    }
  }
  const float th = mono_body_yaw_;
  const float S = 1.2f;
  const float cth = std::cos(th), sth = std::sin(th);
  auto dirW = [&](float lx, float ly, float lz) { return Vec3(cth * lx + sth * lz, ly, -sth * lx + cth * lz); };
  const Vec3 origin(head.x - sth * 0.07f, head.y - 0.38f * S, head.z - cth * 0.07f);
  mono_torso_model_ = Mat4::Multiply(Mat4::Translation(origin.x, origin.y, origin.z),
                                     Mat4::Multiply(Mat4::RotationY(th), Mat4::Scale(S, S, S)));

  // Observaciones de las manos (el celular manda primero la mano mas a la derecha de la imagen)
  struct Obs { Vec3 wrist, y, x; float curl[5]; float sx; int flag; };
  Obs obs[2];
  int nh = 0;
  const bool has_flags = !hp.empty() && hp.size() % 64 == 0;
  const int nhands = static_cast<int>(hp.size() / (has_flags ? 64 : 63));
  const int avail = std::min<int>(2, nhands);
  for (int i = 0; i < avail; ++i) {
    Vec3 w, ya, xa;
    Obs& ob = obs[nh];
    if (!MonoHandPose(hp.data() + i * 63, &w, &ya, &xa, ob.curl, &ob.sx)) continue;
    ob.flag = has_flags ? (hp[nhands * 63 + i] > 0.5f ? 1 : 0) : -1;
    {  // alcance ampliado: un movimiento corto frente a la camara llega mas lejos
      const Vec3 nb(0.0f, -0.10f, -0.40f);
      w = Vec3(nb.x + (w.x - nb.x) * 2.2f, nb.y + (w.y - nb.y) * 2.2f, nb.z + (w.z - nb.z) * 1.4f);
    }
    ob.wrist = head + to_world_dir(w);
    ob.y = to_world_dir(ya).Normalized();
    ob.x = to_world_dir(xa).Normalized();
    ++nh;
  }
  int obs_of_slot[2] = {-1, -1};
  if (nh >= 2) {
    obs_of_slot[1] = 0;
    obs_of_slot[0] = 1;
  } else if (nh == 1) {
    const bool l_ok = mono_hand_[0].w > 0.25f, r_ok = mono_hand_[1].w > 0.25f;
    const float dl = (obs[0].wrist - mono_hand_[0].pos).Length();
    const float dr = (obs[0].wrist - mono_hand_[1].pos).Length();
    int sl;
    if (obs[0].flag >= 0) sl = obs[0].flag;
    else if (l_ok && r_ok) sl = (dl < dr) ? 0 : 1;
    else if (l_ok) sl = (dl < 0.35f) ? 0 : 1;
    else if (r_ok) sl = (dr < 0.35f) ? 1 : 0;
    else sl = (obs[0].sx < 0.5f) ? 0 : 1;
    obs_of_slot[sl] = 0;
  }

  mono_dyn_.clear();
  mono_tip_ok_[0] = mono_tip_ok_[1] = false;
  for (int slot = 0; slot < 2; ++slot) {
    MonoHandState& H = mono_hand_[slot];
    const float sd = (slot == 0) ? 1.0f : -1.0f;  // el mono mira a +Z: su izquierda es +X
    if (obs_of_slot[slot] >= 0) {
      const Obs& ob = obs[obs_of_slot[slot]];
      if (!H.init) {
        H.pos = ob.wrist; H.y = ob.y; H.x = ob.x;
        for (int c = 0; c < 5; ++c) H.curl[c] = ob.curl[c];
        H.init = true;
      } else {
        Vec3 d = ob.wrist - H.pos;
        const float dl = d.Length(), maxStep = 20.0f * dt;  // sin saltos bruscos
        if (dl > maxStep) d = d * (maxStep / dl);
        H.pos = H.pos + d * 0.85f;
        H.y = (H.y * 0.3f + ob.y * 0.7f).Normalized();
        H.x = (H.x * 0.3f + ob.x * 0.7f).Normalized();
        for (int c = 0; c < 5; ++c) H.curl[c] += (ob.curl[c] - H.curl[c]) * 0.7f;
      }
      H.w = std::min(1.0f, H.w + dt * 6.0f);
    } else {
      H.w = std::max(0.0f, H.w - dt * 3.0f);  // si se pierde la mano, vuelve suave al reposo
    }
    const float ws = H.w * H.w * (3.0f - 2.0f * H.w);
    const Vec3 shoulder = origin + dirW(sd * 0.21f, 0.07f, 0.0f) * S;
    const Vec3 rest = origin + dirW(sd * 0.40f, -0.60f, 0.24f) * S;
    const Vec3 restY = dirW(0.0f, -0.92f, 0.38f).Normalized();
    const Vec3 restX = dirW(-sd, 0.0f, 0.1f).Normalized();
    Vec3 wt = rest;
    Vec3 ya = restY, xa = restX;
    float curl[5] = {0.3f, 0.3f, 0.3f, 0.3f, 0.3f};
    if (H.init) {
      wt = rest + (H.pos - rest) * ws;
      ya = (restY + (H.y - restY) * ws).Normalized();
      xa = (restX + (H.x - restX) * ws);
      for (int c = 0; c < 5; ++c) curl[c] = 0.3f + (H.curl[c] - 0.3f) * ws;
    }
    wt = wt + mono_off_;
    wt.x = std::clamp(wt.x, -(mono_half_ - 0.15f), mono_half_ - 0.15f);
    wt.z = std::clamp(wt.z, -(mono_half_ - 0.15f), mono_half_ - 0.15f);
    wt.y = std::clamp(wt.y, monomodel::kFloorY + 0.08f, mono_ceil_ - 0.08f);
    wt = wt - mono_off_;
    xa = (xa - ya * Vec3::Dot(xa, ya)).Normalized();
    // Brazo: cinematica inversa de dos huesos (en unidades del modelo; la escala S se aplica con el marco)
    const V3 sm{shoulder.x / S, shoulder.y / S, shoulder.z / S};
    const V3 tm{wt.x / S, wt.y / S, wt.z / S};
    const Vec3 poleV = dirW(sd * 0.6f, -0.8f, -0.3f);
    V3 wc;
    const V3 em = monomodel::SolveElbow(sm, tm, 0.37f, 0.39f, V3{poleV.x, poleV.y, poleV.z}, &wc);
    {
      monomodel::Xf xs;
      xs.x = {S, 0, 0}; xs.y = {0, S, 0}; xs.z = {0, 0, S};
      monomodel::XfScope sc(xs);
      monomodel::BuildArm(mono_dyn_, sm, em, wc, false);
    }
    monomodel::Xf xf;
    xf.o = {wc.x * S, wc.y * S, wc.z * S};
    const float hs = 1.5f;
    Vec3 zz = Vec3::Cross(xa, ya);
    if (slot == 0) zz = zz * -1.0f;  // mano izquierda: marco reflejado
    xf.x = {xa.x * hs, xa.y * hs, xa.z * hs};
    xf.y = {ya.x * hs, ya.y * hs, ya.z * hs};
    xf.z = {zz.x * hs, zz.y * hs, zz.z * hs};
    monomodel::BuildHand(mono_dyn_, xf, curl);
    {  // punta del indice (espacio de la cabeza) para pulsar teclas y pantalla
      const float tl = 0.105f + 0.108f * (1.0f - 0.55f * std::min(1.0f, std::max(0.0f, curl[1])));
      mono_tip_[slot] = Vec3(xf.o.x + xf.x.x * 0.036f + xf.y.x * tl, xf.o.y + xf.x.y * 0.036f + xf.y.y * tl,
                             xf.o.z + xf.x.z * 0.036f + xf.y.z * tl);
      mono_tip_ok_[slot] = obs_of_slot[slot] >= 0 && H.w > 0.9f;
    }
  }
  StepMonoPhysics(dt, head, obs_of_slot[0] >= 0, obs_of_slot[1] >= 0);
}

// Fisica del mono: empujar suelo/paredes con las manos, agarrarse con el puño, gravedad e inercia
void VrHomeRoomScene::StepMonoPhysics(float dt, const Vec3& head, bool t0, bool t1) {
  dt = std::min(dt, 0.05f);
  if (dt < 1e-4f) return;
  const bool trk[2] = {t0, t1};
  const float kG = 5.0f, kMaxV = 6.0f, kHalfRoom = mono_half_;
  Vec3 shift_sum, push_vel, drag_t;
  int ngrab = 0;
  bool floor_drag = false;
  for (int slot = 0; slot < 2; ++slot) {
    MonoHandState& H = mono_hand_[slot];
    if (!trk[slot] || !H.init || H.w < 0.9f) {  // mano perdida: soltar sin tirones
      if (H.grab) {
        H.grab = false;
        mono_vel_ = mono_grab_v_ * 0.3f;
      }
      H.had_prev = false;
      H.push_prev = 0.0f;
      H.vrel = Vec3();
      continue;
    }
    const Vec3 rel = H.pos - head;
    const Vec3 hw = H.pos + mono_off_;
    if (H.had_prev) {
      Vec3 raw = (rel - H.prev_rel) * (1.0f / dt);
      if (raw.Length() > 10.0f) raw = raw.Normalized() * 10.0f;
      H.vrel = H.vrel * 0.5f + raw * 0.5f;
    } else {
      H.vrel = Vec3();
    }
    H.prev_rel = rel;
    H.had_prev = true;
    const float cm = (H.curl[1] + H.curl[2] + H.curl[3] + H.curl[4]) * 0.25f;
    H.fist = H.fist ? (cm > 0.5f) : (cm > 0.72f);
    // Superficie mas cercana
    Vec3 n(0.0f, 1.0f, 0.0f);
    float dist = hw.y - monomodel::kFloorY;
    auto consider = [&](float d, const Vec3& nn) {
      if (d < dist) { dist = d; n = nn; }
    };
    consider(mono_ceil_ - hw.y, Vec3(0.0f, -1.0f, 0.0f));
    consider(kHalfRoom - hw.x, Vec3(-1.0f, 0.0f, 0.0f));
    consider(hw.x + kHalfRoom, Vec3(1.0f, 0.0f, 0.0f));
    consider(kHalfRoom - hw.z, Vec3(0.0f, 0.0f, -1.0f));
    consider(hw.z + kHalfRoom, Vec3(0.0f, 0.0f, 1.0f));
    for (int bi = 0; bi < static_cast<int>(mono_boxes_.size()); ++bi) {
      const monomodel::Box& b = mono_boxes_[bi];
      const float dx = hw.x - std::clamp(hw.x, b.x0, b.x1);
      const float dy = hw.y - std::clamp(hw.y, b.y0, b.y1);
      const float dz = hw.z - std::clamp(hw.z, b.z0, b.z1);
      const float d2 = dx * dx + dy * dy + dz * dz;
      if (d2 > 1e-8f) {
        const float d = std::sqrt(d2);
        consider(d, Vec3(dx / d, dy / d, dz / d));
      } else {  // la mano esta dentro de la caja: saca por la cara mas cercana
        float best = hw.x - b.x0;
        Vec3 bn(-1.0f, 0.0f, 0.0f);
        auto face = [&](float pen, const Vec3& nn) { if (pen < best) { best = pen; bn = nn; } };
        face(b.x1 - hw.x, Vec3(1.0f, 0.0f, 0.0f));
        face(hw.y - b.y0, Vec3(0.0f, -1.0f, 0.0f));
        face(b.y1 - hw.y, Vec3(0.0f, 1.0f, 0.0f));
        face(hw.z - b.z0, Vec3(0.0f, 0.0f, -1.0f));
        face(b.z1 - hw.z, Vec3(0.0f, 0.0f, 1.0f));
        consider(-best, bn);
      }
    }
    if (H.grab) {
      if (!H.fist) {
        H.grab = false;
        mono_vel_ = mono_grab_v_;  // conserva la inercia al soltar
      } else {
        shift_sum = shift_sum + (H.anchor - hw);
        ++ngrab;
      }
    } else if (H.fist && dist < 0.14f) {
      H.grab = true;
      H.anchor = hw - n * dist;
      H.push_prev = 0.0f;
    } else if (dist < 0.06f) {
      const float into = -Vec3::Dot(H.vrel, n);
      const float tgt = std::max(0.0f, into - 0.3f) * 0.6f;
      push_vel = push_vel + n * std::max(0.0f, tgt - H.push_prev);
      H.push_prev = tgt;
      if (n.y > 0.5f) {  // arrastrar la mano por el suelo = reptar
        floor_drag = true;
        const Vec3 t = H.vrel - n * Vec3::Dot(H.vrel, n);
        drag_t = drag_t + t * -0.8f;
      }
    } else {
      H.push_prev = 0.0f;
    }
  }
  if (ngrab > 0) {
    Vec3 s = shift_sum * (1.0f / ngrab);
    if (s.Length() > 0.15f) s = s.Normalized() * 0.15f;
    mono_off_ = mono_off_ + s;
    mono_grab_v_ = mono_grab_v_ * 0.6f + s * (0.4f / dt);
    if (mono_grab_v_.Length() > kMaxV) mono_grab_v_ = mono_grab_v_.Normalized() * kMaxV;
    mono_vel_ = mono_grab_v_;
  } else {
    mono_grab_v_ = Vec3();
    mono_vel_ = mono_vel_ + push_vel;
    if (floor_drag) {
      const float k = std::min(1.0f, dt * 6.0f);
      mono_vel_.x += (drag_t.x - mono_vel_.x) * k;
      mono_vel_.z += (drag_t.z - mono_vel_.z) * k;
    }
    mono_vel_.y -= kG * dt;
    mono_vel_ = mono_vel_ * (1.0f - 0.3f * dt);
    if (mono_vel_.Length() > kMaxV) mono_vel_ = mono_vel_.Normalized() * kMaxV;
    Vec3 step = mono_vel_ * dt;
    if (step.Length() > 0.15f) step = step.Normalized() * 0.15f;
    mono_off_ = mono_off_ + step;
  }
  // Colisiones con suelo, techo y paredes
  Vec3 P = head + mono_off_;
  const float lim = kHalfRoom - 0.30f, ymin = monomodel::kFloorY + 0.45f, ymax = mono_ceil_ - 0.25f;
  bool on_floor = false;
  for (int pass = 0; pass < 2; ++pass) {
    for (int bi = 0; bi < static_cast<int>(mono_boxes_.size()); ++bi) {
      const monomodel::Box& b = mono_boxes_[bi];
      const float ex0 = b.x0 - 0.30f, ex1 = b.x1 + 0.30f, ey0 = b.y0 - 0.25f, ey1 = b.y1 + 0.45f;
      const float ez0 = b.z0 - 0.30f, ez1 = b.z1 + 0.30f;
      if (P.x <= ex0 || P.x >= ex1 || P.y <= ey0 || P.y >= ey1 || P.z <= ez0 || P.z >= ez1) continue;
      const float pen[6] = {P.x - ex0, ex1 - P.x, P.y - ey0, ey1 - P.y, P.z - ez0, ez1 - P.z};
      int k = 0;
      for (int i = 1; i < 6; ++i) if (pen[i] < pen[k]) k = i;
      if (k == 0) { P.x = ex0; if (mono_vel_.x > 0) mono_vel_.x *= -0.15f; }
      else if (k == 1) { P.x = ex1; if (mono_vel_.x < 0) mono_vel_.x *= -0.15f; }
      else if (k == 2) { P.y = ey0; if (mono_vel_.y > 0) mono_vel_.y *= -0.15f; }
      else if (k == 3) { P.y = ey1; on_floor = true; if (mono_vel_.y < 0) mono_vel_.y = 0.0f; }
      else if (k == 4) { P.z = ez0; if (mono_vel_.z > 0) mono_vel_.z *= -0.15f; }
      else { P.z = ez1; if (mono_vel_.z < 0) mono_vel_.z *= -0.15f; }
    }
  }
  if (P.x > lim) { P.x = lim; if (mono_vel_.x > 0) mono_vel_.x *= -0.15f; }
  if (P.x < -lim) { P.x = -lim; if (mono_vel_.x < 0) mono_vel_.x *= -0.15f; }
  if (P.z > lim) { P.z = lim; if (mono_vel_.z > 0) mono_vel_.z *= -0.15f; }
  if (P.z < -lim) { P.z = -lim; if (mono_vel_.z < 0) mono_vel_.z *= -0.15f; }
  if (P.y < ymin) { P.y = ymin; on_floor = true; if (mono_vel_.y < 0) mono_vel_.y = 0.0f; }
  if (P.y > ymax) { P.y = ymax; if (mono_vel_.y > 0) mono_vel_.y *= -0.15f; }
  if (on_floor && ngrab == 0) {
    const float fr = std::max(0.0f, 1.0f - 5.0f * dt);
    mono_vel_.x *= fr;
    mono_vel_.z *= fr;
  }
  mono_off_ = P - head;
}

VrSystemAction VrHomeRoomScene::UpdateMono(float dt, bool hand_ok, const Vec3& eye_o,
                                           const Vec3& tip_dir, const Vec3& tip_w) {
  mono_cooldown_ = std::max(0.0f, mono_cooldown_ - dt);
  {  // movimiento tactil provisional (convive con el giroscopio y con las manos)
    const bool tvis = touch_vis_.load();
    const float jx = touch_jx_.load(), jy = touch_jy_.load();
    const int bt = tvis ? touch_btn_.load() : 0;
    const float mag = std::sqrt(jx * jx + jy * jy);
    if (tvis && mag > 0.08f) {
      const GazeRay g = ExtractGazeRayFromHeadView(head_view_);
      float fx = g.direction.x, fz = g.direction.z;
      const float fl = std::sqrt(fx * fx + fz * fz);
      if (fl > 0.05f) { fx /= fl; fz /= fl; } else { fx = 0.0f; fz = -1.0f; }
      const float rx = -fz, rz = fx;
      const float sp = 3.0f * std::min(1.0f, mag);
      const float k = std::min(1.0f, dt * 6.0f);
      mono_vel_.x += ((fx * jy + rx * jx) / mag * sp - mono_vel_.x) * k;
      mono_vel_.z += ((fz * jy + rz * jx) / mag * sp - mono_vel_.z) * k;
      touch_recent_ = 0.4f;
    } else if (touch_recent_ > 0.0f) {
      touch_recent_ -= dt;
      const float k = std::min(1.0f, dt * 5.0f);
      mono_vel_.x -= mono_vel_.x * k;
      mono_vel_.z -= mono_vel_.z * k;
    }
    const int pressed = bt & ~touch_btn_prev_;
    touch_btn_prev_ = bt;
    if ((pressed & 1) && std::fabs(mono_vel_.y) < 0.6f) mono_vel_.y = 3.2f;  // A: salto
    lob_btn_edge_ = (pressed & 2) != 0;  // B: pulsar lo que se mira (teclas y pantalla)
  }
  UpdateMonoBody(dt);
  cus_btn_edge_ = lob_btn_edge_;
  UpdateLobbyComputer(dt);
  UpdateCustomizer(dt);
  const float sn = std::sin(mono_yaw_), cs = std::cos(mono_yaw_);
  const Vec3 wr(cs, 0.0f, -sn), wn(sn, 0.0f, cs), up(0.0f, 1.0f, 0.0f);
  const float dep = Vec3::Dot(tip_w - mono_exit_pos_, wn);
  bool hover = false;
  if (hand_ok) {
    Vec3 h(0.0f, 0.0f, 0.0f);
    bool ok = false;
    if (dep > -0.08f && dep < 0.15f) {
      h = tip_w - mono_exit_pos_;
      ok = true;
    } else {
      const float den = Vec3::Dot(tip_dir, wn);
      if (std::fabs(den) > 1e-4f) {
        const float t = Vec3::Dot(mono_exit_pos_ - eye_o, wn) / den;
        if (t > 0.05f) {
          h = eye_o + tip_dir * t - mono_exit_pos_;
          ok = true;
        }
      }
    }
    hover = ok && std::fabs(Vec3::Dot(h, wr)) <= 0.13f && std::fabs(Vec3::Dot(h, up)) <= 0.06f;
  }
  bool click = false;
  if (hand_ok) {
    if (mono_touching_) {
      if (dep > 0.10f) mono_touching_ = false;
    } else if (dep <= 0.05f && dep > -0.30f) {
      mono_touching_ = true;
      click = true;
    }
  } else {
    mono_touching_ = true;
  }
  const bool pinched = hand_ok && hand_pinched_;
  if (pinched && !mono_prev_pinch_) click = true;
  mono_prev_pinch_ = pinched;
  if (mono_cooldown_ > 0.0f) click = false;
  mono_hover_exit_ = hover;
  if (click && hover) {
    ExitMono();
    return VrSystemAction::kSectionChanged;
  }
  return VrSystemAction::kNone;
}

// ================= Navegador web =================
void VrHomeRoomScene::PushWebEvent(const std::string& e) {
  std::lock_guard<std::mutex> lock(web_ev_mutex_);
  if (web_events_.size() < 64) web_events_.push_back(e);
}

bool VrHomeRoomScene::PollWebEvent(std::string* out) {
  std::lock_guard<std::mutex> lock(web_ev_mutex_);
  if (web_events_.empty()) return false;
  *out = web_events_.front();
  web_events_.erase(web_events_.begin());
  return true;
}

void VrHomeRoomScene::HandleAppCommand(int cmd) {
  if (cmd == 1 || cmd == 2) OpenWeb(cmd);
  else if (cmd == 3) StartMono();
}

Vec3 VrHomeRoomScene::WebPoint(float lx, float ly) const {
  return web_pos_ + Vec3(std::cos(web_yaw_), 0.0f, -std::sin(web_yaw_)) * (lx * web_scale_) + Vec3(0.0f, ly * web_scale_, 0.0f);
}

void VrHomeRoomScene::OpenWeb(int site) {
  web_site_ = site;
  const GazeRay hr = ExtractGazeRayFromHeadView(head_view_);
  Vec3 f(hr.direction.x, 0.0f, hr.direction.z);
  f = (f.Length() < 0.2f) ? Vec3(0.0f, 0.0f, -1.0f) : f.Normalized();
  web_yaw_ = std::atan2(-f.x, -f.z);
  web_pos_ = Vec3(hr.origin.x + f.x * 0.55f, hr.origin.y + 0.10f, hr.origin.z + f.z * 0.55f);
  web_hover_ = -1;
  web_flash_ = -1;
  web_touching_ = true;
  web_prev_pinch_ = false;
  web_cooldown_ = 0.5f;
  web_active_ = true;
  grabbing_ = false;
  PushWebEvent(site == 2 ? "open:youtube" : "open:google");
}

void VrHomeRoomScene::CloseWeb() {
  web_active_ = false;
  menu_placed_ = false;
  PushWebEvent("close");
}

VrSystemAction VrHomeRoomScene::UpdateWeb(float dt, bool hand_ok, const Vec3& eye_o,
                                          const Vec3& tip_dir, const Vec3& tip_w) {
  web_cooldown_ = std::max(0.0f, web_cooldown_ - dt);
  web_flash_t_ = std::max(0.0f, web_flash_t_ - dt);
  const float sn = std::sin(web_yaw_), cs = std::cos(web_yaw_);
  const Vec3 wr(cs, 0.0f, -sn), wn(sn, 0.0f, cs), up(0.0f, 1.0f, 0.0f);
  const float S = web_scale_;
  const float dep = Vec3::Dot(tip_w - web_pos_, wn);
  const bool pinchedNow = hand_ok && hand_pinched_;
  const Vec3 dotp = WebPoint(kWebDotX, kWebDotY);
  bool dotNear = false;
  if (hand_ok) {
    dotNear = (tip_w - dotp).Length() < 0.09f * S + 0.03f;
    if (!dotNear) {
      const float dn = Vec3::Dot(tip_dir, wn);
      if (std::fabs(dn) > 1e-4f) {
        const float tt = Vec3::Dot(dotp - eye_o, wn) / dn;
        if (tt > 0.05f) dotNear = (eye_o + tip_dir * tt - dotp).Length() < 0.07f * S + 0.02f;
      }
    }
  }
  if (!web_resizing_ && pinchedNow && !web_prev_pinch_ && dotNear) web_resizing_ = true;
  if (web_resizing_) {
    if (!pinchedNow) {
      web_resizing_ = false;
      web_cooldown_ = 0.4f;
    } else {
      float lx = Vec3::Dot(tip_w - web_pos_, wr);
      const float dn2 = Vec3::Dot(tip_dir, wn);
      if (std::fabs(dn2) > 1e-4f) {
        const float t2 = Vec3::Dot(web_pos_ - eye_o, wn) / dn2;
        if (t2 > 0.05f) lx = Vec3::Dot(eye_o + tip_dir * t2 - web_pos_, wr);
      }
      web_scale_ = std::min(2.6f, std::max(0.6f, lx / kWebDotX));
    }
  }
  const bool nearTouch = hand_ok && dep > -0.08f && dep < 0.15f;
  struct Panel { Vec3 c; float hw, hh; };
  const Panel page{WebPoint(0.0f, 0.0f), kWebPageW * 0.5f * S, kWebPageH * 0.5f * S};
  const Panel bar{WebPoint(0.0f, kWebBarY), kWebPageW * 0.5f * S, kWebBarH * 0.5f * S};
  const Panel keys{WebPoint(0.0f, kWebKeysY), kWebKeysW * 0.5f * S, kWebKeysH * 0.5f * S};
  auto uv = [&](const Panel& p, float* u, float* v) -> bool {
    if (nearTouch) {
      const Vec3 h = tip_w - p.c;
      *u = Vec3::Dot(h, wr) / (2.0f * p.hw) + 0.5f;
      *v = 0.5f - Vec3::Dot(h, up) / (2.0f * p.hh);
      return *u >= 0.0f && *u <= 1.0f && *v >= 0.0f && *v <= 1.0f;
    }
    const float den = Vec3::Dot(tip_dir, wn);
    if (std::fabs(den) < 1e-4f) return false;
    const float t = Vec3::Dot(p.c - eye_o, wn) / den;
    if (t <= 0.05f) return false;
    const Vec3 h = eye_o + tip_dir * t - p.c;
    *u = Vec3::Dot(h, wr) / (2.0f * p.hw) + 0.5f;
    *v = 0.5f - Vec3::Dot(h, up) / (2.0f * p.hh);
    return *u >= 0.0f && *u <= 1.0f && *v >= 0.0f && *v <= 1.0f;
  };
  const std::vector<WebKey>& ks = WebKeys();
  int hover = -1;
  float pu = 0.0f, pv = 0.0f;
  if (hand_ok) {
    float u = 0.0f, v = 0.0f;
    if (uv(keys, &u, &v)) {
      const float ku = u * 11.0f;
      const int row = std::min(4, static_cast<int>(v * 5.0f));
      for (size_t i = 0; i < ks.size(); ++i)
        if (ks[i].row == row && ku >= ks[i].x0 && ku < ks[i].x1) hover = static_cast<int>(i);
    } else if (uv(bar, &u, &v)) {
      for (int i = 0; i < 7; ++i)
        if (u >= kBarX0[i] && u <= kBarX1[i]) hover = 100 + i;
    } else if (uv(page, &u, &v)) {
      hover = 200;
      pu = u;
      pv = v;
    }
  }
  bool click = false;
  if (hand_ok) {
    if (web_touching_) {
      if (dep > 0.10f) web_touching_ = false;
    } else if (dep <= 0.05f && dep > -0.30f) {
      web_touching_ = true;
      click = true;
    }
  } else {
    web_touching_ = true;
  }
  const bool pinched = pinchedNow;
  if (pinched && !web_prev_pinch_) click = true;
  web_prev_pinch_ = pinched;
  if (web_cooldown_ > 0.0f || web_resizing_) click = false;
  web_hover_ = hover;
  if (click && hover >= 0 && hover != 103) {
    web_cooldown_ = 0.30f;
    web_flash_ = hover;
    web_flash_t_ = 0.18f;
    if (hover < 100) {
      const std::string& o = ks[hover].out;
      PushWebEvent(o == "<" ? "bksp" : (o == "\n" ? "enter" : "txt:" + o));
    } else if (hover == 200) {
      char b[48];
      std::snprintf(b, sizeof(b), "tap:%.4f,%.4f", pu, pv);
      PushWebEvent(b);
    } else if (hover == 100) PushWebEvent("back");
    else if (hover == 101) PushWebEvent("site:google");
    else if (hover == 102) PushWebEvent("site:youtube");
    else if (hover == 104) PushWebEvent("scroll:up");
    else if (hover == 105) PushWebEvent("scroll:down");
    else if (hover == 106) {
      CloseWeb();
      return VrSystemAction::kSectionChanged;
    }
  }
  // Resaltados semitransparentes delante de los paneles
  web_mesh_.clear();
  auto rect = [&](float lx, float ly, float w, float h, float r, float g, float b, float a) {
    const Vec3 c = WebPoint(lx, ly) + wn * 0.004f;
    const Vec3 R = wr * (w * 0.5f * S), U = up * (h * 0.5f * S);
    const Vec3 p0 = c - R - U, p1 = c + R - U, p2 = c + R + U, p3 = c - R + U;
    auto V = [&](const Vec3& p) { web_mesh_.push_back({p.x, p.y, p.z, r, g, b, a}); };
    V(p0); V(p1); V(p2); V(p0); V(p2); V(p3);
  };
  auto mark = [&](int code, float r, float g, float b, float a) {
    if (code < 0) return;
    if (code < 100) {
      const WebKey& k = ks[code];
      rect(((k.x0 + k.x1) * 0.5f / 11.0f - 0.5f) * kWebKeysW,
           kWebKeysY + (0.5f - (k.row + 0.5f) / 5.0f) * kWebKeysH,
           (k.x1 - k.x0) / 11.0f * kWebKeysW * 0.94f, kWebKeysH / 5.0f * 0.88f, r, g, b, a);
    } else if (code < 200) {
      const int i = code - 100;
      rect(((kBarX0[i] + kBarX1[i]) * 0.5f - 0.5f) * kWebPageW, kWebBarY,
           (kBarX1[i] - kBarX0[i]) * kWebPageW * 0.96f, kWebBarH * 0.88f, r, g, b, a);
    }
  };
  if (hover != 103) mark(hover, 0.13f, 0.83f, 0.93f, 0.38f);
  if (web_flash_t_ > 0.0f) mark(web_flash_, 0.2f, 1.0f, 0.4f, 0.65f);
  if (web_resizing_ || dotNear) rect(kWebDotX, kWebDotY, 0.066f, 0.066f, 0.13f, 0.83f, 0.93f, 0.8f);
  rect(kWebDotX, kWebDotY, 0.042f, 0.042f, 1.0f, 1.0f, 1.0f, 1.0f);
  if (hover == 200) rect((pu - 0.5f) * kWebPageW, (0.5f - pv) * kWebPageH, 0.014f, 0.014f, 0.13f, 0.9f, 1.0f, 0.9f);
  return VrSystemAction::kNone;
}

void VrHomeRoomScene::DrawColoredMesh(
    const std::vector<ColorVertex>& vertices,
    GLenum draw_mode,
    const Mat4& mvp) {
  if (vertices.empty() || color_program_ == 0) return;

  glUseProgram(color_program_);
  glUniformMatrix4fv(color_mvp_uniform_, 1, GL_FALSE, mvp.m);

  glEnableVertexAttribArray(color_pos_attr_);
  glEnableVertexAttribArray(color_col_attr_);

  glVertexAttribPointer(
      color_pos_attr_, 3, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), &vertices[0].x);
  glVertexAttribPointer(
      color_col_attr_, 4, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), &vertices[0].r);

  glDrawArrays(draw_mode, 0, static_cast<GLsizei>(vertices.size()));

  glDisableVertexAttribArray(color_pos_attr_);
  glDisableVertexAttribArray(color_col_attr_);
}

void VrHomeRoomScene::DrawTexturedPanel(
    GLuint texture_id,
    const Vec3& center,
    float yaw_radians,
    float width,
    float height,
    bool hovered,
    bool selected,
    float dwell_progress,
    const Mat4& view_proj) {
  if (panel_program_ == 0 || texture_id == 0) return;

  float hw = width * 0.5f;
  float hh = height * 0.5f;
  float hover_pop = hovered ? 0.012f : 0.0f;

  // Quad local centrado en el origen mirando hacia +Z
  const float positions[12] = {
      -hw, -hh, hover_pop,
       hw, -hh, hover_pop,
      -hw,  hh, hover_pop,
       hw,  hh, hover_pop,
  };
  const float uvs[8] = {
      0.0f, 1.0f,
      1.0f, 1.0f,
      0.0f, 0.0f,
      1.0f, 0.0f,
  };

  Mat4 model = Mat4::Multiply(
      Mat4::Translation(center.x, center.y, center.z),
      Mat4::RotationY(yaw_radians));
  Mat4 mvp = Mat4::Multiply(view_proj, model);

  glUseProgram(panel_program_);
  glUniformMatrix4fv(panel_mvp_uniform_, 1, GL_FALSE, mvp.m);

  float highlight = 0.0f;
  if (hovered) {
    highlight = 0.65f + 0.35f * dwell_progress;
  } else if (selected) {
    highlight = 0.45f;
  }
  glUniform1f(panel_highlight_uniform_, highlight);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture_id);
  glUniform1i(panel_tex_uniform_, 0);

  glEnableVertexAttribArray(panel_pos_attr_);
  glEnableVertexAttribArray(panel_uv_attr_);
  glVertexAttribPointer(panel_pos_attr_, 3, GL_FLOAT, GL_FALSE, 0, positions);
  glVertexAttribPointer(panel_uv_attr_, 2, GL_FLOAT, GL_FALSE, 0, uvs);

  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

  glDisableVertexAttribArray(panel_pos_attr_);
  glDisableVertexAttribArray(panel_uv_attr_);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void VrHomeRoomScene::DrawRotatingBeacon(
    const Vec3& pos,
    float scale,
    float angle,
    const Mat4& view_proj) {
  Mat4 model = Mat4::Multiply(
      Mat4::Translation(pos.x, pos.y, pos.z),
      Mat4::Multiply(
          Mat4::RotationY(angle),
          Mat4::Multiply(Mat4::RotationX(angle * 0.5f), Mat4::Scale(scale, scale, scale))));
  Mat4 mvp = Mat4::Multiply(view_proj, model);
  DrawColoredMesh(beacon_triangles_, GL_TRIANGLES, mvp);
}

void VrHomeRoomScene::DrawGazeReticle(const Mat4& view_proj) {
  // Retícula 3D situada en el punto exacto donde apunta la mirada
  const float dot_len = game_active_ ? 0.3f : 0.2f;
  Vec3 center = last_gaze_ray_.origin + last_gaze_ray_.direction * dot_len;
  Vec3 forward = (last_gaze_ray_.origin - center).Normalized();
  Vec3 world_up{0.0f, 1.0f, 0.0f};
  if (std::fabs(Vec3::Dot(forward, world_up)) > 0.98f) {
    world_up = {0.0f, 0.0f, 1.0f};
  }
  Vec3 right = Vec3::Cross(world_up, forward).Normalized();
  Vec3 up = Vec3::Cross(forward, right).Normalized();

  const bool is_hovering = (hovered_button_id_ != -1);
  const float dwell = std::clamp(hover_dwell_seconds_ / kDwellSelectSeconds, 0.0f, 1.0f);
  const float radius = is_hovering ? 0.014f : 0.008f;
  constexpr int kSegments = 24;

  std::vector<ColorVertex> ring;
  ring.reserve(kSegments * 2);

  for (int i = 0; i < kSegments; ++i) {
    float a0 = (2.0f * kPi * i) / kSegments;
    float a1 = (2.0f * kPi * (i + 1)) / kSegments;
    float frac = static_cast<float>(i) / kSegments;

    Vec3 p0 = center + right * (std::cos(a0) * radius) + up * (std::sin(a0) * radius);
    Vec3 p1 = center + right * (std::cos(a1) * radius) + up * (std::sin(a1) * radius);

    float r = 0.85f, g = 0.95f, b = 1.0f;
    if (is_hovering) {
      if (frac <= dwell) {
        r = 0.13f; g = 0.90f; b = 0.96f;
      } else {
        r = 0.25f; g = 0.38f; b = 0.52f;
      }
    }
    ring.push_back({p0.x, p0.y, p0.z, r, g, b, 1.0f});
    ring.push_back({p1.x, p1.y, p1.z, r, g, b, 1.0f});
  }

  glDisable(GL_DEPTH_TEST);
  glLineWidth(is_hovering ? 4.0f : 2.5f);
  DrawColoredMesh(ring, GL_LINES, view_proj);
  glEnable(GL_DEPTH_TEST);
}


void VrHomeRoomScene::DrawTexturedMesh(GLuint tex, const std::vector<lobby::PV>& v, const Mat4& mvp, float highlight) {
  if (panel_program_ == 0 || tex == 0 || v.empty()) return;
  glUseProgram(panel_program_);
  glUniformMatrix4fv(panel_mvp_uniform_, 1, GL_FALSE, mvp.m);
  glUniform1f(panel_highlight_uniform_, highlight);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, tex);
  glUniform1i(panel_tex_uniform_, 0);
  glEnableVertexAttribArray(panel_pos_attr_);
  glEnableVertexAttribArray(panel_uv_attr_);
  glVertexAttribPointer(panel_pos_attr_, 3, GL_FLOAT, GL_FALSE, sizeof(lobby::PV), &v[0].x);
  glVertexAttribPointer(panel_uv_attr_, 2, GL_FLOAT, GL_FALSE, sizeof(lobby::PV), &v[0].u);
  glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(v.size()));
  glDisableVertexAttribArray(panel_pos_attr_);
  glDisableVertexAttribArray(panel_uv_attr_);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void VrHomeRoomScene::LobbyActivateKey(int i) {
  const auto& keys = lobby::Keys();
  if (i < 0 || i >= static_cast<int>(keys.size())) return;
  lob_press_[i] = 1.0f;
  PushWebEvent("snd:k");
  if (lob_page_ != 3) return;  // solo la pagina de codigo escribe
  const char ch = keys[i].ch;
  lob_msg_ = 0;
  if (ch == '<') {
    if (!lob_code_.empty()) lob_code_.pop_back();
  } else if (ch == '>') {
    lob_msg_ = lob_code_.size() < 4 ? 1 : 2;  // no hay servidor: nunca se simula una conexion
  } else if (ch != ' ' && lob_code_.size() < 6) {
    lob_code_.push_back(ch);
  }
}

void VrHomeRoomScene::LobbyActivateSection(int s) {
  PushWebEvent("snd:s");
  if (s == 4) { lob_page_ = 0; lob_msg_ = 0; return; }
  if (lob_page_ == 0 && s >= 0 && s < 4) { lob_page_ = s + 1; lob_msg_ = 0; }
}

// Apunta con la mirada (o con el dedo) a la computadora del lobby y actualiza teclas, pantalla y eventos
void VrHomeRoomScene::UpdateLobbyComputer(float dt) {
  const GazeRay g = ExtractGazeRayFromHeadView(head_view_);
  const monomodel::V3 org{g.origin.x + mono_off_.x, g.origin.y + mono_off_.y, g.origin.z + mono_off_.z};
  const monomodel::V3 dir{g.direction.x, g.direction.y, g.direction.z};
  lob_aim_key_ = lobby::HitKey(org, dir, 3.0f);
  lob_hover_ = -1;
  if (lob_aim_key_ < 0) {
    float tu = 0.0f, tv = 0.0f;
    if (lobby::HitScreen(org, dir, 4.0f, &tu, &tv)) lob_hover_ = lobby::ScreenTarget(tu, tv, lob_page_);
  }
  if (lob_btn_edge_) {
    lob_btn_edge_ = false;
    if (lob_aim_key_ >= 0) LobbyActivateKey(lob_aim_key_);
    else if (lob_hover_ >= 0) LobbyActivateSection(lob_hover_);
  }
  for (int s = 0; s < 2; ++s) {  // dedos (con las camaras): pulsar tocando
    if (!mono_tip_ok_[s]) continue;
    const monomodel::V3 p{mono_tip_[s].x + mono_off_.x, mono_tip_[s].y + mono_off_.y, mono_tip_[s].z + mono_off_.z};
    float h = 0.0f;
    const int k = lobby::PokeKey(p, &h);
    if (k >= 0 && h < 0.02f && h > -0.04f) {
      if (lob_arm_k_[s]) { LobbyActivateKey(k); lob_arm_k_[s] = false; }
    } else if (k < 0 || h > 0.05f) {
      lob_arm_k_[s] = true;
    }
    float d = 0.0f, tu = 0.0f, tv = 0.0f;
    if (lobby::PokeScreen(p, &d, &tu, &tv) && d < 0.03f && d > -0.06f) {
      const int t = lobby::ScreenTarget(tu, tv, lob_page_);
      if (t >= 0 && lob_arm_s_[s]) { LobbyActivateSection(t); lob_arm_s_[s] = false; }
    } else if (d > 0.10f || d < -0.2f) {
      lob_arm_s_[s] = true;
    }
  }
  for (int i = 0; i < lobby::KeyCount(); ++i) lob_press_[i] = std::max(0.0f, lob_press_[i] - dt * 6.0f);
  lob_keys_side_.clear(); lob_keys_tex_.clear(); lob_keys_aim_.clear();
  lobby::BuildKeys(lob_keys_side_, lob_keys_tex_, lob_keys_aim_, lob_press_, lob_aim_key_);
  const std::string st = "scr:" + std::to_string(lob_page_) + "|" + std::to_string(lob_hover_) + "|" + lob_code_ + "|" +
                         std::to_string(lob_msg_);
  if (st != lob_sent_) {
    lob_sent_ = st;
    PushWebEvent(st);
  }
}

void VrHomeRoomScene::ApplyAppearanceNow() {
  lobby::ApplyAppearance(cus_fur_, cus_chest_);
  mono_monkey_.clear();
  monomodel::BuildMonkey(mono_monkey_);
  mono_torso_.clear();
  monomodel::BuildTorso(mono_torso_);
}

// Consola de colores del cuarto de personalizacion: mirada + B, o dedo
void VrHomeRoomScene::UpdateCustomizer(float dt) {
  (void)dt;
  const int nf = app_fur_.exchange(-1), nc = app_chest_.exchange(-1);
  if (nf >= 0 && nc >= 0) {
    cus_fur_ = std::min(std::max(nf, 0), lobby::kNumPal - 1);
    cus_chest_ = std::min(std::max(nc, 0), lobby::kNumPal - 1);
    ApplyAppearanceNow();
  }
  const GazeRay g = ExtractGazeRayFromHeadView(head_view_);
  const monomodel::V3 org{g.origin.x + mono_off_.x, g.origin.y + mono_off_.y, g.origin.z + mono_off_.z};
  const monomodel::V3 dir{g.direction.x, g.direction.y, g.direction.z};
  int pick = -1;
  float tu = 0.0f, tv = 0.0f;
  cus_hover_ = -1;
  if (mono_off_.x > 6.0f && lobby::CusHit(org, dir, 4.0f, &tu, &tv)) cus_hover_ = lobby::CusTarget(tu, tv);
  if (cus_btn_edge_ && cus_hover_ >= 0) pick = cus_hover_;
  cus_btn_edge_ = false;
  for (int s = 0; s < 2 && pick < 0; ++s) {
    if (!mono_tip_ok_[s] || mono_off_.x <= 6.0f) continue;
    const monomodel::V3 p{mono_tip_[s].x + mono_off_.x, mono_tip_[s].y + mono_off_.y, mono_tip_[s].z + mono_off_.z};
    float d = 0.0f;
    if (lobby::CusPoke(p, &d, &tu, &tv) && d < 0.03f && d > -0.06f) {
      const int t = lobby::CusTarget(tu, tv);
      if (t >= 0 && cus_arm_[s]) { pick = t; cus_arm_[s] = false; }
    } else if (d > 0.10f || d < -0.2f) {
      cus_arm_[s] = true;
    }
  }
  if (pick >= 0) {
    if (pick < 8) cus_fur_ = pick; else cus_chest_ = pick - 8;
    ApplyAppearanceNow();
    PushWebEvent("snd:s");
    PushWebEvent("col:" + std::to_string(cus_fur_) + "|" + std::to_string(cus_chest_));
  }
  const std::string st = "cus:" + std::to_string(cus_fur_) + "|" + std::to_string(cus_chest_) + "|" + std::to_string(cus_hover_);
  if (st != cus_sent_) {
    cus_sent_ = st;
    PushWebEvent(st);
  }
}

void VrHomeRoomScene::SetTouchControls(float jx, float jy, int buttons, bool visible) {
  touch_jx_.store(jx);
  touch_jy_.store(jy);
  touch_btn_.store(buttons);
  touch_vis_.store(visible);
}

// HUD tactil provisional, fijo al visor: joystick abajo-izquierda, botones abajo-derecha, ocultar arriba-derecha
std::vector<VrHomeRoomScene::ColorVertex> VrHomeRoomScene::BuildMonoHud() const {
  std::vector<ColorVertex> v;
  const float z = -1.0f;
  auto ring = [&](float cx, float cy, float r0, float r1, float cr, float cg, float cb, float ca) {
    const int n = 28;
    for (int i = 0; i < n; ++i) {
      const float a0 = 6.2831853f * i / n, a1 = 6.2831853f * (i + 1) / n;
      const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
      v.push_back({cx + c0 * r0, cy + s0 * r0, z, cr, cg, cb, ca});
      v.push_back({cx + c0 * r1, cy + s0 * r1, z, cr, cg, cb, ca});
      v.push_back({cx + c1 * r1, cy + s1 * r1, z, cr, cg, cb, ca});
      v.push_back({cx + c0 * r0, cy + s0 * r0, z, cr, cg, cb, ca});
      v.push_back({cx + c1 * r1, cy + s1 * r1, z, cr, cg, cb, ca});
      v.push_back({cx + c1 * r0, cy + s1 * r0, z, cr, cg, cb, ca});
    }
  };
  ring(0.0f, 0.0f, 0.0f, 0.007f, 1.0f, 0.74f, 0.42f, (lob_aim_key_ >= 0 || lob_hover_ >= 0) ? 0.95f : 0.45f);
  const bool vis = touch_vis_.load();
  ring(0.50f, 0.40f, 0.0f, 0.055f, 0.08f, 0.08f, 0.09f, 0.55f);
  ring(0.50f, 0.40f, 0.050f, 0.058f, 1.0f, 0.74f, 0.42f, vis ? 0.85f : 0.35f);
  if (vis) ring(0.50f, 0.40f, 0.0f, 0.018f, 1.0f, 0.74f, 0.42f, 0.85f);
  if (!vis) return v;
  const float jx = touch_jx_.load(), jy = touch_jy_.load();
  const bool act = (jx * jx + jy * jy) > 0.01f;
  ring(-0.46f, -0.28f, 0.0f, 0.16f, 0.08f, 0.08f, 0.09f, 0.45f);
  ring(-0.46f, -0.28f, 0.152f, 0.162f, 1.0f, 0.74f, 0.42f, 0.6f);
  ring(-0.46f + jx * 0.09f, -0.28f + jy * 0.09f, 0.0f, 0.065f, 1.0f, 0.74f, 0.42f, act ? 0.9f : 0.55f);
  const int bt = touch_btn_.load();
  const float bx[3] = {0.46f, 0.30f, 0.46f}, by[3] = {-0.18f, -0.28f, -0.38f};
  for (int k = 0; k < 3; ++k) {
    const bool on = (bt >> k) & 1;
    ring(bx[k], by[k], 0.0f, 0.075f, 0.08f, 0.08f, 0.09f, 0.5f);
    ring(bx[k], by[k], 0.070f, 0.079f, 1.0f, 0.74f, 0.42f, on ? 0.95f : 0.6f);
    if (on) ring(bx[k], by[k], 0.0f, 0.06f, 1.0f, 0.74f, 0.42f, 0.7f);
  }
  const float ax = bx[0], ay = by[0];  // boton A: flecha hacia arriba (salto)
  v.push_back({ax - 0.03f, ay - 0.02f, z, 1.0f, 0.74f, 0.42f, 0.95f});
  v.push_back({ax + 0.03f, ay - 0.02f, z, 1.0f, 0.74f, 0.42f, 0.95f});
  v.push_back({ax, ay + 0.035f, z, 1.0f, 0.74f, 0.42f, 0.95f});
  return v;
}

void VrHomeRoomScene::SetHandLandmarks(const float* points, int count) {
  std::lock_guard<std::mutex> lock(hand_mutex_);
  if (!points || count <= 0) {
    hand_landmarks_.clear();
    return;
  }
  hand_landmarks_.assign(points, points + count);
}

void VrHomeRoomScene::RenderEye(
    const Mat4& eye_view_matrix,
    const Mat4& eye_projection_matrix) {
  Mat4 view_proj = Mat4::Multiply(eye_projection_matrix, eye_view_matrix);
  const Mat4 mono_vp = Mat4::Multiply(
      eye_projection_matrix,
      Mat4::Multiply(eye_view_matrix, Mat4::Translation(-mono_off_.x, -mono_off_.y, -mono_off_.z)));
  std::vector<float> hand_points;
  {
    std::lock_guard<std::mutex> lock(hand_mutex_);
    hand_points = hand_landmarks_;
  }



  // Fondo: imagen de la cámara, fija al visor (solo cuando ya llegó una imagen)
  if (camera_texture_ready_) {
    Mat4 cam_view = Mat4::Translation(
        eye_view_matrix.m[12], eye_view_matrix.m[13], eye_view_matrix.m[14]);
    Mat4 cam_view_proj = Mat4::Multiply(eye_projection_matrix, cam_view);
    glDisable(GL_DEPTH_TEST);
    DrawTexturedPanel(
        textures_[kTexCamera], {0.0f, 0.0f, -1.2f}, 0.0f, 1.25f * kHandViewScale, 0.9f * kHandViewScale,
        false, false, 0.0f, cam_view_proj);
    glEnable(GL_DEPTH_TEST);
  }

  // Manos virtuales: prototipo inicial
  std::vector<ColorVertex> hands;
  auto line = [&](float x1, float y1, float x2, float y2) {
    hands.push_back({x1, y1, -1.2f, 0.3f, 0.85f, 1.0f, 1.0f});
    hands.push_back({x2, y2, -1.2f, 0.3f, 0.85f, 1.0f, 1.0f});
  };
  for (float side : {-1.0f, 1.0f}) {
    float cx = side * 0.32f;
    line(cx - 0.10f, -0.35f, cx + 0.10f, -0.35f);
    for (int i = 0; i < 5; ++i) {
      float x = cx + (i - 2) * 0.045f;
      float length = 0.12f + (2 - std::abs(i - 2)) * 0.035f;
      line(x, -0.35f, x, -0.35f + length);
    }
  }
  if (!camera_texture_ready_ && hand_points.size() < 63) DrawColoredMesh(hands, GL_LINES, view_proj);


  // 1. Habitación 3D completa de 360 grados
  if (mono_active_) {
    DrawColoredMesh(mono_room_, GL_TRIANGLES, mono_vp);
    DrawTexturedMesh(textures_[kTexLobbyScreen], lob_screen_, mono_vp, 0.0f);
    DrawColoredMesh(lob_keys_side_, GL_TRIANGLES, mono_vp);
    DrawTexturedMesh(textures_[kTexLobbyKeys], lob_keys_tex_, mono_vp, 0.0f);
    DrawTexturedMesh(textures_[kTexLobbyKeys], lob_keys_aim_, mono_vp, 0.7f);
    DrawTexturedMesh(textures_[kTexLobbyColor], cus_screen_, mono_vp, 0.0f);
  } else if (!camera_texture_ready_) {
    DrawColoredMesh(room_triangles_, GL_TRIANGLES, view_proj);
    glLineWidth(1.5f);
    DrawColoredMesh(room_grid_lines_, GL_LINES, view_proj);
  }

  // 2. Esculturas geométricas flotantes 3D alrededor de la sala (referencia espacial 360°)
  float bob = 0.08f * std::sin(elapsed_seconds_ * 1.6f);
  if (false)  DrawRotatingBeacon({-2.8f, -0.35f + bob, -3.2f}, 1.0f, elapsed_seconds_ * 0.8f, view_proj);
  if (false)  DrawRotatingBeacon({2.9f, -0.35f - bob, 2.7f}, 1.0f, -elapsed_seconds_ * 0.9f, view_proj);
  if (false)  DrawRotatingBeacon({-2.6f, -0.48f + bob, 3.1f}, 0.85f, elapsed_seconds_ * 1.1f, view_proj);

  if (target_demo_active_) {
    float targetScale = (hovered_button_id_ == 999) ? 1.45f : 1.15f;
    DrawRotatingBeacon(target_orb_pos_, targetScale, elapsed_seconds_ * 2.2f, view_proj);
  }

  // Blancos del juego
  for (const auto& t : game_targets_) {
    if (!t.alive) continue;
    float s = 1.3f * std::min(1.0f, t.age / 0.2f);
    if (t.pop >= 0.0f) s = 1.3f * (1.0f + t.pop * 4.0f);
    DrawRotatingBeacon(t.pos, s, elapsed_seconds_ * 2.0f + t.age * 3.0f, view_proj);
  }

  if (chess_active_) {
    DrawColoredMesh(chess_mesh_, GL_TRIANGLES, view_proj);
    int bs = kTexCsYourTurn;
    if (chess_status_ == chess::kCheckmate) bs = (chess_state_.side == (chess_player_white_ ? 0 : 1)) ? kTexCsLose : kTexCsWin;
    else if (chess_status_ != chess::kOngoing) bs = kTexCsDraw;
    else if (chess_bot_state_.load() != 0) bs = kTexCsThinking;
    else if (chess_in_check_) bs = kTexCsCheck;
    DrawTexturedPanel(textures_[bs], ChessBannerPos(), menu_yaw_, 0.32f, 0.046f, false, false, 0.0f, view_proj);
    DrawTexturedPanel(textures_[kTexCsExit], ChessExitPos(), menu_yaw_, 0.15f, 0.054f, chess_hover_ == 100, false,
                      std::clamp(hover_dwell_seconds_ / 0.6f, 0.0f, 1.0f), view_proj);
  }
  if (mono_active_) {
    const float sway = 0.25f * std::sin(elapsed_seconds_ * 0.7f);
    const float breathe = 1.0f + 0.012f * std::sin(elapsed_seconds_ * 2.2f);
    const lobby::V3 mp = lobby::MonkeyPos();
    const Mat4 model = Mat4::Multiply(
        Mat4::Translation(mp.x, mp.y + 0.03f * std::sin(elapsed_seconds_ * 1.3f), mp.z),
        Mat4::Multiply(Mat4::RotationY(elapsed_seconds_ * 0.6f + sway), Mat4::Scale(1.5f, 1.5f * breathe, 1.5f)));
    if (mono_off_.x > 6.0f) DrawColoredMesh(mono_monkey_, GL_TRIANGLES, Mat4::Multiply(mono_vp, model));  // personaje en el tubo
    if (mono_off_.x > 6.0f || mono_off_.z > 6.0f) {  // vidrio de los tubos
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glDepthMask(GL_FALSE);
      DrawColoredMesh(lob_glass_, GL_TRIANGLES, mono_vp);
      glDepthMask(GL_TRUE);
      glDisable(GL_BLEND);
    }
    DrawColoredMesh(mono_dyn_, GL_TRIANGLES, view_proj);
    DrawColoredMesh(mono_torso_, GL_TRIANGLES, Mat4::Multiply(view_proj, mono_torso_model_));
    DrawTexturedPanel(textures_[kTexCsExit], mono_exit_pos_, mono_yaw_, 0.20f, 0.073f, mono_hover_exit_, false, 0.0f, view_proj);
    {
      const std::vector<ColorVertex> hud = BuildMonoHud();
      const Mat4 hud_vp = Mat4::Multiply(
          eye_projection_matrix, Mat4::Translation(eye_view_matrix.m[12], eye_view_matrix.m[13], eye_view_matrix.m[14]));
      glDisable(GL_DEPTH_TEST);
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      DrawColoredMesh(hud, GL_TRIANGLES, hud_vp);
      glDisable(GL_BLEND);
      glEnable(GL_DEPTH_TEST);
    }
  }
  if (web_active_) {
    DrawTexturedPanel(textures_[kTexWebPage], WebPoint(0.0f, 0.0f), web_yaw_, kWebPageW * web_scale_, kWebPageH * web_scale_, false, false, 0.0f, view_proj);
    DrawTexturedPanel(textures_[kTexWebBar], WebPoint(0.0f, kWebBarY), web_yaw_, kWebPageW * web_scale_, kWebBarH * web_scale_, false, false, 0.0f, view_proj);
    DrawTexturedPanel(textures_[kTexWebKeys], WebPoint(0.0f, kWebKeysY), web_yaw_, kWebKeysW * web_scale_, kWebKeysH * web_scale_, false, false, 0.0f, view_proj);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawColoredMesh(web_mesh_, GL_TRIANGLES, view_proj);
    glDisable(GL_BLEND);
  }
  const bool menu_visible = !game_active_ && game_over_timer_ <= 0.0f && !chess_active_ && !web_active_ && !mono_active_;
  if (menu_visible) {
  // 5. Botones interactivos flotantes 3D
  const float dwell = std::clamp(hover_dwell_seconds_ / kDwellSelectSeconds, 0.0f, 1.0f);
  const float ms_r = menu_scale_ * kMenuBase;
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  DrawTexturedPanel(textures_[kTexMenuBack], MenuToWorld(0.0f, -0.01f, -0.03f), menu_yaw_,
                    2.04f * ms_r, 1.30f * ms_r, false, false, 0.0f, view_proj);
  DrawTexturedPanel(textures_[kTexHandle], MenuToWorld(0.0f, -0.78f, 0.0f), menu_yaw_,
                    0.60f * ms_r, 0.07f * ms_r, grabbing_, false, 0.0f, view_proj);
  glDisable(GL_BLEND);
  for (const auto& btn : buttons_) {
    if (!btn.visible) continue;
    bool hovered = (btn.id == hovered_button_id_);
    DrawTexturedPanel(
        textures_[btn.texture_slot],
        MenuToWorld(btn.base_position.x, btn.base_position.y, 0.0f),
        menu_yaw_ + btn.yaw_radians,
        btn.width * ms_r,
        btn.height * ms_r,
        hovered,
        btn.selected,
        hovered ? dwell : 0.0f,
        view_proj);
  }

  }  // fin del menú

  // 6. Puntero 3D de mirada (retícula)


  // Manos reales (MediaPipe): fijas al visor y dibujadas al final, encima de todo
  if (hand_points.size() >= 63 && camera_texture_ready_ && !mono_active_) {
    const int bones[][2] = {
      {0,1},{1,2},{2,3},{3,4},
      {0,5},{5,6},{6,7},{7,8},
      {5,9},{9,10},{10,11},{11,12},
      {9,13},{13,14},{14,15},{15,16},
      {13,17},{17,18},{18,19},{19,20}
    };
    std::vector<ColorVertex> hand_lines;
    for (size_t base = 0; base + 62 < hand_points.size(); base += 63) {
      for (const auto& bone : bones) {
        for (int endpoint : {bone[0], bone[1]}) {
          size_t i = base + endpoint * 3;
          float x = (hand_points[i] - 0.5f) * 1.25f * kHandViewScale;
          float y = (0.5f - hand_points[i + 1]) * 0.9f * kHandViewScale;
          float z = -1.2f - hand_points[i + 2] * 0.2f;
          hand_lines.push_back({x, y, z, 0.25f, 0.85f, 1.0f, 1.0f});
        }
      }
    }
    Mat4 hand_view = Mat4::Translation(
        eye_view_matrix.m[12], eye_view_matrix.m[13], eye_view_matrix.m[14]);
    Mat4 hand_view_proj = Mat4::Multiply(eye_projection_matrix, hand_view);
    glDisable(GL_DEPTH_TEST);
    glLineWidth(5.0f);
    DrawColoredMesh(hand_lines, GL_LINES, hand_view_proj);
    glEnable(GL_DEPTH_TEST);
  }

  // Manos 3D dentro de la habitación (cuando no se muestra la cámara de fondo)
  if (hand_points.size() >= 63 && !camera_texture_ready_ && !mono_active_) {
    constexpr float kHFov = 65.0f * 3.14159265f / 180.0f;  // campo de visión horizontal de la cámara
    constexpr float kAspect = 0.75f;                       // alto / ancho de la imagen (640x480)
    constexpr float kPalmWidthM = 0.08f;                   // ancho real de la palma, en metros
    const float tan_half = std::tan(kHFov * 0.5f);
    const int bones3d[][2] = {
      {0,1},{1,2},{2,3},{3,4},
      {0,5},{5,6},{6,7},{7,8},
      {5,9},{9,10},{10,11},{11,12},
      {9,13},{13,14},{14,15},{15,16},
      {13,17},{17,18},{18,19},{19,20},
      {5,9},{9,13},{13,17}
    };
    std::vector<ColorVertex> tris;
    auto add_tri = [&](const float* a, const float* b, const float* c3, float r, float g, float bl) {
      const float* p[3] = {a, b, c3};
      for (int q = 0; q < 3; ++q) tris.push_back({p[q][0], p[q][1], p[q][2], r, g, bl, 1.0f});
    };
    auto add_beam = [&](const float* a, const float* b, float radius, float r, float g, float bl) {
      float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
      float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
      if (len < 1e-5f) return;
      for (int q = 0; q < 3; ++q) d[q] /= len;
      float aux[3] = {0.0f, 1.0f, 0.0f};
      if (std::fabs(d[1]) > 0.9f) { aux[0] = 1.0f; aux[1] = 0.0f; }
      float u[3] = {d[1] * aux[2] - d[2] * aux[1], d[2] * aux[0] - d[0] * aux[2], d[0] * aux[1] - d[1] * aux[0]};
      float ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
      for (int q = 0; q < 3; ++q) u[q] /= ul;
      float v[3] = {d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]};
      const float su[4] = {1.0f, -1.0f, -1.0f, 1.0f};
      const float sv[4] = {1.0f, 1.0f, -1.0f, -1.0f};
      float pa[4][3];
      float pb[4][3];
      for (int q = 0; q < 4; ++q) {
        for (int m = 0; m < 3; ++m) {
          float off = (su[q] * u[m] + sv[q] * v[m]) * radius;
          pa[q][m] = a[m] + off;
          pb[q][m] = b[m] + off;
        }
      }
      for (int q = 0; q < 4; ++q) {
        int n = (q + 1) % 4;
        float shade = 0.55f + 0.15f * static_cast<float>(q);
        add_tri(pa[q], pa[n], pb[q], r * shade, g * shade, bl * shade);
        add_tri(pa[n], pb[n], pb[q], r * shade, g * shade, bl * shade);
      }
    };

    for (size_t base = 0; base + 62 < hand_points.size(); base += 63) {
      const float* lm = &hand_points[base];
      float dx = lm[17 * 3 + 0] - lm[5 * 3 + 0];
      float dy = (lm[17 * 3 + 1] - lm[5 * 3 + 1]) * kAspect;
      float palm = std::sqrt(dx * dx + dy * dy);
      if (palm < 0.02f) continue;
      float dist = std::clamp(kPalmWidthM / (palm * 2.0f * tan_half), 0.2f, 1.2f);
      float wm = 2.0f * dist * tan_half;
      float pts[21][3];
      for (int j = 0; j < 21; ++j) {
        pts[j][0] = (lm[j * 3 + 0] - 0.5f) * wm;
        pts[j][1] = (0.5f - lm[j * 3 + 1]) * wm * kAspect;
        pts[j][2] = -(dist + lm[j * 3 + 2] * wm);
      }
      if (!game_active_) {  // durante el juego se dibuja el arma en vez de la mano
        for (const auto& bone : bones3d) {
          add_beam(pts[bone[0]], pts[bone[1]], 0.006f, 0.25f, 0.85f, 1.0f);
        }
        for (int j = 0; j < 21; ++j) {
          float lo[3] = {pts[j][0], pts[j][1] - 0.005f, pts[j][2]};
          float hi[3] = {pts[j][0], pts[j][1] + 0.005f, pts[j][2]};
          add_beam(lo, hi, 0.011f, 1.0f, 1.0f, 1.0f);
        }
      }
    }

    {
      Vec3 ray_tip = ray_tip_head_;
      Vec3 ray_dir = ray_dir_head_;
      if (hand_ray_active_ && ray_valid_) {
        float a3[3] = {ray_tip.x, ray_tip.y, ray_tip.z};
        float len = game_active_ ? 0.3f : 0.2f;  // menu_len
        float b3[3] = {ray_tip.x + ray_dir.x * len, ray_tip.y + ray_dir.y * len, ray_tip.z + ray_dir.z * len};
        (void)b3;

        if (game_active_) {
          // Pistola: la boca del cañón está en la punta del índice y apunta por el rayo
          Vec3 f = ray_dir;
          Vec3 uu = gun_up_head_ - f * Vec3::Dot(gun_up_head_, f);
          if (uu.Length() < 1e-3f) uu = Vec3(0.0f, 0.0f, 1.0f) - f * f.z;
          uu = uu.Normalized();
          Vec3 rr = Vec3::Cross(f, uu).Normalized();
          const float kick = std::clamp(game_flash_ / 0.12f, 0.0f, 1.0f);
          auto local = [&](float lx, float ly, float lz) {
            ly += 0.010f * kick;
            lz -= 0.030f * kick;
            return Vec3(ray_tip.x + rr.x * lx + uu.x * ly + f.x * lz,
                        ray_tip.y + rr.y * lx + uu.y * ly + f.y * lz,
                        ray_tip.z + rr.z * lx + uu.z * ly + f.z * lz);
          };
          auto add_box = [&](float cx, float cy, float cz, float hx, float hy, float hz,
                             float r, float g, float bl) {
            float c[8][3];
            for (int q = 0; q < 8; ++q) {
              Vec3 p = local(cx + ((q & 1) ? hx : -hx), cy + ((q & 2) ? hy : -hy), cz + ((q & 4) ? hz : -hz));
              c[q][0] = p.x;
              c[q][1] = p.y;
              c[q][2] = p.z;
            }
            static const int faces[6][4] = {{0,1,3,2},{4,5,7,6},{0,1,5,4},{2,3,7,6},{0,2,6,4},{1,3,7,5}};
            static const float shade[6] = {0.7f, 0.55f, 0.95f, 0.6f, 0.8f, 0.65f};
            for (int q = 0; q < 6; ++q) {
              const int* fc = faces[q];
              add_tri(c[fc[0]], c[fc[1]], c[fc[2]], r * shade[q], g * shade[q], bl * shade[q]);
              add_tri(c[fc[0]], c[fc[2]], c[fc[3]], r * shade[q], g * shade[q], bl * shade[q]);
            }
          };
          static const float kGunParts[][9] = {
              {0, 0, -0.010f, 0.007f, 0.008f, 0.012f, 0.10f, 0.10f, 0.11f},
              {0, 0.001f, -0.092f, 0.0135f, 0.019f, 0.083f, 0.40f, 0.42f, 0.46f},
              {0, 0.021f, -0.090f, 0.004f, 0.002f, 0.070f, 0.68f, 0.70f, 0.75f},
              {0, 0.027f, -0.012f, 0.002f, 0.006f, 0.003f, 0.95f, 0.95f, 0.95f},
              {0, 0.026f, -0.168f, 0.008f, 0.005f, 0.004f, 0.12f, 0.12f, 0.13f},
              {0, -0.026f, -0.090f, 0.0125f, 0.008f, 0.082f, 0.14f, 0.14f, 0.15f},
              {0, -0.047f, -0.070f, 0.003f, 0.012f, 0.002f, 0.14f, 0.14f, 0.15f},
              {0, -0.058f, -0.098f, 0.003f, 0.002f, 0.030f, 0.14f, 0.14f, 0.15f},
              {0, 0.014f, -0.186f, 0.004f, 0.007f, 0.004f, 0.30f, 0.30f, 0.33f},
              {0, -0.148f, -0.176f, 0.0145f, 0.004f, 0.021f, 0.36f, 0.37f, 0.41f}};
          for (const auto& gp : kGunParts) {
            add_box(gp[0], gp[1], gp[2], gp[3], gp[4], gp[5], gp[6], gp[7], gp[8]);
          }
          for (int sr = 0; sr < 4; ++sr) {
            add_box(0.0f, 0.001f, -0.158f + 0.010f * sr, 0.0145f, 0.017f, 0.0025f, 0.17f, 0.17f, 0.19f);
          }
          for (int gi = 0; gi < 4; ++gi) {
            add_box(0.0f, -0.045f - 0.022f * gi, -0.150f - 0.007f * gi, 0.0135f, 0.012f, 0.0185f, 0.11f, 0.10f, 0.10f);
          }
          add_box(0.0f, -0.043f, -0.097f - 0.004f * kick, 0.003f, 0.009f, 0.0025f, 0.72f, 0.72f, 0.75f);
          if (game_flash_ > 0.0f) {
            add_box(0.0f, 0.0f, 0.050f, 0.034f, 0.004f, 0.032f, 1.0f, 0.75f, 0.2f);
            add_box(0.0f, 0.0f, 0.050f, 0.004f, 0.034f, 0.032f, 1.0f, 0.75f, 0.2f);
            add_box(0.0f, 0.0f, 0.040f, 0.012f, 0.012f, 0.022f, 1.0f, 1.0f, 0.85f);
            float tl = std::clamp(reticle_distance_, 0.5f, 4.0f);
            float b4[3] = {ray_tip.x + ray_dir.x * tl, ray_tip.y + ray_dir.y * tl, ray_tip.z + ray_dir.z * tl};
            add_beam(a3, b4, 0.004f, 1.0f, 0.9f, 0.3f);
          }
        }
      }
    }

    if (!tris.empty()) {
      Mat4 hand3_view = Mat4::Translation(
          eye_view_matrix.m[12], eye_view_matrix.m[13], eye_view_matrix.m[14]);
      Mat4 hand3_view_proj = Mat4::Multiply(eye_projection_matrix, hand3_view);
      if (chess_active_ || web_active_) glDisable(GL_DEPTH_TEST); else glEnable(GL_DEPTH_TEST);
      DrawColoredMesh(tris, GL_TRIANGLES, hand3_view_proj);
      glEnable(GL_DEPTH_TEST);
    }
  }

  // Marcador del juego (fijo al visor): puntos arriba, barra de tiempo debajo
  if (game_active_ || game_over_timer_ > 0.0f) {
    Mat4 hud_view = Mat4::Translation(
        eye_view_matrix.m[12], eye_view_matrix.m[13], eye_view_matrix.m[14]);
    Mat4 hud_vp = Mat4::Multiply(eye_projection_matrix, hud_view);
    std::vector<ColorVertex> hud;
    auto add_line = [&](float x1, float y1, float x2, float y2, float r, float g, float b) {
      hud.push_back({x1, y1, -1.0f, r, g, b, 1.0f});
      hud.push_back({x2, y2, -1.0f, r, g, b, 1.0f});
    };
    auto add_digit = [&](int digit, float x0, float y0, float w, float h, float r, float g, float b) {
      static const int masks[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
      static const float seg[7][4] = {
          {0, 1, 1, 1}, {1, 1, 1, 0.5f}, {1, 0.5f, 1, 0}, {0, 0, 1, 0},
          {0, 0.5f, 0, 0}, {0, 1, 0, 0.5f}, {0, 0.5f, 1, 0.5f}};
      for (int q = 0; q < 7; ++q) {
        if (masks[digit] & (1 << q)) {
          add_line(x0 + seg[q][0] * w, y0 + seg[q][1] * h, x0 + seg[q][2] * w, y0 + seg[q][3] * h, r, g, b);
        }
      }
    };
    auto add_number = [&](int value, float cx, float y0, float w, float h, float r, float g, float b) {
      int digits[6];
      int n = 0;
      if (value <= 0) digits[n++] = 0;
      while (value > 0 && n < 6) {
        digits[n++] = value % 10;
        value /= 10;
      }
      float gap = w * 0.5f;
      float total = n * w + (n - 1) * gap;
      float x = cx - total * 0.5f;
      for (int q = n - 1; q >= 0; --q) {
        add_digit(digits[q], x, y0, w, h, r, g, b);
        x += w + gap;
      }
    };
    if (game_active_) {
      add_number(game_score_, 0.0f, 0.30f, 0.05f, 0.09f, 0.3f, 0.9f, 1.0f);
      float frac = std::clamp(game_time_left_ / 45.0f, 0.0f, 1.0f);
      add_line(-0.25f, 0.26f, -0.25f + 0.5f * frac, 0.26f, 1.0f - frac, frac, 0.2f);
    } else {
      add_number(game_score_, 0.0f, -0.12f, 0.16f, 0.30f, 1.0f, 0.85f, 0.2f);
    }
    glDisable(GL_DEPTH_TEST);
    glLineWidth(5.0f);
    DrawColoredMesh(hud, GL_LINES, hud_vp);
    glEnable(GL_DEPTH_TEST);
  }
}

}  // namespace vros
