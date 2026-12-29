#pragma once
#include "../mdt/geometry.h"
#include <algorithm>
#include <cmath>

namespace outrigger544 {
inline constexpr const char *baseName = "outrigger_base";
inline constexpr std::array<const char *,4> frameNames{
    "outrigger_slide_l", "outrigger_slide_r", "outrigger_jack_l", "outrigger_jack_r"};
inline constexpr short firela = 544;
// CPhysical stores velocity in game units per simulation step. Allow minor
// physics settling without treating speeds above roughly 0.5 m/s as stopped.
inline bool moving(mdt::Vec velocity) {
  return !(mdt::dot(velocity, velocity) <= .01f * .01f);
}

struct Hold {
  const void *target = nullptr;
  unsigned generation = 0;
  bool waiting = true;
  bool completed = false;

  bool update(bool down, const void *available, unsigned slot) {
    if (!down) {
      waiting = !available;
      completed = false;
    } else if (!available || target != available || generation != slot) {
      waiting = true;
    }
    target = available;
    generation = slot;
    return down && !waiting && !completed;
  }
};

inline constexpr float slideTravel = .72f;
inline constexpr float jackTravel = .42f;
inline constexpr float totalTravel = slideTravel + jackTravel;

struct Motion {
  float distance = 0;
  bool retracting = false;

  bool deployed() const { return distance == totalTravel; }
  bool partial() const { return distance > 0 && !deployed(); }
  bool retract() const { return deployed() || (partial() && retracting); }
  float slide() const { return std::min(distance, slideTravel); }
  float jack() const { return std::max(0.f, distance - slideTravel); }
  float progress() const { return retract() ? 1.f - distance / totalTravel : distance / totalTravel; }

  bool step(float dt) {
    if (!(dt > 0.f) || !std::isfinite(dt))
      return false;
    retracting = retract();
    const float previous = distance;
    distance = std::clamp(distance + (retracting ? -1.f : 1.f) * .32f * dt,
                          0.f, totalTravel);
    return distance != previous;
  }
};

inline std::array<mdt::Matrix,4> pose(const std::array<mdt::Matrix,4> &rest, const Motion &motion) {
  auto result = rest;
  result[0].position = rest[0].position + rest[0].right * -motion.slide();
  result[1].position = rest[1].position + rest[1].right * motion.slide();
  for (unsigned i = 2; i < result.size(); ++i)
    result[i].position = rest[i].position + rest[i].up * -motion.jack();
  for (auto &matrix : result)
    matrix.flags &= ~0x20000u; // rwMATRIXINTERNALIDENTITY
  return result;
}
}
