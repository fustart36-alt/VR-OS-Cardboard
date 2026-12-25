#ifndef VROS_ENGINE_CARDBOARD_VR_ENGINE_H_
#define VROS_ENGINE_CARDBOARD_VR_ENGINE_H_

#include <GLES2/gl2.h>
#include <jni.h>
#include <atomic>
#include <cstdint>
#include <memory>

#include "cardboard.h"
#include "core/vr_math.h"
#include "core/vr_scene.h"
#include "scene/vr_home_room_scene.h"

namespace vros {

// Motor central de realidad virtual nativo basado en el SDK oficial de Google Cardboard.
// Gestiona:
// - CardboardHeadTracker (sensores reales 3DOF con predicción de movimiento)
// - CardboardLensDistortion + CardboardDistortionRenderer (corrección óptica para lentes)
// - Renderizado estereoscópico en FBO (ojo izquierdo y ojo derecho con perspectivas distintas)
// - Ejecución desacoplada de escenas/experiencias (VrExperience)
class CardboardVrEngine {
 public:
  CardboardVrEngine(JavaVM* vm, jobject activity);
  ~CardboardVrEngine();

  void OnSurfaceCreated();
  void OnSurfaceChanged(int width, int height);
  int32_t OnDrawFrame();

  void OnPause();
  void OnResume();
  void OnTriggerEvent();
  void OnBackPressed();
  void RecenterHead();
  void LaunchCardboardQrScanner();

  bool PollWebEvent(std::string* out) { return home_scene_ && home_scene_->PollWebEvent(out); }
  void SetHandLandmarks(const float* points, int count) {
    if (home_scene_) home_scene_->SetHandLandmarks(points, count);
  }
  void SetAppearance(int fur, int chest) {
    if (home_scene_) home_scene_->SetAppearance(fur, chest);
  }
  void SetTouchControls(float jx, float jy, int buttons, bool visible) {
    if (home_scene_) home_scene_->SetTouchControls(jx, jy, buttons, visible);
  }

  void UploadPanelTexture(
      int32_t slot_id,
      int32_t width,
      int32_t height,
      const uint8_t* rgba_pixels);

  void SetCalibration(float ipd_offset_mm, float menu_scale);
  float GetIpdOffsetMm() const { return ipd_offset_mm_; }
  float GetMenuScale() const;
  int32_t GetActiveSectionId() const;
  bool HasSavedCardboardProfile() const { return has_saved_qr_profile_; }

 private:
  void GLSetupFramebuffer();
  void GLTeardownFramebuffer();
  void UpdateDeviceParamsIfNeeded();
  Mat4 ComputeHeadViewMatrix();
  int64_t GetBootTimeNanos() const;
  void DrawSeparatedEyes(int sep_px, bool from_fbo);
  bool EnsureSepFbo();
  GLuint sep_fbo_ = 0;
  int sep_route_ = 0;
  bool sep_tex_rgba_ = false;

  GLuint sep_texture_ = 0;
  int sep_texture_w_ = 0;
  int sep_texture_h_ = 0;
  GLuint sep_program_ = 0;
  GLint sep_pos_loc_ = -1;
  GLint sep_uv_loc_ = -1;
  GLint sep_tex_loc_ = -1;
  bool sep_failed_ = false;

  CardboardHeadTracker* head_tracker_ = nullptr;
  CardboardLensDistortion* lens_distortion_ = nullptr;
  CardboardDistortionRenderer* distortion_renderer_ = nullptr;

  CardboardEyeTextureDescription left_eye_tex_desc_{};
  CardboardEyeTextureDescription right_eye_tex_desc_{};

  float eye_matrices_[2][16]{};
  float proj_matrices_[2][16]{};

  GLuint framebuffer_ = 0;
  GLuint color_texture_ = 0;
  GLuint depth_renderbuffer_ = 0;

  int screen_width_ = 0;
  int screen_height_ = 0;
  bool screen_params_changed_ = false;
  bool device_params_changed_ = false;
  int last_device_params_change_count_ = -1;
  bool has_saved_qr_profile_ = false;

  float ipd_offset_mm_ = 0.0f;
  int64_t last_frame_time_ns_ = 0;
  std::atomic<bool> pending_trigger_{false};

  std::unique_ptr<VrHomeRoomScene> home_scene_;
  VrExperience* active_experience_ = nullptr;
};

}  // namespace vros

#endif  // VROS_ENGINE_CARDBOARD_VR_ENGINE_H_
