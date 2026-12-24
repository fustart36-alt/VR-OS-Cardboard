#include "engine/cardboard_vr_engine.h"

#include <android/log.h>
#include <algorithm>
#include <ctime>

#define LOG_TAG "VROS_ENGINE"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace vros {

namespace {

constexpr float kZNear = 0.1f;
constexpr float kZFar = 100.0f;
// Predicción estándar recomendada por Google Cardboard SDK (50 ms) para reducir latencia visual.
constexpr int64_t kPredictionTimeWithoutVsyncNanos = 50000000L;

GLuint CompileSepShader(GLenum type, const char* src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[256];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    LOGE("Shader de separacion: %s", log);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

}  // namespace

CardboardVrEngine::CardboardVrEngine(JavaVM* vm, jobject activity) {
  Cardboard_initializeAndroid(vm, activity);
  head_tracker_ = CardboardHeadTracker_create();
  home_scene_ = std::make_unique<VrHomeRoomScene>();
  active_experience_ = home_scene_.get();
  LOGI("CardboardVrEngine inicializado con Google Cardboard SDK oficial.");
}

CardboardVrEngine::~CardboardVrEngine() {
  GLTeardownFramebuffer();
  if (home_scene_) {
    home_scene_->ReleaseGl();
  }
  if (distortion_renderer_ != nullptr) {
    CardboardDistortionRenderer_destroy(distortion_renderer_);
    distortion_renderer_ = nullptr;
  }
}

void CardboardVrEngine::OnSurfaceCreated() {
  sep_texture_ = 0;
  sep_texture_w_ = 0;
  sep_texture_h_ = 0;
  sep_program_ = 0;
  sep_failed_ = false;
  sep_fbo_ = 0;
  sep_route_ = 0;
  sep_tex_rgba_ = false;
  CardboardOpenGlEsDistortionRendererConfig config{};
  config.texture_type = kGlTexture2D;
  distortion_renderer_ = CardboardOpenGlEs2DistortionRenderer_create(&config);

  if (active_experience_ != nullptr) {
    active_experience_->InitializeGl();
  }

  screen_params_changed_ = true;
  device_params_changed_ = true;
  last_frame_time_ns_ = GetBootTimeNanos();
}

void CardboardVrEngine::OnSurfaceChanged(int width, int height) {
  screen_width_ = width;
  screen_height_ = height;
  screen_params_changed_ = true;
}

void CardboardVrEngine::GLSetupFramebuffer() {
  GLTeardownFramebuffer();
  if (screen_width_ <= 0 || screen_height_ <= 0) return;

  glGenTextures(1, &color_texture_);
  glBindTexture(GL_TEXTURE_2D, color_texture_);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(
      GL_TEXTURE_2D,
      0,
      GL_RGBA,
      screen_width_,
      screen_height_,
      0,
      GL_RGBA,
      GL_UNSIGNED_BYTE,
      nullptr);

  glGenRenderbuffers(1, &depth_renderbuffer_);
  glBindRenderbuffer(GL_RENDERBUFFER, depth_renderbuffer_);
  glRenderbufferStorage(
      GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, screen_width_, screen_height_);

  glGenFramebuffers(1, &framebuffer_);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glFramebufferTexture2D(
      GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_texture_, 0);
  glFramebufferRenderbuffer(
      GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_renderbuffer_);

  GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    LOGE("Framebuffer estereoscópico incompleto: 0x%x", status);
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glBindRenderbuffer(GL_RENDERBUFFER, 0);

  // Descripciones de textura para ojo izquierdo (0..0.5) y ojo derecho (0.5..1.0)
  left_eye_tex_desc_.texture = color_texture_;
  left_eye_tex_desc_.left_u = 0.0f;
  left_eye_tex_desc_.right_u = 0.5f;
  left_eye_tex_desc_.top_v = 1.0f;
  left_eye_tex_desc_.bottom_v = 0.0f;

  right_eye_tex_desc_.texture = color_texture_;
  right_eye_tex_desc_.left_u = 0.5f;
  right_eye_tex_desc_.right_u = 1.0f;
  right_eye_tex_desc_.top_v = 1.0f;
  right_eye_tex_desc_.bottom_v = 0.0f;
}

void CardboardVrEngine::GLTeardownFramebuffer() {
  if (framebuffer_ != 0) {
    glDeleteFramebuffers(1, &framebuffer_);
    framebuffer_ = 0;
  }
  if (color_texture_ != 0) {
    glDeleteTextures(1, &color_texture_);
    color_texture_ = 0;
  }
  if (depth_renderbuffer_ != 0) {
    glDeleteRenderbuffers(1, &depth_renderbuffer_);
    depth_renderbuffer_ = 0;
  }
}

void CardboardVrEngine::UpdateDeviceParamsIfNeeded() {
  int change_count = CardboardQrCode_getDeviceParamsChangedCount();
  if (change_count != last_device_params_change_count_) {
    last_device_params_change_count_ = change_count;
    device_params_changed_ = true;
  }

  if (!screen_params_changed_ && !device_params_changed_) {
    return;
  }
  if (screen_width_ <= 0 || screen_height_ <= 0 || distortion_renderer_ == nullptr) {
    return;
  }

  GLSetupFramebuffer();

  uint8_t* encoded_params = nullptr;
  int params_size = 0;
  bool must_destroy_params = false;

  CardboardQrCode_getSavedDeviceParams(&encoded_params, &params_size);
  if (encoded_params != nullptr && params_size > 0) {
    has_saved_qr_profile_ = true;
    must_destroy_params = true;
  } else {
    // Perfil oficial Cardboard V1 por defecto hasta que el usuario escanee el QR de sus lentes
    CardboardQrCode_getCardboardV1DeviceParams(&encoded_params, &params_size);
    has_saved_qr_profile_ = false;
    must_destroy_params = false;
  }

  if (lens_distortion_ != nullptr) {
    CardboardLensDistortion_destroy(lens_distortion_);
    lens_distortion_ = nullptr;
  }

  lens_distortion_ = CardboardLensDistortion_create(
      encoded_params, params_size, screen_width_, screen_height_);

  if (must_destroy_params && encoded_params != nullptr) {
    CardboardQrCode_destroy(encoded_params);
  }

  CardboardMesh left_mesh{};
  CardboardMesh right_mesh{};
  CardboardLensDistortion_getDistortionMesh(lens_distortion_, kLeft, &left_mesh);
  CardboardLensDistortion_getDistortionMesh(lens_distortion_, kRight, &right_mesh);

  CardboardDistortionRenderer_setMesh(distortion_renderer_, &left_mesh, kLeft);
  CardboardDistortionRenderer_setMesh(distortion_renderer_, &right_mesh, kRight);

  CardboardLensDistortion_getEyeFromHeadMatrix(lens_distortion_, kLeft, eye_matrices_[0]);
  CardboardLensDistortion_getEyeFromHeadMatrix(lens_distortion_, kRight, eye_matrices_[1]);
  CardboardLensDistortion_getProjectionMatrix(
      lens_distortion_, kLeft, kZNear, kZFar, proj_matrices_[0]);
  CardboardLensDistortion_getProjectionMatrix(
      lens_distortion_, kRight, kZNear, kZFar, proj_matrices_[1]);

  screen_params_changed_ = false;
  device_params_changed_ = false;
}

int64_t CardboardVrEngine::GetBootTimeNanos() const {
  struct timespec res{};
  clock_gettime(CLOCK_BOOTTIME, &res);
  return static_cast<int64_t>(res.tv_sec) * 1000000000LL + static_cast<int64_t>(res.tv_nsec);
}

Mat4 CardboardVrEngine::ComputeHeadViewMatrix() {
  if (head_tracker_ == nullptr) {
    return Mat4::Identity();
  }

  float out_position[3] = {0.0f, 0.0f, 0.0f};
  float out_orientation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

  int64_t target_time = GetBootTimeNanos() + kPredictionTimeWithoutVsyncNanos;
  CardboardHeadTracker_getPose(
      head_tracker_,
      target_time,
      kLandscapeLeft,
      out_position,
      out_orientation);

  Mat4 translation = Mat4::Translation(out_position[0], out_position[1], out_position[2]);
  Mat4 rotation = Mat4::FromQuaternion(
      out_orientation[0], out_orientation[1], out_orientation[2], out_orientation[3]);
  return Mat4::Multiply(translation, rotation);
}

int32_t CardboardVrEngine::OnDrawFrame() {
  UpdateDeviceParamsIfNeeded();
  if (framebuffer_ == 0 || lens_distortion_ == nullptr || distortion_renderer_ == nullptr) {
    return static_cast<int32_t>(VrSystemAction::kNone);
  }

  int64_t now_ns = GetBootTimeNanos();
  float dt = static_cast<float>(now_ns - last_frame_time_ns_) / 1e9f;
  last_frame_time_ns_ = now_ns;
  dt = std::clamp(dt, 0.001f, 0.1f);

  // 1. Obtener orientación real de la cabeza desde Google Cardboard SDK
  Mat4 head_view = ComputeHeadViewMatrix();
  GazeRay gaze_ray = ExtractGazeRayFromHeadView(head_view);
  if (home_scene_) home_scene_->SetHeadView(head_view);

  bool triggered = pending_trigger_.exchange(false);
  VrSystemAction action = VrSystemAction::kNone;
  if (active_experience_ != nullptr) {
    action = active_experience_->Update(dt, gaze_ray, triggered);
  }

  if (action == VrSystemAction::kRecenterHead) {
    RecenterHead();
  } else if (action == VrSystemAction::kIpdDecrease) {
    ipd_offset_mm_ = std::clamp(ipd_offset_mm_ - 1.0f, -10.0f, 10.0f);
  } else if (action == VrSystemAction::kIpdIncrease) {
    ipd_offset_mm_ = std::clamp(ipd_offset_mm_ + 1.0f, -10.0f, 10.0f);
  } else if (action == VrSystemAction::kScaleDecrease && home_scene_) {
    home_scene_->SetMenuScale(home_scene_->GetMenuScale() - 0.08f);
  } else if (action == VrSystemAction::kScaleIncrease && home_scene_) {
    home_scene_->SetMenuScale(home_scene_->GetMenuScale() + 0.08f);
  } else if (action == VrSystemAction::kResetCalibration) {
    ipd_offset_mm_ = 0.0f;
    if (home_scene_) home_scene_->SetMenuScale(1.0f);
  }

  // 2. Renderizar dos perspectivas estereoscópicas reales (Ojo Izquierdo y Ojo Derecho) al FBO
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_SCISSOR_TEST);

  const float half_ipd_offset_meters = (ipd_offset_mm_ * 0.001f) * 0.5f;
  const int half_width = screen_width_ / 2;

  for (int eye = 0; eye < 2; ++eye) {
    int viewport_x = (eye == 0) ? 0 : half_width;
    glViewport(viewport_x, 0, half_width, screen_height_);
    glScissor(viewport_x, 0, half_width, screen_height_);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Mat4 eye_from_head = Mat4::FromArray(eye_matrices_[eye]);
    // Ajuste fino de separación interpupilar (IPD) del usuario en tiempo real
    eye_from_head.m[12] += (eye == 0) ? half_ipd_offset_meters : -half_ipd_offset_meters;

    Mat4 eye_view = Mat4::Multiply(eye_from_head, head_view);
    Mat4 eye_proj = Mat4::FromArray(proj_matrices_[eye]);

    if (active_experience_ != nullptr) {
      active_experience_->RenderEye(eye_view, eye_proj);
    }
  }

  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  // 3. Aplicar distorsión óptica real de lentes Cardboard y presentar ambos ojos en pantalla
  // Separación de los dos cuadros en pantalla: cada 1 mm de IPD separa ~15 px (0 = igual que antes)
  const int sep_px = static_cast<int>(ipd_offset_mm_ * screen_width_ * 0.0113f);
  bool fbo_route = (sep_px != 0 && sep_route_ != 2) && EnsureSepFbo();
  CardboardDistortionRenderer_renderEyeToDisplay(
      distortion_renderer_, fbo_route ? sep_fbo_ : 0, 0, 0, screen_width_, screen_height_,
      &left_eye_tex_desc_, &right_eye_tex_desc_);
  if (sep_px != 0) {
    if (fbo_route && sep_route_ == 0) {
      static unsigned char px[64 * 64 * 4];
      glBindFramebuffer(GL_FRAMEBUFFER, sep_fbo_);
      glReadPixels(screen_width_ / 4 - 32, screen_height_ / 2 - 32, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, px);
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      bool any = false;
      for (int k = 0; k < 64 * 64; ++k) any = any || px[k * 4] || px[k * 4 + 1] || px[k * 4 + 2];
      if (any) {
        sep_route_ = 1;
      } else {
        sep_route_ = 2;
        fbo_route = false;
        CardboardDistortionRenderer_renderEyeToDisplay(
            distortion_renderer_, 0, 0, 0, screen_width_, screen_height_,
            &left_eye_tex_desc_, &right_eye_tex_desc_);
      }
    }
    DrawSeparatedEyes(sep_px, fbo_route);
  }

  return static_cast<int32_t>(action);
}

bool CardboardVrEngine::EnsureSepFbo() {
  if (screen_width_ <= 0 || screen_height_ <= 0) return false;
  if (sep_fbo_ == 0) glGenFramebuffers(1, &sep_fbo_);
  glActiveTexture(GL_TEXTURE0);
  if (sep_texture_ == 0) glGenTextures(1, &sep_texture_);
  glBindTexture(GL_TEXTURE_2D, sep_texture_);
  if (sep_texture_w_ != screen_width_ || sep_texture_h_ != screen_height_ || !sep_tex_rgba_) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, screen_width_, screen_height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    sep_texture_w_ = screen_width_;
    sep_texture_h_ = screen_height_;
    sep_tex_rgba_ = true;
    glBindFramebuffer(GL_FRAMEBUFFER, sep_fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sep_texture_, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glBindTexture(GL_TEXTURE_2D, 0);
      sep_route_ = 2;
      return false;
    }
  }
  glBindFramebuffer(GL_FRAMEBUFFER, sep_fbo_);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glBindTexture(GL_TEXTURE_2D, 0);
  return true;
}

void CardboardVrEngine::DrawSeparatedEyes(int sep_px, bool from_fbo) {
  if (sep_failed_ || screen_width_ <= 0 || screen_height_ <= 0) return;
  if (sep_program_ == 0) {
    static const char* kVert =
        "attribute vec2 a_pos;\n"
        "attribute vec2 a_uv;\n"
        "varying vec2 v_uv;\n"
        "void main() {\n"
        "  v_uv = a_uv;\n"
        "  gl_Position = vec4(a_pos, 0.0, 1.0);\n"
        "}\n";
    static const char* kFrag =
        "precision mediump float;\n"
        "varying vec2 v_uv;\n"
        "uniform sampler2D u_tex;\n"
        "void main() {\n"
        "  gl_FragColor = vec4(texture2D(u_tex, v_uv).rgb, 1.0);\n"
        "}\n";
    GLuint vs = CompileSepShader(GL_VERTEX_SHADER, kVert);
    GLuint fs = CompileSepShader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
      sep_failed_ = true;
      return;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
      LOGE("No se pudo enlazar el programa de separacion");
      glDeleteProgram(prog);
      sep_failed_ = true;
      return;
    }
    sep_program_ = prog;
    sep_pos_loc_ = glGetAttribLocation(prog, "a_pos");
    sep_uv_loc_ = glGetAttribLocation(prog, "a_uv");
    sep_tex_loc_ = glGetUniformLocation(prog, "u_tex");
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glActiveTexture(GL_TEXTURE0);
  if (sep_texture_ == 0) glGenTextures(1, &sep_texture_);
  glBindTexture(GL_TEXTURE_2D, sep_texture_);
  if (!from_fbo) {
    if (sep_texture_w_ != screen_width_ || sep_texture_h_ != screen_height_ || sep_tex_rgba_) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, screen_width_, screen_height_, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
      sep_texture_w_ = screen_width_;
      sep_texture_h_ = screen_height_;
      sep_tex_rgba_ = false;
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, screen_width_, screen_height_);
  }
  glViewport(0, 0, screen_width_, screen_height_);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glUseProgram(sep_program_);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
  glUniform1i(sep_tex_loc_, 0);
  const float shift = 2.0f * static_cast<float>(sep_px) / static_cast<float>(screen_width_);
  const float quads[2][16] = {
      {-1.0f - shift, -1.0f, 0.0f, 0.0f, -shift, -1.0f, 0.5f, 0.0f,
       -1.0f - shift, 1.0f, 0.0f, 1.0f, -shift, 1.0f, 0.5f, 1.0f},
      {shift, -1.0f, 0.5f, 0.0f, 1.0f + shift, -1.0f, 1.0f, 0.0f,
       shift, 1.0f, 0.5f, 1.0f, 1.0f + shift, 1.0f, 1.0f, 1.0f}};
  glEnableVertexAttribArray(sep_pos_loc_);
  glEnableVertexAttribArray(sep_uv_loc_);
  for (int q = 0; q < 2; ++q) {
    glVertexAttribPointer(sep_pos_loc_, 2, GL_FLOAT, GL_FALSE, 16, quads[q]);
    glVertexAttribPointer(sep_uv_loc_, 2, GL_FLOAT, GL_FALSE, 16, quads[q] + 2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  glDisableVertexAttribArray(sep_pos_loc_);
  glDisableVertexAttribArray(sep_uv_loc_);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
}

void CardboardVrEngine::OnPause() {
  if (head_tracker_ != nullptr) {
    CardboardHeadTracker_pause(head_tracker_);
  }
}

void CardboardVrEngine::OnResume() {
  if (head_tracker_ != nullptr) {
    CardboardHeadTracker_resume(head_tracker_);
  }
  device_params_changed_ = true;
}

void CardboardVrEngine::OnTriggerEvent() {
  pending_trigger_.store(true);
}

void CardboardVrEngine::OnBackPressed() {
  if (home_scene_) {
    home_scene_->NavigateBackToHome();
  }
}

void CardboardVrEngine::RecenterHead() {
  if (head_tracker_ != nullptr) {
    CardboardHeadTracker_recenter(head_tracker_);
  }
}

void CardboardVrEngine::LaunchCardboardQrScanner() {
  CardboardQrCode_scanQrCodeAndSaveDeviceParams();
}

void CardboardVrEngine::UploadPanelTexture(
    int32_t slot_id,
    int32_t width,
    int32_t height,
    const uint8_t* rgba_pixels) {
  if (active_experience_ != nullptr) {
    active_experience_->UploadPanelTexture(slot_id, width, height, rgba_pixels);
  }
}

void CardboardVrEngine::SetCalibration(float ipd_offset_mm, float menu_scale) {
  ipd_offset_mm_ = std::clamp(ipd_offset_mm, -10.0f, 10.0f);
  if (home_scene_) {
    home_scene_->SetMenuScale(menu_scale);
  }
}

float CardboardVrEngine::GetMenuScale() const {
  return home_scene_ ? home_scene_->GetMenuScale() : 1.0f;
}

int32_t CardboardVrEngine::GetActiveSectionId() const {
  return home_scene_ ? static_cast<int32_t>(home_scene_->GetActiveSection()) : 0;
}

}  // namespace vros
