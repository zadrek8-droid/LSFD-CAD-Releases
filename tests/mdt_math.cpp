#include "../client/gps/route.h"
#include <cassert>

using mdt::Vec;
bool fixture(Vec,Vec,std::vector<Vec> &points) {
  points={{0,0,0},{100,0,0},{100,100,0}};
  return true;
}
bool unavailable(Vec,Vec,std::vector<Vec> &) {
  return false;
}

int main() {
  mdt::Matrix matrix{{0,1,0},0,{-1,0,0},0,{0,0,1},0,{5,4,7},0};
  const auto p=matrix.transform({2,1,3});
  assert(p.x==4 && p.y==6 && p.z==10);
  const std::array<Vec,4> perspective{{{0,0,1},{100,0,2},{100,100,2},{0,100,1}}};
  mdt::Uv uv{};
  assert(mdt::screenUv(50,50,perspective,uv));
  assert(std::abs(uv.u-1.f/3.f)<.0001f && std::abs(uv.v-1.f/3.f)<.0001f);
  assert(!mdt::screenUv(120,50,perspective,uv));

  gps::Route route;
  route.start({100,100,0});
  route.update({0,0,0},1000,fixture);
  assert(route.state==gps::State::Active && route.points.size()==3);
  route.update({40,0,0},1050,unavailable);
  assert(std::abs(route.remaining-160)<.01f);
  assert(route.turn>1.5f);
  route.update({200,0,0},1100,unavailable);
  assert(route.state==gps::State::Active);
  route.update({200,0,0},4100,unavailable);
  assert(route.state==gps::State::Unavailable && route.points.empty());
  route.update({100,90,0},4200,unavailable);
  assert(route.state==gps::State::Arrived);
  route.cancel();
  assert(route.state==gps::State::Idle);
}
