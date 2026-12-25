// Sala de entrenamiento: muro de escalada, barras colgantes, tunel para gatear, piedras y plataformas.
#pragma once
#include <vector>
#include "scene/lobby_model.h"

namespace lobby {

template <class CV>
void BuildTraining(std::vector<CV>& o, Ctx& c) {
  const C3 wood{0.30f, 0.21f, 0.14f}, graph{0.19f, 0.20f, 0.22f}, amber{0.78f, 0.52f, 0.24f};
  auto add = [&](float x0, float y0, float z0, float x1, float y1, float z1, C3 col) {
    Box b{x0, F + y0, z0, x1, F + y1, z1, col};
    c.boxes.push_back(b);
    SideFaces(o, c, b, false, &b.col);
    TopFace(o, c, b, b.col);
  };
  const float hz[3] = {-21.2f, -20.4f, -19.6f};
  for (int r = 0; r < 6; ++r) {
    const float y = 0.55f + 0.5f * r;
    const float z = hz[(r * 2) % 3 == 0 ? 0 : (r % 3)];
    add(-6.0f, y, z - 0.25f, -5.65f, y + 0.22f, z + 0.25f, amber);
  }
  add(-6.0f, 3.5f, -21.6f, -4.6f, 3.7f, -19.2f, wood);
  add(-2.0f, 0.95f, -17.6f, 2.0f, 1.2f, -15.2f, graph);
  add(-2.2f, 0.0f, -17.6f, -2.0f, 1.2f, -15.2f, wood);
  add(2.0f, 0.0f, -17.6f, 2.2f, 1.2f, -15.2f, wood);
  for (int i = 0; i < 6; ++i) {
    const float z = -13.2f - 1.0f * i;
    add(-1.8f, 2.6f, z - 0.06f, 1.8f, 2.72f, z + 0.06f, graph);
  }
  add(-1.9f, 2.6f, -18.3f, -1.8f, 2.72f, -13.1f, graph);
  add(1.8f, 2.6f, -18.3f, 1.9f, 2.72f, -13.1f, graph);
  add(2.2f, 0.0f, -16.8f, 3.0f, 0.4f, -16.0f, wood);
  add(3.4f, 0.0f, -16.4f, 4.2f, 0.8f, -15.6f, wood);
  add(4.7f, 0.0f, -17.6f, 6.0f, 1.2f, -14.6f, wood);
  add(-4.6f, 0.0f, -14.5f, -2.0f, 1.3f, -14.3f, graph);
}

}  // namespace lobby
