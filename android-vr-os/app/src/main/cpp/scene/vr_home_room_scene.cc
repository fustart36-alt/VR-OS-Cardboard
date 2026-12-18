#include "scene/vr_home_room_scene.h"

#include <android/log.h>
#include <algorithm>
#include <cmath>

#define LOG_TAG "VROS_SCENE"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace vros {

namespace {

constexpr float kPi = 3.1415926535f;
constexpr float kDwellSelectSeconds = 1.15f;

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

}  // namespace

VrHomeRoomScene::VrHomeRoomScene() {
  BuildRoomGeometry();
  BuildFloatingMenuLayout();
}

VrHomeRoomScene::~VrHomeRoomScene() {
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
}

void VrHomeRoomScene::BuildRoomGeometry() {
  room_triangles_.clear();
  room_grid_lines_.clear();
  beacon_triangles_.clear();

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

  // Panel central de navegación (2 columnas x 3 filas flotando frente al usuario a z = -2.55 m)
  const float colLeftX = -0.44f;
  const float colRightX = 0.26f;
  const float baseZ = -2.55f;

  buttons_.push_back({
      1, kTexBtnHome, {colLeftX, 0.24f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, true, VrSystemAction::kSectionChanged, VrMenuSection::kHome, true, false});

  buttons_.push_back({
      2, kTexBtnGames, {colRightX, 0.24f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, false, VrSystemAction::kSectionChanged, VrMenuSection::kGames, true, false});

  buttons_.push_back({
      3, kTexBtnApps, {colLeftX, -0.06f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, false, VrSystemAction::kSectionChanged, VrMenuSection::kApps, true, false});

  buttons_.push_back({
      4, kTexBtnVrSettings, {colRightX, -0.06f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, false, VrSystemAction::kSectionChanged, VrMenuSection::kVrSettings, true, false});

  buttons_.push_back({
      5, kTexBtnRecenter, {colLeftX, -0.36f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, false, VrSystemAction::kRecenterHead, VrMenuSection::kHome, false, false});

  buttons_.push_back({
      6, kTexBtnScanQr, {colRightX, -0.36f, baseZ}, 0.0f, 0.62f, 0.24f,
      true, false, VrSystemAction::kScanCardboardQr, VrMenuSection::kVrSettings, false, false});

  // Ala contextual derecha (inclinada 24° hacia el usuario) para ajustes de IPD / escala / demo 3D
  const float wingYaw = -24.0f * kPi / 180.0f;
  const Vec3 wingRight{std::cos(wingYaw), 0.0f, -std::sin(wingYaw)};
  const Vec3 wingCenter{1.26f, -0.18f, -2.18f};

  buttons_.push_back({
      10, kTexActionLeft, wingCenter + wingRight * (-0.23f) + Vec3{0.0f, 0.16f, 0.0f},
      wingYaw, 0.40f, 0.22f, false, false, VrSystemAction::kIpdDecrease,
      VrMenuSection::kVrSettings, false, false});

  buttons_.push_back({
      11, kTexActionRight, wingCenter + wingRight * (0.23f) + Vec3{0.0f, 0.16f, 0.0f},
      wingYaw, 0.40f, 0.22f, false, false, VrSystemAction::kIpdIncrease,
      VrMenuSection::kVrSettings, false, false});

  buttons_.push_back({
      12, kTexActionScaleMinus, wingCenter + wingRight * (-0.23f) + Vec3{0.0f, -0.12f, 0.0f},
      wingYaw, 0.40f, 0.22f, false, false, VrSystemAction::kScaleDecrease,
      VrMenuSection::kVrSettings, false, false});

  buttons_.push_back({
      13, kTexActionScalePlus, wingCenter + wingRight * (0.23f) + Vec3{0.0f, -0.12f, 0.0f},
      wingYaw, 0.40f, 0.22f, false, false, VrSystemAction::kScaleIncrease,
      VrMenuSection::kVrSettings, false, false});

  buttons_.push_back({
      14, kTexActionReset, wingCenter + Vec3{0.0f, -0.40f, 0.0f},
      wingYaw, 0.86f, 0.22f, false, false, VrSystemAction::kResetCalibration,
      VrMenuSection::kVrSettings, false, false});

  // Botón de demostración espacial en Biblioteca de juegos
  buttons_.push_back({
      15, kTexActionReset, wingCenter + Vec3{0.0f, -0.22f, 0.0f},
      wingYaw, 0.86f, 0.24f, false, false, VrSystemAction::kNone,
      VrMenuSection::kGames, false, true});

  UpdateWingButtonVisibility();
}

void VrHomeRoomScene::UpdateWingButtonVisibility() {
  for (auto& btn : buttons_) {
    if (btn.changes_section) {
      btn.selected = (btn.target_section == active_section_);
    }
    if (btn.id >= 10 && btn.id <= 14) {
      btn.visible = (active_section_ == VrMenuSection::kVrSettings);
    }
    if (btn.id == 15) {
      btn.visible = (active_section_ == VrMenuSection::kGames);
    }
  }
}

void VrHomeRoomScene::SetMenuScale(float scale) {
  menu_scale_ = std::clamp(scale, 0.75f, 1.35f);
}

void VrHomeRoomScene::NavigateBackToHome() {
  active_section_ = VrMenuSection::kHome;
  UpdateWingButtonVisibility();
}

VrSystemAction VrHomeRoomScene::Update(
    float dt_seconds,
    const GazeRay& gaze_ray,
    bool trigger_pressed) {
  elapsed_seconds_ += dt_seconds;
  last_gaze_ray_ = gaze_ray;

  // Buscar el botón 3D más cercano intersectado por el rayo de la mirada
  int32_t hit_id = -1;
  float nearest_dist = 999.0f;
  FloatingButton3D* hit_button = nullptr;

  for (auto& btn : buttons_) {
    if (!btn.visible) continue;
    Vec3 scaled_pos{
        btn.base_position.x * menu_scale_,
        btn.base_position.y * menu_scale_,
        btn.base_position.z};
    Vec3 right_axis{std::cos(btn.yaw_radians), 0.0f, -std::sin(btn.yaw_radians)};
    Vec3 up_axis{0.0f, 1.0f, 0.0f};
    float dist = 0.0f;
    if (IntersectRayQuad(
            gaze_ray,
            scaled_pos,
            right_axis,
            up_axis,
            btn.width * menu_scale_ * 0.5f,
            btn.height * menu_scale_ * 0.5f,
            &dist)) {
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
    Vec3 to_orb = target_orb_pos_ - gaze_ray.origin;
    float proj = Vec3::Dot(to_orb, gaze_ray.direction);
    if (proj > 0.2f && proj < nearest_dist) {
      Vec3 closest = gaze_ray.origin + gaze_ray.direction * proj;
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

  const bool activated =
      (hit_id != -1) &&
      (trigger_pressed || (!dwell_consumed_ && hover_dwell_seconds_ >= kDwellSelectSeconds));

  if (!activated) {
    return VrSystemAction::kNone;
  }

  dwell_consumed_ = true;
  hover_dwell_seconds_ = 0.0f;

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
    if (hit_button->toggles_target_demo) {
      target_demo_active_ = !target_demo_active_;
      return VrSystemAction::kSectionChanged;
    }
    if (hit_button->changes_section) {
      active_section_ = hit_button->target_section;
      UpdateWingButtonVisibility();
      return VrSystemAction::kSectionChanged;
    }
    return hit_button->system_action;
  }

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
  float hover_pop = hovered ? 0.08f : 0.0f;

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
  Vec3 center = last_gaze_ray_.origin + last_gaze_ray_.direction * reticle_distance_;
  Vec3 forward = (last_gaze_ray_.origin - center).Normalized();
  Vec3 world_up{0.0f, 1.0f, 0.0f};
  if (std::fabs(Vec3::Dot(forward, world_up)) > 0.98f) {
    world_up = {0.0f, 0.0f, 1.0f};
  }
  Vec3 right = Vec3::Cross(world_up, forward).Normalized();
  Vec3 up = Vec3::Cross(forward, right).Normalized();

  const bool is_hovering = (hovered_button_id_ != -1);
  const float dwell = std::clamp(hover_dwell_seconds_ / kDwellSelectSeconds, 0.0f, 1.0f);
  const float radius = (is_hovering ? 0.036f : 0.017f) * (reticle_distance_ / 2.4f);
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
  std::vector<float> hand_points;
  {
    std::lock_guard<std::mutex> lock(hand_mutex_);
    hand_points = hand_landmarks_;
  }

  if (hand_points.size() >= 63) {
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
          float x = (hand_points[i] - 0.5f) * 1.25f;
          float y = (0.5f - hand_points[i + 1]) * 0.9f;
          float z = -1.2f - hand_points[i + 2] * 0.2f;
          hand_lines.push_back({x, y, z, 0.25f, 0.85f, 1.0f, 1.0f});
        }
      }
    }
    DrawColoredMesh(hand_lines, GL_LINES, view_proj);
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
  DrawColoredMesh(hands, GL_LINES, view_proj);


  // 1. Habitación 3D completa de 360 grados
  DrawColoredMesh(room_triangles_, GL_TRIANGLES, view_proj);
  glLineWidth(1.5f);
  DrawColoredMesh(room_grid_lines_, GL_LINES, view_proj);

  // 2. Esculturas geométricas flotantes 3D alrededor de la sala (referencia espacial 360°)
  float bob = 0.08f * std::sin(elapsed_seconds_ * 1.6f);
  DrawRotatingBeacon({-2.8f, -0.35f + bob, -3.2f}, 1.0f, elapsed_seconds_ * 0.8f, view_proj);
  DrawRotatingBeacon({2.9f, -0.35f - bob, 2.7f}, 1.0f, -elapsed_seconds_ * 0.9f, view_proj);
  DrawRotatingBeacon({-2.6f, -0.48f + bob, 3.1f}, 0.85f, elapsed_seconds_ * 1.1f, view_proj);

  if (target_demo_active_) {
    float targetScale = (hovered_button_id_ == 999) ? 1.45f : 1.15f;
    DrawRotatingBeacon(target_orb_pos_, targetScale, elapsed_seconds_ * 2.2f, view_proj);
  }

  // 3. Cabecera flotante del menú 3D
  DrawTexturedPanel(
      textures_[kTexHeader],
      {-0.09f * menu_scale_, 0.62f * menu_scale_, -2.55f},
      0.0f,
      1.36f * menu_scale_,
      0.28f * menu_scale_,
      false,
      false,
      0.0f,
      view_proj);

  // 4. Tarjeta informativa en el ala contextual derecha (inclinada 24° hacia el usuario)
  const float wingYaw = -24.0f * kPi / 180.0f;
  DrawTexturedPanel(
      textures_[kTexInfoCard],
      {1.26f * menu_scale_, 0.44f * menu_scale_, -2.18f},
      wingYaw,
      0.92f * menu_scale_,
      0.56f * menu_scale_,
      false,
      false,
      0.0f,
      view_proj);

  // 5. Botones interactivos flotantes 3D
  const float dwell = std::clamp(hover_dwell_seconds_ / kDwellSelectSeconds, 0.0f, 1.0f);
  for (const auto& btn : buttons_) {
    if (!btn.visible) continue;
    bool hovered = (btn.id == hovered_button_id_);
    Vec3 scaled_pos{
        btn.base_position.x * menu_scale_,
        btn.base_position.y * menu_scale_,
        btn.base_position.z};
    DrawTexturedPanel(
        textures_[btn.texture_slot],
        scaled_pos,
        btn.yaw_radians,
        btn.width * menu_scale_,
        btn.height * menu_scale_,
        hovered,
        btn.selected,
        hovered ? dwell : 0.0f,
        view_proj);
  }

  // 6. Puntero 3D de mirada (retícula)
  DrawGazeReticle(view_proj);
}

}  // namespace vros
