#pragma once
#include "../mdt/geometry.h"
#include <cstdint>
#include <limits>
#include <vector>

namespace gps {
using mdt::Vec;
inline float distance(Vec a, Vec b) { return std::hypot(a.x-b.x,a.y-b.y); }
struct NodeAddress { std::uint16_t region = 0xffff, index = 0xffff; };
static_assert(sizeof(NodeAddress) == 4);

// GTA 1.0 US path interface. Call only on the game thread.
inline bool roads(Vec from, Vec to, std::vector<Vec> &result) {
  constexpr std::size_t capacity=512;
  std::array<NodeAddress,capacity> nodes{};
  short count=0;
  float cost=0;
  // The immediate operand in GTA streaming code points to ThePaths.
  const auto paths = *reinterpret_cast<void **>(0x40CA27);
  if (!paths)
    return false;
  using Search=void(__thiscall *)(void *, unsigned char, Vec, NodeAddress,
       Vec, NodeAddress *, short *, int, float *, float, NodeAddress *, float,
       bool, NodeAddress, bool, bool);
  reinterpret_cast<Search>(0x4515D0)(paths,0,from,{},to,nodes.data(),&count,
        int(capacity),&cost,250.0f,nullptr,3500.0f,false,{},false,false);
  if (count < 2 || count >= int(capacity))
    return false;
  using GetNode=const unsigned char *(__thiscall *)(void *,NodeAddress);
  std::vector<Vec> points;
  points.reserve(count);
  for (short i=0;i<count;++i) {
    const auto address = nodes[i];
    if (address.region >= 64 || address.index == 0xffff)
      return false;
    const auto *node = reinterpret_cast<GetNode>(0x420AC0)(paths,address);
    if (!node)
      return false;
    const auto *packed = reinterpret_cast<const std::int16_t *>(node+8);
    points.push_back({packed[0]/8.f,packed[1]/8.f,packed[2]/8.f});
  }
  if (distance(points.front(),from) > distance(points.back(),from))
    std::reverse(points.begin(), points.end());
  if (distance(points.back(),to) > 130.f)
    return false;
  result.swap(points);
  return true;
}

enum class State { Idle, Searching, Active, Unavailable, Arrived };
struct Route {
  State state=State::Idle;
  Vec destination{};
  std::vector<Vec> points;
  float remaining=0;
  std::uint64_t nextSearch=0;
  std::size_t segment=0;
  bool recalculated=false;
  float turn=0;

  void cancel() { *this=Route{}; }
  void start(Vec point) {
    cancel();
    destination=point;
    state=State::Searching;
  }

  void update(Vec position, std::uint64_t now,
              bool (*find)(Vec,Vec,std::vector<Vec>&)=roads) {
    recalculated=false;
    if (state==State::Idle || state==State::Arrived)
      return;
    if (distance(position,destination)<14.f) {
      points.clear();
      remaining=0;
      state=State::Arrived;
      return;
    }
    float error=std::numeric_limits<float>::infinity(), fraction=0;
    for (std::size_t i=segment>1 ? segment-1 : 0; i+1<points.size(); ++i) {
      const Vec a=points[i], delta=points[i+1]-a, local=position-a;
      const float length=delta.x*delta.x+delta.y*delta.y;
      if (length < 0.01f)
        continue;
      const float t=std::clamp((local.x*delta.x+local.y*delta.y)/length,0.f,1.f);
      const float offset=distance(position,a+delta*t);
      if (offset < error) {
        segment=i;
        fraction=t;
        error=offset;
      }
    }
    if (points.size()>1 && error<35.f) {
      remaining=distance(points[segment],points[segment+1])*(1-fraction)+error;
      for (std::size_t i=segment+1;i+1<points.size();++i)
        remaining+=distance(points[i],points[i+1]);
      turn=0;
      if (segment+2 < points.size()) {
        const auto a=points[segment+1]-points[segment];
        const auto b=points[segment+2]-points[segment+1];
        turn=std::atan2(a.x*b.y-a.y*b.x,a.x*b.x+a.y*b.y);
      }
      return;
    }
    if (now < nextSearch)
      return;
    nextSearch=now+3000;
    recalculated=state==State::Active;
    points.clear();
    segment=0;
    remaining=0;
    turn=0;
    state=find(position,destination,points) ? State::Active : State::Unavailable;
  }
};
}
