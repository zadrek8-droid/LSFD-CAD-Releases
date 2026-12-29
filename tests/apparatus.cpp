#include "../client/apparatus/picking.h"
#include "../client/apparatus/panel_math.h"
#include "../client/apparatus/aerial_544.h"
#include "../client/apparatus/outrigger_544.h"
#include <array>
#include <cassert>
static void checkAerialMotion() {
  using namespace aerial544;
  Motion coarse, fine, other;
  const std::array<float,3> command{.8f, -.6f, .5f};
  for (int i = 0; i < 30; ++i)
    coarse.step(command,1.f/30,1,false);
  for (int i = 0; i < 120; ++i)
    fine.step(command,1.f/120,1,false);
  assert(std::abs(coarse.extension-fine.extension) < .0001f);
  assert(std::abs(coarse.rotation-fine.rotation) < .0001f);
  assert(std::abs(coarse.elevation-fine.elevation) < .0001f);
  assert(other.extension == 0 && other.rotation == 0 && other.elevation == 0);
  const auto previous = coarse;
  coarse.step(command,.03f,2,true);
  coarse.step({},.03f,2,false);
  assert(coarse.extension == previous.extension && coarse.rotation == previous.rotation &&
         coarse.elevation == previous.elevation);
  assert((coarse.movement == std::array<int,3>{}));
  for (int i = 0; i < 300; ++i)
    coarse.step({1,1,1},.03f,2,false);
  assert(coarse.extension == 1 && coarse.elevation == liftTravel);
  assert(coarse.rotation == 70 && (coarse.movement == std::array<int,3>{}));
  assert(std::abs(coarse.length()-19.7742f) < .001f);
  assert(mainEnd - (middleStart + middleTravel) >= railOverlap-.0001f);
  assert(middleEnd - (tipStart + tipTravel) >= railOverlap-.0001f);
  const Matrix identity{{1,0,0},0,{0,1,0},0,{0,0,1},0,{},0};
  Matrix elevation = identity;
  elevation.position = {0,-.16f,.75f};
  const auto transformed = pose({identity,elevation,identity,identity},coarse);
  assert(transformed[0].position.y == 0 && transformed[1].position.y == -.16f);
  assert(transformed[1].forward.z > 0);
  assert(transformed[2].position.y == middleTravel && transformed[3].position.y == tipTravel);
  assert(std::abs(mdt::dot(transformed[1].forward, transformed[1].up)) < .0001f);
}

static void checkAerialReturn() {
  using namespace aerial544;
  Motion motion;
  motion.extension = .3f;
  motion.rotation = -20.f;
  motion.elevation = 30.f;
  Return automatic;
  automatic.requested[2] = true;
  automatic.step(motion,{},-1,.05f,1,false);
  assert(motion.extension == .3f && motion.rotation == -20.f && motion.elevation == 30.f);
  automatic.requested[1] = true;
  const auto initial = motion;
  automatic.step(motion,{},-1,.05f,0,false);
  Motion fast = initial;
  automatic.step(fast,{},-1,.05f,2,false);
  assert(fast.extension < motion.extension && motion.extension < initial.extension);
  assert(motion.rotation == initial.rotation && motion.elevation == initial.elevation);
  for (int i = 0; i < 200 && motion.extension > 0; ++i) {
    assert(motion.rotation == initial.rotation && motion.elevation == initial.elevation);
    automatic.step(motion,{},-1,.05f,2,false);
  }
  assert(motion.extension == 0);
  for (int i = 0; i < 200 && motion.rotation != 0; ++i) {
    assert(motion.elevation == initial.elevation);
    automatic.step(motion,{},-1,.05f,2,false);
  }
  assert(motion.rotation == 0);
  for (int i = 0; i < 200; ++i)
    automatic.step(motion,{},-1,.05f,2,false);
  assert(motion.extension == 0 && motion.rotation == 0 && motion.elevation == 0);
  assert((automatic.requested == std::array<bool,3>{}));

  motion.rotation = 15.f;
  automatic.requested[1] = true;
  automatic.step(motion,{},1,.05f,1,false);
  assert(motion.rotation == 15.f && !automatic.requested[1]);
  automatic.requested[1] = true;
  automatic.step(motion,{},-1,.05f,1,true);
  automatic.step(motion,{},-1,.05f,1,false);
  assert(motion.rotation == 15.f && !automatic.requested[1]);
}

static void checkOutriggers() {
  using namespace outrigger544;
  int truck = 0, otherTruck = 0;
  Hold hold;
  assert(!hold.update(true,&truck,1));
  assert(!hold.update(false,&truck,1));
  assert(hold.update(true,&truck,1));
  assert(!hold.update(true,nullptr,0));       // Chat, focus, or zone lost.
  assert(!hold.update(true,&truck,1));
  assert(!hold.update(false,&truck,1));
  assert(hold.update(true,&truck,1));
  assert(!hold.update(true,&otherTruck,1));  // A held key cannot select another truck.
  assert(!hold.update(false,&truck,1));
  assert(!hold.update(true,&truck,2));       // Recycled vehicle slot.
  assert(!hold.update(false,&truck,2));
  hold.completed = true;
  assert(!hold.update(true,&truck,2));
  assert(!hold.update(false,&truck,2));
  assert(hold.update(true,&truck,2));

  assert(!moving({.003f,0,.002f}));
  assert(moving({.012f,0,0}));
  assert(moving({0,0,-.02f}));

  mdt::Matrix rotated{{0,1,0},0x20000u,{-1,0,0},0,{0,0,1},0,{2,3,4},0};
  const std::array<mdt::Matrix,4> rest{rotated,rotated,rotated,rotated};
  const auto transformed = pose(rest,{totalTravel});
  assert(std::abs(transformed[0].position.y - (3-slideTravel)) < .0001f);
  assert(std::abs(transformed[1].position.y - (3+slideTravel)) < .0001f);
  assert(std::abs(transformed[2].position.z - (4-jackTravel)) < .0001f);
  assert(std::abs(transformed[3].position.z - (4-jackTravel)) < .0001f);
  assert(transformed[0].position.x == 2 && transformed[0].flags == 0);
  const auto reset = pose(rest,{});
  assert(reset[0].position.y == 3 && reset[2].position.z == 4);

  Motion coarse, fine, other;
  for (int i = 0; i < 30; ++i)
    coarse.step(1.f/30);
  for (int i = 0; i < 120; ++i)
    fine.step(1.f/120);
  assert(coarse.partial() && !coarse.retract() && coarse.jack() == 0);
  assert(std::abs(coarse.slide() - fine.slide()) < .0001f);
  assert(other.distance == 0);

  while (!coarse.deployed())
    coarse.step(1.f/60);
  assert(coarse.slide() == slideTravel && std::abs(coarse.jack() - jackTravel) < .0001f);

  coarse.step(1.f/60);
  assert(coarse.partial() && coarse.retract() && coarse.slide() == slideTravel);
  const float progress = coarse.progress();
  assert(progress > 0 && progress < 1);
  const auto paused = coarse;
  assert(paused.retract() && paused.progress() == progress);
  while (coarse.distance > 0) {
    coarse.step(1.f/60);
    assert(coarse.slide() == slideTravel || coarse.jack() == 0);
  }
  assert(!coarse.retract() && coarse.slide() == 0 && coarse.jack() == 0);
}

int main() {
  checkOutriggers();
  checkAerialMotion();
  checkAerialReturn();
  using namespace apparatusCad;
  const pumpPanel::Zone left{-1.10f,-.1416f,.1736f,.6153f};
  const pumpPanel::Zone right{1.0689f,-.1115f,.0664f,.5367f};
  assert(pumpPanel::proximity(left,-1.6f,-.2f,0.f) >= 0);
  assert(pumpPanel::proximity(right,1.6f,-.2f,0.f) >= 0);
  assert(pumpPanel::proximity(left,1.6f,-.2f,0.f) < 0);
  assert(pumpPanel::proximity(right,1.6f,2.5f,0.f) < 0);
  assert(pumpPanel::proximity(right,1.6f,-.2f,3.f) < 0);
  for (const auto resolution : {std::array<float,2>{640,480}, {1920,1080}, {3440,1440}}) {
    const float scale = pumpPanel::fit(resolution[0], resolution[1], 1600, 1516);
    assert(scale > 0 && 1600*scale <= resolution[0] && 1516*scale <= resolution[1]);
  }
  assert(pumpPanel::tankLamp(50,50,0,false));
  assert(!pumpPanel::tankLamp(49,50,0,true));
  assert(pumpPanel::tankLamp(37.5f,50,1,false));
  assert(!pumpPanel::tankLamp(37.5f,100,2,true));
  assert(pumpPanel::tankLamp(12.5f,50,3,false));
  assert(!pumpPanel::tankLamp(12.5f,50,4,true));
  assert(pumpPanel::tankLamp(12,50,4,true));
  assert(!pumpPanel::tankLamp(12,50,4,false));
  assert(!pumpPanel::tankLamp(0,0,4,true));
  const float step = pumpPanel::approach(0,1,.05f,13);
  assert(step > 0 && step < 1);
  assert(pumpPanel::approach(step,0,.05f,13) < step);
  for (const auto key : {"pressure","intake","psi30","psi93","psi101","psi104",
                         "psi83","psi111","psi86","psi80"}) {
    const auto zero = pumpPanel::gaugeAngle(key,0);
    const auto full = pumpPanel::gaugeAngle(key,500);
    assert(zero > -.10f && zero < -.07f);
    assert(full-zero > 4.84f && full-zero < 4.85f);
    assert(pumpPanel::gaugeAngle(key,550)==full);
    for (int psi = 50; psi <= 500; psi += 50) {
      const auto low = pumpPanel::gaugeAngle(key,float(psi-50));
      const auto high = pumpPanel::gaugeAngle(key,float(psi));
      const auto middle = pumpPanel::gaugeAngle(key,float(psi-25));
      assert(high-low>.47f && high-low<.50f);
      assert(std::abs(middle-(low+high)*.5f)<.00001f);
    }
  }
  assert(pumpPanel::gaugeAngle("intake",-8)<pumpPanel::gaugeAngle("intake",0));
  assert(pumpPanel::gaugeAngle("psi30",-8)==pumpPanel::gaugeAngle("psi30",0));
  const float turned = hitchYaw(0, .4f, 1);
  assert(turned < -.35f && turned > -.4f);
  assert(hitchYaw(turned, 0, 6) > turned);
  assert(hitchYaw(turned, 0, 0) == turned);
  assert(hitchYaw(0, -2, 1) == .62f);
  assert(hitchYaw(turned, 0, 20) == 0);
  assert(supportTravel(0, 1, 1) == 0);
  assert(supportTravel(1, 0, 1) == .19f);
  assert(std::abs(supportTravel(.1f, 0, .8f) - .125f) < .0001f);
  assert(supportTravel(0, NAN, 1) == .19f);
  assert(supportTravel(0, 0, 0) == .19f);
  Vec lo = {-.05f, -.05f, -.05f}, hi = {.05f, .05f, .05f};
  float nearHit = ray({-1, 0, 0}, {1, 0, 0}, lo, hi);
  assert(nearHit > .94f && nearHit < .96f);
  assert(ray({1, 0, 0}, {1, 0, 0}, lo, hi) == 10);
  assert(ray({-1, .1f, 0}, {1, 0, 0}, lo, hi) == 10);
  assert(ray({-2, 0, 0}, {1, 0, 0}, lo, hi) > nearHit);
  assert(ray({0, 0, -1}, {0, 0, 1}, lo, hi) == nearHit);
  assert(ray({0, 1, 0}, {0, -1, 0}, lo, hi) == nearHit);
}
