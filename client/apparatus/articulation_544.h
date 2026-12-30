#pragma once
#include <algorithm>
#include <cmath>

namespace articulation544 {
inline constexpr double pi = 3.14159265358979323846;

struct Hitch {
  double x, y, z, heading;
};

struct Motion {
  Hitch previous{};
  double angle = 0;
  bool sampled = false;

  void step(Hitch hitch, double dt, double wheelbase, double limit,
            bool articulated, bool locked) {
    if (!(std::isfinite(hitch.x) && std::isfinite(hitch.y) &&
          std::isfinite(hitch.z) && std::isfinite(hitch.heading))) {
      sampled = false;
      return;
    }
    const auto old = previous;
    previous = hitch;
    if (!sampled) {
      sampled = true;
      return;
    }
    if (locked)
      return;
    const double dx = hitch.x - old.x, dy = hitch.y - old.y;
    const double travel = std::hypot(dx,dy);
    const double turn = std::remainder(hitch.heading - old.heading,2*pi);
    if (!(dt > 0 && dt <= .5) || travel > 1 + 100*dt ||
        std::abs(hitch.z - old.z) > 2 + 30*dt || std::abs(turn) > pi/2) {
      angle = 0;
      return;
    }
    if (!articulated) {
      const double change = 1.4*dt;
      angle += std::clamp(-angle,-change,change);
      return;
    }
    if (travel < 1e-6 && std::abs(turn) < 1e-6)
      return;

    // Heading is measured from +X toward +Y. The axle is wheelbase metres
    // behind the hitch, and its lateral velocity is zero.
    const int steps = std::max(1,static_cast<int>(std::ceil(
        std::max(travel/.08,std::abs(turn)/.02))));
    const double tractorTurn = turn/steps;
    const auto yaw = [&](double heading) {
      return (-dx*std::sin(heading) + dy*std::cos(heading))/(wheelbase*steps);
    };
    for (int i = 0; i < steps; ++i) {
      const double heading = old.heading + tractorTurn*i + angle;
      const double yawChange = yaw(heading + .5*yaw(heading));
      angle = std::clamp(angle + yawChange - tractorTurn,-limit,limit);
    }
  }
};
}
