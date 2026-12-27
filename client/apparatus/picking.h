#pragma once
#include "../mdt/geometry.h"
namespace apparatusCad {
using mdt::Vec;
inline float hitchYaw(float yaw, float cabTurn, float distance) {
  if (distance > 12.f)
    return 0;
  if (distance <= .001f)
    return yaw;
  constexpr float axleDistance = 9.4f;
  constexpr float turnLimit = .62f;
  return std::clamp((yaw - cabTurn) * std::exp(-distance / axleDistance),
                    -turnLimit, turnLimit);
}
inline float supportTravel(float bottom, float terrain, float upZ) {
  if (!std::isfinite(bottom) || !std::isfinite(terrain) ||
      !std::isfinite(upZ) || upZ < .65f)
    return .19f;
  return std::clamp((bottom - terrain) / upZ, 0.f, .19f);
}
inline float ray(Vec o, Vec d, Vec lo, Vec hi) {
  float t = .01f, end = 6;
  for (auto a : {&Vec::x, &Vec::y, &Vec::z}) {
    float v = d.*a, l = lo.*a - o.*a - .003f, h = hi.*a - o.*a + .003f;
    if (std::abs(v) < 1e-6f) {
      if (l > 0 || h < 0)
        return 10;
      continue;
    }
    l /= v;
    h /= v;
    if (l > h)
      std::swap(l, h);
    t = std::max(t, l);
    end = std::min(end, h);
  }
  return end < t ? 10 : t;
}
} // namespace apparatusCad
