#include "../client/apparatus/articulation_544.h"
#include <cassert>
#include <cstdio>

using namespace articulation544;

constexpr double axle = 8.36;
constexpr double limit = .55; // Synthetic fixture.

double curve(int fps, bool reverse) {
  Motion motion;
  for (int i = 0; i <= fps*8; ++i) {
    const double arc = (reverse ? -1. : 1.) * i/(4.*fps);
    motion.step({15.*std::sin(arc),15.*(1.-std::cos(arc)),0,arc},
                1./fps,axle,limit,true,false);
    assert(std::abs(motion.angle) <= limit);
  }
  return motion.angle;
}

int main() {
  const auto turn = curve(60,false);
  assert(turn < -.3);
  assert(std::abs(curve(30,false) - turn) < .001);
  assert(std::abs(curve(144,false) - turn) < .001);
  assert(curve(60,true) == limit);

  Motion motion;
  motion.angle = turn;
  Hitch stopped{0,0,0,0};
  for (int i = 0; i < 120; ++i)
    motion.step(stopped,1./60,axle,limit,true,false);
  assert(motion.angle == turn);
  motion.step({10,1,0,.2},1./60,axle,limit,false,true);
  assert(motion.angle == turn);
  const Hitch afterLock{10,1,0,.2};
  motion.step(afterLock,1./60,axle,limit,false,false);
  assert(motion.angle > turn && motion.angle < 0);
  for (int i = 0; i < 60; ++i)
    motion.step(afterLock,1./60,axle,limit,false,false);
  assert(motion.angle == 0);
  motion.angle = turn;
  motion.step({100,100,0,0},1./60,axle,limit,true,false);
  assert(motion.angle == 0);
  std::puts("Articulation fixture passed");
}
