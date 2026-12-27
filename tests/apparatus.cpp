#include "../client/apparatus/picking.h"
#include "../client/apparatus/panel_math.h"
#include <array>
#include <cassert>
int main() {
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
