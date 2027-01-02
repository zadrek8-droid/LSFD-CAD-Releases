#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../client/waterfx/audio.h"
#include "../client/waterfx/hose_identity.h"

using S = std::string;
using J = nlohmann::json;
bool online = true;
struct SampFocus {
  template<class T> static bool read(BYTE *address,T &value) {
    return address&&ReadProcessMemory(GetCurrentProcess(),address,&value,sizeof value,nullptr);
  }
};
namespace apparatusCad::tiller::sync {
S serverScope(BYTE *) { return "synthetic.example:7777"; }
}
namespace cadlog {
enum class Level { Info, Warning };
void event(Level,const char *,const S &) {}
}
namespace waterfx {
struct PoseOwner {};
void releasePose(PoseOwner &,BYTE *) {}
}
std::vector<J> outbox;
S sendOp(const S &operation,const J &payload) {
  assert(operation=="waterfx.sync");
  outbox.push_back(payload);
  return std::to_string(outbox.size());
}
#include "../client/waterfx/sync.h"

namespace {
void replacement(){
  using namespace waterfx::serverHose;
  BYTE nozzleEntity=0,jetEntity=0,otherEntity=0;
  Mount nozzle;
  nozzle.entity=&nozzleEntity;
  nozzle.visible=nozzle.hand=nozzle.linked=true;
  nozzle.slot=2;
  nozzle.bone=6;
  nozzle.model=-1476;
  auto jet=nozzle;
  jet.entity=&jetEntity;
  jet.slot=7;
  jet.model=-19004;
  auto other=nozzle;
  other.entity=&otherEntity;
  other.slot=4;
  other.model=18639;
  assert(handWaterMesh(jet,waterMeshBase));
  assert(!handWaterMesh(jet,18639));
  assert(!handWaterMesh(nozzle,19942));
  auto detached=jet;
  detached.linked=false;
  assert(!handWaterMesh(detached,waterMeshBase));
  detached=jet;
  detached.slot=13;
  assert(!handWaterMesh(detached,waterMeshBase));
  assert(remoteNozzle({nozzle,other},{}).entity==&nozzleEntity);
  auto adjusted=other;
  adjusted.transform[0]=.3f;
  assert(remoteNozzle({nozzle,adjusted},other.profile()).entity==&otherEntity);
  auto ambiguous=adjusted;
  ambiguous.slot=6;
  assert(!remoteNozzle({adjusted,ambiguous},other.profile()).entity);
}
template<class T> void store(BYTE *base,std::size_t offset,T value){
  std::memcpy(base+offset,&value,sizeof value);
}
void route(bool integrated) {
  using namespace waterfx;
  sync::reset();
  outbox.clear();
  static BYTE base[0x2aca28]{};
  BYTE connection[0x3e2]{},pools[12]{},playerPool[2]{};
  store(connection,0x3de,static_cast<BYTE *>(pools));
  store(pools,8,static_cast<BYTE *>(playerPool));
  store(playerPool,0,static_cast<unsigned short>(21));
  const S ownSession="f1b27531-e1a6-43df-8b75-9738d266ad63";
  const S peerSession="cc64d27e-73ed-401d-8c8f-3c36aa8ad9c5";
  const S mode=integrated?"gamemode":"manual";
  Settings settings;
  Attachment mount=defaultMount;
  auto state=Equipment::None;
  const auto update=[&](bool fire,bool locked){
    sync::tick(base,connection,state,fire,locked,12,-7,settings,mount);
  };

  sync::receive("session",{{"payload",{{"apparatusSyncVersion",1}}}});
  update(false,false);
  assert(outbox.size()==1&&outbox[0]["action"]=="join");
  const J remote={{"player",22},{"session",peerSession},{"sequence",1},{"equipped",true},
    {"mode",mode},{"mount",mountJson(mount)},{"flow",true},{"continuous",false},
    {"yaw",0},{"pitch",0},{"spread",2},{"speed",23}};
  sync::receive("waterfx.snapshot",{{"requestId",sync::joinRequest},
    {"payload",{{"scope",sync::scope},{"session",ownSession},{"states",J::array({remote})}}}});
  assert(sync::session==ownSession);
  assert(state==Equipment::None&&sync::peers.at(22).flow);
  update(false,false);
  auto frames=[]{
    std::vector<J> result;
    for(const auto &item:outbox)if(item["action"]=="state")result.push_back(item);
    return result;
  };
  assert(frames().empty());

  // No model, device or audio objects take part in transport or equipment.
  state=nextEquipment(state,true,!integrated,integrated);
  update(false,false);
  auto sent=frames();
  assert(sent.size()==1&&sent[0]["equipped"]==true&&sent[0]["flow"]==false&&sent[0]["mode"]==mode);
  assert(sent[0]["mount"]==mountJson(mount)&&sent[0]["sequence"]==1);
  for(int frame=0;frame<120;++frame)update(false,false);
  assert(frames().size()==1);
  BYTE original=0,recreated=0;
  if(integrated){
    serverHose::Mount known;
    known.entity=&original;known.visible=known.hand=known.linked=true;
    known.slot=28;known.model=18639;
    auto replacement=known;
    replacement.slot=29;replacement.entity=&recreated;
    assert(!serverHose::uniqueHose({},known.profile()).entity);
    // The original disappears briefly. Confirmation is retained until expiry.
    assert(!serverHose::hoseMissingLongEnough(1600,1000,false));
    assert(serverHose::hoseMissingLongEnough(1600,1000,true));
    assert(serverHose::hoseMissingLongEnough(2500,1000,false));
    state=nextEquipment(state,true,false,!serverHose::hoseMissingLongEnough(1600,1000,false));
    assert(serverHose::uniqueHose({replacement},known.profile()).entity==&recreated);
    assert(!serverHose::uniqueHose({known,replacement},known.profile()).entity);
    update(false,false);
    assert(frames().size()==1&&sync::session==ownSession);
  }

  settings.spread=33;
  mount.offset.x=.1f;
  update(true,true);
  sent=frames();
  assert(sent.size()==2&&sent[1]["continuous"]==true&&sent[1]["flow"]==true&&sent[1]["mode"]==mode);
  assert(sent[1]["yaw"]==12&&sent[1]["pitch"]==-7&&sent[1]["spread"]==33&&sent[1]["mount"]==mountJson(mount));
  auto echo=sent[1];
  echo["player"]=22;echo["session"]=peerSession;
  sync::receive("waterfx.state",{{"payload",echo}});
  assert(sync::peers.at(22).integrated==integrated&&sync::peers.at(22).flow);
  if(integrated){
    auto &peer=sync::peers.at(22);
    peer.original.entity=&original;
    peer.originalJets.push_back(peer.original);
  }
  update(false,false);
  assert(frames().back()["flow"]==false&&frames().back()["equipped"]==true);
  state=nextEquipment(state,true,!integrated,false);
  update(true,true);
  sent=frames();
  assert(sent.size()==4&&sent.back()["equipped"]==false&&sent.back()["flow"]==false&&
      sent.back()["continuous"]==false&&sent.back()["sequence"]==4);
  echo=sent.back();
  echo["player"]=22;echo["session"]=peerSession;
  sync::receive("waterfx.state",{{"payload",echo}});
  assert(!sync::peers.at(22).equipped&&!sync::peers.at(22).flow);
  assert(!sync::peers.at(22).original.entity&&sync::peers.at(22).originalJets.empty());
  assert(sync::session==ownSession);
  std::cout << J(outbox).dump() << '\n';
  sync::reset();
}
}

int main(int argc,char **argv){
  replacement();
  assert(argc==2);
  const S routeName=argv[1];
  assert(routeName=="waterfx"||routeName=="manguera");
  route(routeName=="manguera");
}
