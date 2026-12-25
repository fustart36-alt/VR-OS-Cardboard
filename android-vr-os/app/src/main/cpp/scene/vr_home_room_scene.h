#ifndef VROS_SCENE_VR_HOME_ROOM_SCENE_H_
#define VROS_SCENE_VR_HOME_ROOM_SCENE_H_

#include <GLES2/gl2.h>
#include <cstdint>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "chess/chess_engine.h"
#include <atomic>
#include <string>
#include "scene/mono_model.h"
#include "scene/lobby_computer.h"
#include "scene/lobby_custom.h"
#include "scene/lobby_tube2.h"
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
  kTexCamera = 13,
  kTexMenuBack = 14,
  kTexHandle = 15,
  kTexChessBar = 16,
  kTexCsWhite = 17,
  kTexCsBlack = 18,
  kTexCsRandom = 19,
  kTexCsEasy = 20,
  kTexCsMedium = 21,
  kTexCsHard = 22,
  kTexCsPlay = 23,
  kTexCsExit = 24,
  kTexCsYourTurn = 25,
  kTexCsThinking = 26,
  kTexCsCheck = 27,
  kTexCsWin = 28,
  kTexCsLose = 29,
  kTexCsDraw = 30,
  kTexHomeBanner = 31,
  kTexWebPage = 32,
  kTexWebBar = 33,
  kTexWebKeys = 34,
  kTexAppGoogle = 35,
  kTexAppYoutube = 36,
  kTexMonoTile = 37,
  kTexLobbyScreen = 38,
  kTexLobbyKeys = 39,
  kTexLobbyColor = 40,
  kTexSlotCount = 41,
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
  int32_t chess_cmd = 0;
  int32_t app_cmd = 0;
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
  void SetTouchControls(float jx, float jy, int buttons, bool visible);
  void SetAppearance(int fur, int chest) { app_fur_.store(fur); app_chest_.store(chest); }
  bool PollWebEvent(std::string* out);
  void SetHeadView(const Mat4& head_view) { head_view_ = head_view; }
  float GetMenuScale() const { return menu_scale_; }
  VrMenuSection GetActiveSection() const { return active_section_; }
  void NavigateBackToHome();
  void StartGame();
  VrSystemAction UpdateGame(float dt, const Vec3& head_forward, const GazeRay& ray, bool shoot);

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
  static constexpr float kMenuBase = 0.30f;
  Vec3 MenuToWorld(float lx, float ly, float lz) const;
  Vec3 menu_pos_ = Vec3(0.0f, 0.0f, -0.55f);
  float menu_yaw_ = 0.0f;
  bool menu_placed_ = false;
  bool grabbing_ = false;
  float grab_dist_ = 0.55f;
  Vec3 grab_offset_;
  bool touching_ = true;
  float touch_cooldown_ = 0.0f;
  bool touch_valid_ = false;
  Vec3 tip_s_head_, thumb_s_head_, tipvis_s_, thumbvis_s_;

  // Ajedrez
  bool chess_active_ = false;
  int chess_color_choice_ = 0;  // 0 blancas, 1 negras, 2 al azar
  int chess_level_ = 1;         // 0 facil, 1 medio, 2 dificil
  bool chess_player_white_ = true;
  chess::State chess_state_;
  chess::Status chess_status_ = chess::kOngoing;
  bool chess_in_check_ = false;
  int chess_selected_ = -1;
  int chess_last_from_ = -1, chess_last_to_ = -1;
  int chess_anim_from_ = -1, chess_anim_to_ = -1;
  float chess_anim_t_ = 1.0f;
  int chess_hover_ = -1;
  bool ch_touching_ = true;
  Vec3 cb_pos_, cb_right_, cb_far_, cb_up_;
  float cb_sq_ = 0.075f;
  bool chess_prev_pinch_ = false;
  bool chess_dragging_ = false;
  int chess_drag_sq_ = -1;
  Vec3 chess_drag_pos_;
  std::thread chess_thread_;
  std::atomic<int> chess_bot_state_{0};  // 0 libre, 1 pensando, 2 jugada lista
  std::atomic<bool> chess_cancel_{false};
  chess::Move chess_bot_move_;
  std::vector<ColorVertex> chess_mesh_;
  // Navegador web dentro de VR
  bool web_active_ = false;
  float web_scale_ = 1.0f;
  bool web_resizing_ = false;
  // Juego del mono (etapa 1: sala de pruebas + personaje)
  bool mono_active_ = false;
  float mono_yaw_ = 0.0f;
  Vec3 mono_pos_;
  Vec3 mono_exit_pos_;
  bool mono_touching_ = true;
  bool mono_prev_pinch_ = false;
  float mono_cooldown_ = 0.0f;
  std::atomic<float> touch_jx_{0.0f}, touch_jy_{0.0f};
  std::atomic<int> touch_btn_{0};
  std::atomic<bool> touch_vis_{true};
  int touch_btn_prev_ = 0;
  float touch_recent_ = 0.0f;
  std::vector<ColorVertex> BuildMonoHud() const;
  // computadora del lobby
  std::vector<lobby::PV> lob_screen_, lob_keys_tex_, lob_keys_aim_;
  std::vector<ColorVertex> lob_keys_side_;
  float lob_press_[64] = {};
  int lob_page_ = 0, lob_hover_ = -1, lob_aim_key_ = -1, lob_msg_ = 0;
  bool lob_btn_edge_ = false;
  bool lob_arm_k_[2] = {true, true}, lob_arm_s_[2] = {true, true};
  std::string lob_code_, lob_sent_;
  Vec3 mono_tip_[2];
  bool mono_tip_ok_[2] = {false, false};
  void UpdateLobbyComputer(float dt);
  // personalizacion
  std::vector<ColorVertex> lob_glass_;
  std::vector<lobby::PV> cus_screen_;
  int cus_fur_ = 0, cus_chest_ = 0, cus_hover_ = -1;
  bool cus_btn_edge_ = false;
  bool cus_arm_[2] = {true, true};
  std::atomic<int> app_fur_{-1}, app_chest_{-1};
  std::string cus_sent_;
  void ApplyAppearanceNow();
  void UpdateCustomizer(float dt);
  void LobbyActivateKey(int i);
  void LobbyActivateSection(int s);
  void DrawTexturedMesh(GLuint tex, const std::vector<lobby::PV>& v, const Mat4& mvp, float highlight);
  bool mono_hover_exit_ = false;
  std::vector<ColorVertex> mono_room_;
  std::vector<monomodel::Box> mono_boxes_;  // colision del mundo
  float mono_half_ = 6.0f, mono_ceil_ = 3.4f;
  std::vector<ColorVertex> mono_monkey_;
  struct MonoHandState {
    Vec3 pos, y, x;
    float curl[5] = {0.3f, 0.3f, 0.3f, 0.3f, 0.3f};
    float w = 0.0f;
    bool init = false;
    Vec3 prev_rel, vrel, anchor;
    bool had_prev = false, grab = false, fist = false;
    float push_prev = 0.0f;
  };
  Vec3 mono_off_, mono_vel_, mono_grab_v_;
  void StepMonoPhysics(float dt, const Vec3& head, bool t0, bool t1);
  MonoHandState mono_hand_[2];  // 0 = izquierda, 1 = derecha
  std::vector<ColorVertex> mono_torso_;
  std::vector<ColorVertex> mono_dyn_;
  Mat4 mono_torso_model_ = Mat4::Identity();
  float mono_body_yaw_ = 0.0f;
  bool mono_body_init_ = false;
  void UpdateMonoBody(float dt);
  void StartMono();
  void ExitMono();
  VrSystemAction UpdateMono(float dt, bool hand_ok, const Vec3& eye_o, const Vec3& tip_dir, const Vec3& tip_w);
  int web_site_ = 1;
  float web_yaw_ = 0.0f;
  Vec3 web_pos_;
  bool web_prev_pinch_ = false;
  bool web_touching_ = true;
  float web_cooldown_ = 0.0f;
  int web_hover_ = -1;
  int web_flash_ = -1;
  float web_flash_t_ = 0.0f;
  std::mutex web_ev_mutex_;
  std::vector<std::string> web_events_;
  std::vector<ColorVertex> web_mesh_;
  void HandleAppCommand(int cmd);
  void OpenWeb(int site);
  void CloseWeb();
  void PushWebEvent(const std::string& e);
  Vec3 WebPoint(float lx, float ly) const;
  VrSystemAction UpdateWeb(float dt, bool hand_ok, const Vec3& eye_o, const Vec3& tip_dir, const Vec3& tip_w);
  void HandleChessCommand(int cmd);
  void StartChess();
  void ExitChess();
  void ChessStopBot();
  void ChessStartBot();
  void ChessPlay(const chess::Move& m);
  void ChessSquareActivated(int sq);
  bool ChessPlaneHit(const Vec3& o, const Vec3& d, float h, Vec3* hit, int* sq) const;
  int ChessPickPiece(const Vec3& o, const Vec3& d, float max_dist) const;
  int ChessPick(const Vec3& o, const Vec3& d) const;
  bool ChessFindMove(int from, int to, chess::Move* out) const;
  Vec3 ChessExitPos() const;
  Vec3 ChessBannerPos() const;
  void BuildChessMesh();
  VrSystemAction UpdateChess(float dt, bool hand_ok, const Vec3& eye_o, const Vec3& tip_dir, const Vec3& tip_w);
  void DrawRotatingBeacon(const Vec3& pos, float scale, float angle, const Mat4& view_proj);

  std::mutex hand_mutex_;
  bool camera_texture_ready_ = false;
  Mat4 head_view_ = Mat4::Identity();
  bool hand_ray_active_ = false;
  bool hand_pinched_ = false;
  bool ray_valid_ = false;
  bool ray_frozen_ = false;
  static constexpr int kHistSize = 24;
  Vec3 live_tip_head_;
  Vec3 live_dir_head_ = Vec3(0.0f, 0.0f, -1.0f);
  Vec3 hist_tip_[kHistSize];
  Vec3 hist_dir_[kHistSize];
  float hist_time_[kHistSize] = {};
  int hist_head_ = 0;
  int hist_count_ = 0;
  Vec3 ray_tip_head_ = Vec3(0.0f, 0.0f, -0.5f);
  Vec3 ray_dir_head_ = Vec3(0.0f, 0.0f, -1.0f);
  Vec3 gun_up_head_ = Vec3(0.0f, 1.0f, 0.0f);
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

  // Juego: tiro al blanco
  static constexpr int kGameTargetCount = 4;
  struct GameTarget {
    Vec3 pos;
    float age = 0.0f;
    float pop = -1.0f;
    bool alive = false;
  };
  GameTarget game_targets_[kGameTargetCount];
  bool game_active_ = false;
  float game_time_left_ = 0.0f;
  float game_over_timer_ = 0.0f;
  float game_spawn_timer_ = 0.0f;
  int game_score_ = 0;
  float game_flash_ = 0.0f;
  uint32_t game_rng_ = 12345u;
};

}  // namespace vros

#endif  // VROS_SCENE_VR_HOME_ROOM_SCENE_H_
