#pragma once
#include <algorithm>
#include <cmath>

namespace outrigger544 {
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
}
