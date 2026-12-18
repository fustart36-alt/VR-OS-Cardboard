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
  CardboardDistortionRenderer_renderEyeToDisplay(
      distortion_renderer_,
      /* target_display = */ 0,
      /* x = */ 0,
      /* y = */ 0,
      screen_width_,
      screen_height_,
      &left_eye_tex_desc_,
      &right_eye_tex_desc_);

  return static_cast<int32_t>(action);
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
