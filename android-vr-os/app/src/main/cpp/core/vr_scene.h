#ifndef VROS_CORE_VR_SCENE_H_
#define VROS_CORE_VR_SCENE_H_

#include <GLES2/gl2.h>
#include <cstdint>
#include "core/vr_math.h"

namespace vros {

// Acciones de alto nivel que una escena VR puede notificar al motor o a la capa Kotlin.
enum class VrSystemAction : int32_t {
  kNone = 0,
  kScanCardboardQr = 1,
  kRecenterHead = 2,
  kIpdDecrease = 3,
  kIpdIncrease = 4,
  kScaleDecrease = 5,
  kScaleIncrease = 6,
  kResetCalibration = 7,
  kSectionChanged = 8,
};

// Secciones activas del menú flotante 3D de VR OS.
enum class VrMenuSection : int32_t {
  kHome = 0,
  kGames = 1,
  kApps = 2,
  kVrSettings = 3,
  kChessSetup = 4,
};

// Interfaz extensible base para futuras habitaciones, juegos y experiencias VR nativas.
// Para agregar un nuevo juego en VR OS, basta implementar VrExperience y registrarlo en CardboardVrEngine.
class VrExperience {
 public:
  virtual ~VrExperience() = default;

  virtual void InitializeGl() = 0;
  virtual void ReleaseGl() = 0;

  virtual void UploadPanelTexture(
      int32_t slot_id,
      int32_t width,
      int32_t height,
      const uint8_t* rgba_pixels) = 0;

  virtual VrSystemAction Update(
      float dt_seconds,
      const GazeRay& gaze_ray,
      bool trigger_pressed) = 0;

  virtual void RenderEye(
      const Mat4& eye_view_matrix,
      const Mat4& eye_projection_matrix) = 0;
};

}  // namespace vros

#endif  // VROS_CORE_VR_SCENE_H_
