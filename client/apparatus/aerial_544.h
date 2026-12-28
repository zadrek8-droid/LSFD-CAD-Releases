#pragma once
#include "../mdt/geometry.h"

namespace aerial544 {
using mdt::Matrix;

// Projected vertex bounds along the ladder's +Y axis, relative to the hinge.
inline constexpr float mainEnd = 8.14216f, middleStart = .81163f;
inline constexpr float middleEnd = 8.17572f, tipStart = 1.12831f, tipEnd = 9.30416f;
// Keep two guide spans engaged and respect the shorter travel authored in Blender.
inline constexpr float railOverlap = 2.f*(8.20792f - 7.50576f);
inline constexpr float middleTravel = std::min(5.15f, mainEnd - middleStart - railOverlap);
inline constexpr float tipTravel = std::min(5.32f, middleEnd - tipStart - railOverlap);
inline constexpr float degrees = .01745329252f;
inline constexpr float stowedElevation = .25554f;
inline constexpr float liftTravel = 68.f;

struct Motion {
  float extension = 0, rotation = 0, elevation = 0;
  std::array<int,3> movement{};
  float length() const { return tipEnd + extension*(middleTravel + tipTravel); }

  void step(const std::array<float,3> &command, float dt, int speed, bool stopped,
            const std::array<bool,3> &returning = {}) {
    movement = {};
    if (stopped || !(dt > 0 && dt <= .1f))
      return;
    constexpr float rate[] = {.5f,1.f,1.5f};
    const float time = dt*rate[speed];
    const auto advance = [&](float current, unsigned axis, float fullRate, float low, float high) {
      const float throttle = returning[axis]
          ? -std::copysign(std::clamp(std::abs(current)/(fullRate*.35f),.15f,1.f),current)
          : command[axis];
      if (returning[axis]) {
        low = std::min(current,0.f);
        high = std::max(current,0.f);
      }
      const float next = std::clamp(current + throttle*time*fullRate,low,high);
      movement[axis] = (next > current) - (next < current);
      return next;
    };
    extension = advance(extension,0,.085f,0.f,1.f);
    rotation = advance(rotation,1,24.f,-85.f,70.f);
    elevation = advance(elevation,2,12.f,0.f,liftTravel);
  }
};

struct Return {
  std::array<bool,3> requested{};

  void step(Motion &motion, const std::array<float,3> &manual, int manualAxis,
            float dt, int speed, bool stopped) {
    if (stopped)
      requested = {};
    if (manualAxis >= 0)
      requested[manualAxis] = false;

    const bool aligned = motion.rotation == 0;
    const bool needsRetraction = (requested[1] && !aligned) ||
                                 (requested[2] && aligned && motion.elevation != 0);
    std::array<bool,3> returning{};
    returning[0] = (requested[0] || needsRetraction) && manualAxis < 0;
    returning[1] = requested[1] && motion.extension == 0 && manualAxis < 0;
    returning[2] = requested[2] && aligned && motion.extension == 0 && manualAxis < 0;
    motion.step(manual,dt,speed,stopped,returning);
    if (motion.extension == 0) requested[0] = false;
    if (motion.rotation == 0) requested[1] = false;
    if (motion.elevation == 0) requested[2] = false;
  }
};

inline std::array<Matrix,4> pose(const std::array<Matrix,4> &rest, const Motion &motion) {
  auto result = rest;
  const float yaw = -motion.rotation*degrees, lift = motion.elevation*degrees;
  const float cy = std::cos(yaw), sy = std::sin(yaw);
  result[0].right = rest[0].right*cy + rest[0].forward*sy;
  result[0].forward = rest[0].forward*cy - rest[0].right*sy;
  const float cl = std::cos(lift), sl = std::sin(lift);
  result[1].forward = rest[1].forward*cl + rest[1].up*sl;
  result[1].up = rest[1].up*cl - rest[1].forward*sl;
  result[2].position = rest[2].position + rest[2].forward*(motion.extension*middleTravel);
  result[3].position = rest[3].position + rest[3].forward*(motion.extension*tipTravel);
  return result;
}
}
