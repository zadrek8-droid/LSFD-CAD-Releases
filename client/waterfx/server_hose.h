#pragma once
#include "hose_identity.h"
// DL-R1 layouts verified against the local client RPCs 113 (accessory) and
// 75 (object-to-player, GTA opcode 069B). All reads are local.
namespace waterfx::serverHose {
inline constexpr unsigned objectCount=2100;
struct Pools {
  BYTE *ped=nullptr, *objects=nullptr;
};
inline bool pools(BYTE *session,BYTE *gamePed,Pools &result){
  BYTE *all=nullptr,*players=nullptr,*local=nullptr,*owner=nullptr;
  return SampFocus::read(session+0x3de,all)&&all &&
    SampFocus::read(all+8,players)&&players &&
    SampFocus::read(players+0x1e,local)&&local &&
    SampFocus::read(local,result.ped)&&result.ped &&
    SampFocus::read(result.ped+0x2a4,owner)&&owner==gamePed &&
    SampFocus::read(all+0x14,result.objects)&&result.objects;
}
inline bool readMount(const Pools &p,BYTE *gamePed,int slot,Mount &out,
                      BYTE *object=nullptr){
  out.slot=slot;
  if(slot<10){
    struct Accessory {int model,bone;std::array<float,9> transform;};
    Accessory a{};
    int active=0;
    if(!SampFocus::read(p.ped+0x4c+slot*4,active)||active!=1||
       !SampFocus::read(p.ped+0x74+slot*0x34,a)||
       !SampFocus::read(p.ped+0x27c+slot*4,out.wrapper)||!out.wrapper||
       !SampFocus::read(out.wrapper+0x40,out.entity)||!out.entity)return false;
    out.model=a.model;
    out.bone=a.bone;
    out.transform=a.transform;
    out.hand=a.bone==5||a.bone==6;
  }else{
    const int index=slot-10;
    if(!object){
      int active=0;
      if(!SampFocus::read(p.objects+4+index*4,active)||!active||
         !SampFocus::read(p.objects+0x20d4+index*4,object)||!object)return false;
    }
    out.wrapper=object;
    BYTE *attached=nullptr;
    std::array<float,3> offset{};
    std::array<float,4> rotation{};
    if(!SampFocus::read(object+0x40,out.entity)||!out.entity||
       !SampFocus::read(out.entity+0xfc,attached)||attached!=gamePed||
       !SampFocus::read(object+0x4e,out.model)||
       !SampFocus::read(out.entity+0x100,offset)||
       !SampFocus::read(out.entity+0x118,rotation))return false;
    std::copy(offset.begin(),offset.end(),out.transform.begin());
    std::copy(rotation.begin(),rotation.end(),out.transform.begin()+3);
  }
  return std::all_of(out.transform.begin(),out.transform.end(),
                     [](float n){return std::isfinite(n);});
}
inline bool atHand(BYTE *entity,BYTE *clump){
  BYTE *matrix=nullptr;
  Point position{};
  if(!SampFocus::read(entity+0x14,matrix)||!matrix||
     !SampFocus::read(matrix+0x30,position))return false;
  auto *hierarchy=rw<void*>(0x734A40,clump);
  if(!hierarchy)return false;
  auto *matrices=rw<Frame*>(0x7C5120,hierarchy);
  if(!matrices)return false;
  for(int tag:{24,34}){
    const int index=rw<int>(0x7C51A0,hierarchy,tag);
    if(index>=0&&index<128&&len(position-matrices[index].pos)<.50f)return true;
  }
  return false;
}

inline bool snapshot(const Pools &p,BYTE *ped,BYTE *clump,std::vector<Mount> &result){
  struct ObjectSlots {
    int active[objectCount];
    BYTE *objects[objectCount];
  } slots{};
  if(!SampFocus::read(p.objects+4,slots))return false;
  for(int i=0;i<10;++i){
    Mount mount;
    if(readMount(p,ped,i,mount))result.push_back(mount);
  }
  for(unsigned i=0;i<objectCount;++i){
    if(!slots.active[i]||!slots.objects[i])continue;
    Mount mount;
    if(readMount(p,ped,int(i)+10,mount,slots.objects[i])){
      mount.hand=atHand(mount.entity,clump);
      result.push_back(mount);
    }
  }
  return true;
}
inline bool enabled=true,renderHook=false;
inline DWORD gameThread=0;
inline BYTE *module=nullptr,*session=nullptr,*ped=nullptr,*clump=nullptr;
inline std::string scope;
inline ConfigJson learned=ConfigJson::object();
inline std::vector<Mount> before,seen,previous;
inline Mount selected;
inline ULONGLONG until=0,nextSample=0,withdrawUntil=0;
inline bool withdrawal=false,hidden=false;
inline ULONGLONG nextObserverAttempt=0;
inline void log(const std::string &message){
  cadlog::event(cadlog::Level::Info,"WaterFX hose",message);
}
inline void reset(){
  if(selected.entity)log("Replacement ended on state change");
  module=session=ped=clump=nullptr;
  scope.clear();
  selected={};
  before.clear();seen.clear();previous.clear();
  until=nextSample=withdrawUntil=0;
  withdrawal=hidden=false;
}
inline void (__thiscall *send)(void *,const char *);
inline void capture(){
  SampFocus f;
  BYTE *live=nullptr;
  int state=0;
  if(!f.identify()||!SampFocus::read(f.base+0x2aca24,live)||live!=session||
     !SampFocus::read(live+0x3cd,state)||state!=5)return;
  Pools p;
  std::vector<Mount> baseline;
  if(!pools(session,ped,p)||!snapshot(p,ped,clump,baseline)){
    until=withdrawUntil=0;
    withdrawal=false;
    return;
  }
  const auto now=GetTickCount64();
  withdrawal=selected.entity&&has(baseline,selected);
  withdrawUntil=withdrawal?now+2200:0;
  until=withdrawal?0:now+2200;
  nextSample=now;
  before=std::move(baseline);
  seen.clear();previous.clear();
  log("Observed /manguera before send | linked objects="+std::to_string(before.size()));
}
inline void __fastcall observe(void *input,void *,const char *line){
  if(GetCurrentThreadId()==gameThread&&enabled&&session&&isCommand(line)){
    try{capture();}
    catch(const std::exception &){
      until=withdrawUntil=0;
      withdrawal=false;
    }
  }
  send(input,line);
}
inline bool installObserver(const SampFocus &f){
  if(send)return true;
  auto *target=f.base+0x69340;
  constexpr BYTE signature[]={0x64,0xa1,0,0,0,0,0x6a,0xff};
  if(memcmp(target,signature,sizeof signature)||
     MH_CreateHook(target,reinterpret_cast<void*>(observe),reinterpret_cast<void**>(&send))!=MH_OK)
    return false;
  if(MH_EnableHook(target)==MH_OK)return true;
  MH_RemoveHook(target);
  send=nullptr;
  return false;
}
inline bool current(const Mount &mount,Mount &live){
  BYTE *net=nullptr;
  int state=0;
  Pools p;
  return mount.entity&&module&&SampFocus::read(module+0x2aca24,net)&&net==session&&
    SampFocus::read(net+0x3cd,state)&&state==5&&pools(session,ped,p)&&
    readMount(p,ped,mount.slot,live)&&live.same(mount);
}
inline bool current(const Mount &mount){
  Mount live;
  return current(mount,live);
}
inline void tick(const SampFocus &f,BYTE *net,BYTE *owner,BYTE *ownerClump,
                 const std::filesystem::path &cache){
  if(!enabled||!renderHook||!net||!owner||!ownerClump){reset();return;}
  const auto now=GetTickCount64();
  if(session!=net||ped!=owner||clump!=ownerClump){
    reset();
    scope=apparatusCad::tiller::sync::serverScope(net);
    if(scope.empty())return;
    if(now<nextObserverAttempt)return;
    if(!installObserver(f)){
      nextObserverAttempt=now+5000;
      log("Command observer unavailable");
      return;
    }
    module=f.base;session=net;ped=owner;clump=ownerClump;
    gameThread=GetCurrentThreadId();
  }
  Mount live;
  if(selected.entity&&!current(selected,live)){
    if(withdrawal&&now<=withdrawUntil&&live.wrapper!=selected.wrapper){
      const auto signature=selected.profile();
      if(!learned.contains(scope)||learned[scope]!=signature){
        learned[scope]=signature;
        if(const auto error=writeConfig(cache,learned))
          log("Could not save learned profile | Win32 "+std::to_string(error));
        else log("Learned profile from correlated equip and removal");
      }
    }
    log("Server hose changed or was removed");
    selected={};
    withdrawal=hidden=false;
  }
  if(!until||now<nextSample)return;
  if(now>until+300){
    until=0;
    log("Detection expired while game updates were suspended");
    return;
  }
  nextSample=now+75;
  Pools p;
  std::vector<Mount> after;
  if(!pools(session,ped,p)||!snapshot(p,ped,clump,after)){
    until=0;
    log("Detection cancelled because the object snapshot is unavailable");
    return;
  }
  for(const auto &mount:after){
    if(!mount.hand||has(before,mount)||has(seen,mount))continue;
    seen.push_back(mount);
    log("Candidate slot="+std::to_string(mount.slot)+" "+mount.profile().dump());
  }
  if(now<until){previous=std::move(after);return;}
  until=0;
  const auto profile=learned.find(scope);
  selected=identify(seen,previous,after,profile==learned.end()?ConfigJson{}:*profile);
  if(selected.entity)log("Identified server hose | "+selected.profile().dump());
  else log("Detection finished without a unique match | candidates="+std::to_string(seen.size()));
}
}
