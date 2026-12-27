#pragma once
#include <algorithm>
#include <cmath>
#include "gauge_407.h"

namespace pumpPanel {
struct Zone {
  float x, y, z, halfLength;
};
inline float proximity(const Zone &zone, float x, float y, float z) {
  const float outward = (x - zone.x) * (zone.x < 0 ? -1.f : 1.f);
  const float along = y - zone.y, vertical = z - zone.z;
  if (outward < -.12f || outward > 1.35f ||
      std::abs(along) > zone.halfLength + .35f || std::abs(vertical) > 1.25f)
    return -1.f;
  return outward * outward + along * along + vertical * vertical;
}
inline float tankFraction(float amount, float capacity) {
  return capacity > 0 ? std::clamp(amount / capacity, 0.f, 1.f) : 0.f;
}
inline bool tankLamp(float amount, float capacity, unsigned row, bool blink) {
  if (capacity <= 0 || row > 4)
    return false;
  const float fraction = tankFraction(amount, capacity);
  return row == 4 ? fraction < .25f && blink : fraction >= 1.f - .25f*row;
}
inline float fit(float screenWidth, float screenHeight, float width, float height) {
  return std::min(.90f * screenWidth / width, .88f * screenHeight / height);
}
inline float approach(float current, float target, float seconds, float rate) {
  return current + (target - current) * (1.f - std::exp(-rate * seconds));
}
}
