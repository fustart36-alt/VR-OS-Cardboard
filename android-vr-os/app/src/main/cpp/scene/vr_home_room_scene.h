#ifndef VROS_SCENE_VR_HOME_ROOM_SCENE_H_
#define VROS_SCENE_VR_HOME_ROOM_SCENE_H_

#include <GLES2/gl2.h>
#include <cstdint>
#include <vector>
#include "core/vr_scene.h"

namespace vros {

// Identificadores de texturas generadas por Android Canvas (Kotlin) y subidas a OpenGL ES.
enum TextureSlot : int32_t {
  kTexHeader = 0,
  kTexBtnHome = 1,
  kTexBtnGames = 2,
  kTexBtnApps = 3,
  kTexBtnVrSettings = 4,
  kTexBtnRecenter = 5,
  kTexBtnScanQr = 6,
  kTexInfoCard = 7,
  kTexActionLeft = 8,
  kTexActionRight = 9,
  kTexActionScaleMinus = 10,
  kTexActionScalePlus = 11,
  kTexActionReset = 12,
  kTexSlotCount = 13,
};

struct FloatingButton3D {
  int32_t id = 0;
  TextureSlot texture_slot = kTexBtnHome;
  Vec3 base_position;
  float yaw_radians = 0.0f;
  float width = 0.64f;
  float height = 0.26f;
  bool visible = true;
  bool selected = false;
  VrSystemAction system_action = VrSystemAction::kNone;
  VrMenuSection target_section = VrMenuSection::kHome;
  bool changes_section = false;
  bool toggles_target_demo = false;
};

// Entorno principal 3D de 360 grados de VR OS:
// - Habitación arquitectónica futurista con suelo cuadriculado, columnas 3D y esculturas espaciales.
// - Menú flotante 3D interactivo frente al usuario con ala derecha contextual.
// - Puntero por mirada (gaze reticle) con temporizador de selección automática (dwell 1.15 s)
//   y disparo inmediato por botón táctil/Cardboard/gamepad.
class VrHomeRoomScene : public VrExperience {
 public:
  struct ColorVertex {
    float x, y, z;
    float r, g, b, a;
  };

  VrHomeRoomScene();
  ~VrHomeRoomScene() override;

  void InitializeGl() override;
  void ReleaseGl() override;

  void UploadPanelTexture(
      int32_t slot_id,
      int32_t width,
      int32_t height,
      const uint8_t* rgba_pixels) override;

  VrSystemAction Update(
      float dt_seconds,
      const GazeRay& gaze_ray,
      bool trigger_pressed) override;

  void RenderEye(
      const Mat4& eye_view_matrix,
      const Mat4& eye_projection_matrix) override;

  void SetMenuScale(float scale);
  void SetHandLandmarks(const float* points, int count);
  float GetMenuScale() const { return menu_scale_; }
  VrMenuSection GetActiveSection() const { return active_section_; }
  void NavigateBackToHome();

 private:
  void BuildRoomGeometry();
  void BuildFloatingMenuLayout();
  void UpdateWingButtonVisibility();

  GLuint CompileShader(GLenum type, const char* source);
  GLuint LinkProgram(const char* vert_src, const char* frag_src);

  void DrawColoredMesh(
      const std::vector<ColorVertex>& vertices,
      GLenum draw_mode,
      const Mat4& mvp);

  void DrawTexturedPanel(
      GLuint texture_id,
      const Vec3& center,
      float yaw_radians,
      float width,
      float height,
      bool hovered,
      bool selected,
      float dwell_progress,
      const Mat4& view_proj);

  void DrawGazeReticle(const Mat4& view_proj);
  void DrawRotatingBeacon(const Vec3& pos, float scale, float angle, const Mat4& view_proj);

  std::mutex hand_mutex_;
  std::vector<float> hand_landmarks_;
  GLuint color_program_ = 0;
  GLint color_pos_attr_ = -1;
  GLint color_col_attr_ = -1;
  GLint color_mvp_uniform_ = -1;

  GLuint panel_program_ = 0;
  GLint panel_pos_attr_ = -1;
  GLint panel_uv_attr_ = -1;
  GLint panel_mvp_uniform_ = -1;
  GLint panel_tex_uniform_ = -1;
  GLint panel_highlight_uniform_ = -1;

  GLuint textures_[kTexSlotCount]{};

  std::vector<ColorVertex> room_triangles_;
  std::vector<ColorVertex> room_grid_lines_;
  std::vector<ColorVertex> beacon_triangles_;

  std::vector<FloatingButton3D> buttons_;
  VrMenuSection active_section_ = VrMenuSection::kHome;
  float menu_scale_ = 1.0f;

  // Estado de la mirada y dwell timer (selección manos libres)
  GazeRay last_gaze_ray_{};
  int32_t hovered_button_id_ = -1;
  float hover_dwell_seconds_ = 0.0f;
  float reticle_distance_ = 2.45f;
  bool dwell_consumed_ = false;

  // Animación del entorno 3D y demo interactiva espacial en Biblioteca de juegos
  float elapsed_seconds_ = 0.0f;
  bool target_demo_active_ = false;
  Vec3 target_orb_pos_{0.0f, 0.35f, -3.1f};
  int32_t target_orb_angle_step_ = 0;
};

}  // namespace vros

#endif  // VROS_SCENE_VR_HOME_ROOM_SCENE_H_
