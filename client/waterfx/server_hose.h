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
                      BYTE *object=nullptr,bool diagnostics=false,bool linkedOnly=false){
  out.slot=slot;
  if(slot<10){
    struct Accessory {int model,bone;std::array<float,9> transform;};
    Accessory a{};
    int active=0;
    if(!SampFocus::read(p.ped+0x4c+slot*4,active)||active!=1||
       !SampFocus::read(p.ped+0x74+slot*0x34,a)||
       !SampFocus::read(p.ped+0x27c+slot*4,out.wrapper))return false;
    out.model=a.model;
    out.bone=a.bone;
    out.transform=a.transform;
    out.hand=a.bone==5||a.bone==6;
    out.linked=true;
  }else{
    const int index=slot-10;
    if(!object){
      int active=0;
      if(!SampFocus::read(p.objects+4+index*4,active)||!active||
         !SampFocus::read(p.objects+0x20d4+index*4,object)||!object)return false;
    }
    out.wrapper=object;
    if(!SampFocus::read(object+0x4e,out.model))return false;
  }
  if(out.wrapper)SampFocus::read(out.wrapper+0x40,out.entity);
  if(out.entity){
    short model=0;
    BYTE flags=0;
    if(SampFocus::read(out.entity+0x22,model))out.gameModel=model;
    if(slot>=10&&SampFocus::read(out.entity+0x1c,flags))out.visible=(flags&0x80)!=0;
    if(slot>=10){
      std::array<float,3> offset{};
      std::array<float,4> rotation{};
      if(!SampFocus::read(out.entity+0xfc,out.parent))return false;
      out.linked=out.parent==gamePed;
      if(linkedOnly&&!out.linked)return false;
      if(out.parent){
        if(!SampFocus::read(out.entity+0x100,offset)||
           !SampFocus::read(out.entity+0x118,rotation))return false;
        std::copy(offset.begin(),offset.end(),out.transform.begin());
        std::copy(rotation.begin(),rotation.end(),out.transform.begin()+3);
      }
    }
    if(diagnostics){
      BYTE *matrix=nullptr;
      Frame frame{};
      out.positioned=SampFocus::read(out.entity+0x14,matrix)&&matrix&&
        SampFocus::read(matrix,frame)&&std::isfinite(len(frame.pos));
      if(out.positioned){
        out.position=frame.pos;
        if(slot>=10&&!out.parent)
          out.transform={frame.x.x,frame.x.y,frame.x.z,frame.y.x,frame.y.y,frame.y.z,
                         frame.z.x,frame.z.y,frame.z.z};
      }
    }
  }
  return std::all_of(out.transform.begin(),out.transform.end(),
                     [](float n){return std::isfinite(n);});
}

inline std::vector<Point> hands(BYTE *clump){
  std::vector<Point> result;
  if(!clump)return result;
  auto *hierarchy=rw<void*>(0x734A40,clump);
  if(!hierarchy)return result;
  auto *matrices=rw<Frame*>(0x7C5120,hierarchy);
  if(!matrices)return result;
  for(int tag:{24,34}){
    const int index=rw<int>(0x7C51A0,hierarchy,tag);
    if(index>=0&&index<128)result.push_back(matrices[index].pos);
  }
  return result;
}

inline void accessories(const Pools &p,BYTE *ped,std::vector<Mount> &result){
  for(int i=0;i<10;++i){
    Mount mount;
    if(readMount(p,ped,i,mount,nullptr,true))result.push_back(mount);
  }
}

inline bool attachedObjects(const Pools &p,BYTE *ped,BYTE *clump,std::vector<Mount> &result,
                            bool linkedOnly=true){
  struct ObjectSlots {
    int active[objectCount];
    BYTE *objects[objectCount];
  } slots{};
  if(!SampFocus::read(p.objects+4,slots))return false;
  const auto handPositions=hands(clump);
  for(unsigned i=0;i<objectCount;++i){
    if(!slots.active[i]||!slots.objects[i])continue;
    Mount mount;
    if(!readMount(p,ped,int(i)+10,mount,slots.objects[i],true,linkedOnly))continue;
    mount.hand=mount.positioned&&std::any_of(handPositions.begin(),handPositions.end(),
      [&](Point hand){return len(mount.position-hand)<.50f;});
    result.push_back(mount);
  }
  return true;
}
inline bool snapshot(const Pools &p,BYTE *ped,BYTE *clump,std::vector<Mount> &result,bool linkedOnly=true){
  accessories(p,ped,result);
  return attachedObjects(p,ped,clump,result,linkedOnly);
}
inline bool enabled=true,renderHook=false;
inline bool verbose=false;
inline bool saveLearned=false;
inline std::future<DWORD> cacheWrite;
inline DWORD gameThread=0;
inline BYTE *module=nullptr,*session=nullptr,*ped=nullptr,*clump=nullptr;
inline std::string scope;
inline ConfigJson learned=ConfigJson::object();
inline std::vector<Mount> before,seen,previous;
inline Mount selected;
inline ULONGLONG until=0,nextSample=0,withdrawUntil=0;
inline bool withdrawal=false,hidden=false;
inline BYTE *renderTarget=nullptr;
inline ULONGLONG missingSince=0,armedAt=0;
inline ULONGLONG nextRebind=0,nextKnownCheck=0;
inline unsigned diagnosticLines=0,omittedLines=0;
inline ConfigJson lastAnimations;
inline bool activationReported=false;
inline ULONGLONG nextObserverAttempt=0;
inline void log(const std::string &message){
  cadlog::event(cadlog::Level::Info,"WATERFX_SERVER_HOSE",message);
}
inline bool reserveDetail(){
  if(!verbose)return false;
  if(diagnosticLines<96){++diagnosticLines;return true;}
  ++omittedLines;
  return false;
}
inline void detail(const std::string &message){
  if(reserveDetail())log(message);
}

inline int baseModel(int model,BYTE *registryModule=module){
  if(model>=0||!registryModule)return model;
  // DL model registry used by RVA 0xCCC0 and 0xCE90.
  BYTE *registry=nullptr,*entries=nullptr;
  unsigned count=0;
  if(!SampFocus::read(registryModule+0x2aca28,registry)||!registry||
     !SampFocus::read(registry,entries)||!entries||
     !SampFocus::read(registry+4,count)||count>65536)return 0;
  for(unsigned i=0;i<count;++i){
    BYTE *entry=nullptr,type=0;
    int custom=0,base=0;
    if(SampFocus::read(entries+i*sizeof(BYTE*),entry)&&entry&&
       SampFocus::read(entry+0x10,custom)&&custom==model&&
       SampFocus::read(entry+7,type)&&type==2&&SampFocus::read(entry+0xc,base))return base;
  }
  return 0;
}

inline bool currentMount(const Pools &p,BYTE *owner,const Mount &mount,Mount &live){
  return mount.entity&&readMount(p,owner,mount.slot,live)&&
    live.entity&&live.visible&&live.same(mount);
}
inline std::string describe(const Mount &mount){
  auto data=mount.profile();
  data["slot"]=mount.slot<10?mount.slot:mount.slot-10;
  data["base_model"]=baseModel(mount.model);
  data["custom_model"]=mount.model<0?ConfigJson(mount.model):ConfigJson();
  data["game_model"]=mount.gameModel;
  data["linked_local"]=mount.linked;
  data["linked_other"]=mount.parent&&!mount.linked;
  data["near_hand"]=mount.hand;
  data["visible"]=mount.visible;
  if(mount.positioned) data["position"]={mount.position.x,mount.position.y,mount.position.z};
  return data.dump();
}

inline void detailMount(const std::string &label,const Mount &mount){
  if(reserveDetail())log(label+describe(mount));
}

inline ConfigJson animations(BYTE *ownerClump){
  std::set<std::array<int,3>> active;
  if(!ownerClump)return active;
  auto *item=rw<BYTE*>(0x4D15E0,ownerClump);
  for(unsigned i=0;item&&i<128;i++,item=rw<BYTE*>(0x4D6AB0,item)){
    unsigned short group=0;
    short id=0;
    BYTE *hierarchy=nullptr;
    int hash=0;
    if(SampFocus::read(item+0xe,group)&&SampFocus::read(item+0x2c,id)&&
       SampFocus::read(item+0x14,hierarchy)&&hierarchy&&SampFocus::read(hierarchy,hash))
      active.insert({group,id,hash});
  }
  return active;
}

inline void logSnapshot(const char *stage,const std::vector<Mount> &objects){
  if(!verbose)return;
  log(std::string(stage)+" snapshot | slots occupied="+std::to_string(objects.size()));
  for(const auto &mount:objects)
    if(mount.linked||mount.hand)detailMount(std::string(stage)+" ",mount);
}

inline void logChanges(const std::vector<Mount> &after){
  if(!verbose)return;
  size_t i=0,j=0;
  while(i<previous.size()||j<after.size()){
    if(j==after.size()||(i<previous.size()&&previous[i].slot<after[j].slot)){
      detailMount("Removed ",previous[i++]);
    }else if(i==previous.size()||after[j].slot<previous[i].slot){
      detailMount("Created ",after[j++]);
    }else{
      if(changed(previous[i],after[j])){
        const char *event=previous[i].entity!=after[j].entity||
          previous[i].wrapper!=after[j].wrapper?"Recreated ":"Modified ";
        detailMount(event,after[j]);
      }
      ++i;++j;
    }
  }
}

inline void activation(const std::string &message){
  if(activationReported)return;
  activationReported=true;
  log("Activation | "+message);
}

inline void reset(){
  if(until)log("Observation cancelled by session, character or option change");
  if(selected.entity)log("Replacement ended on state change");
  module=session=ped=clump=nullptr;
  scope.clear();
  selected={};
  before.clear();seen.clear();previous.clear();
  until=nextSample=withdrawUntil=0;
  withdrawal=hidden=false;
  renderTarget=nullptr;
  missingSince=armedAt=0;
  nextRebind=0;
  nextKnownCheck=0;
  activationReported=false;
}
inline void (__thiscall *send)(void *,const char *);
inline void capture(){
  SampFocus f;
  BYTE *live=nullptr;
  int state=0;
  log("Outgoing /manguera observed before forwarding");
  if(!f.identify()||!SampFocus::read(f.base+0x2aca24,live)||live!=session||
     !SampFocus::read(live+0x3cd,state)||state!=5){
    log("Before snapshot skipped: session changed before send");
    return;
  }
  if(until)log("Previous observation superseded by another /manguera");
  diagnosticLines=omittedLines=0;
  Pools p;
  std::vector<Mount> baseline;
  if(!pools(session,ped,p)||!snapshot(p,ped,clump,baseline,!verbose)){
    until=withdrawUntil=0;
    withdrawal=false;
    log("Before snapshot unavailable");
    return;
  }
  const auto now=GetTickCount64();
  withdrawal=selected.entity&&has(baseline,selected);
  withdrawUntil=withdrawal?now+5000:0;
  until=now+5000;
  nextSample=now;
  before=std::move(baseline);
  seen.clear();previous=before;
  logSnapshot("Before",before);
  if(verbose){
    lastAnimations=animations(clump);
    log("Before animations [group,id,hash] "+lastAnimations.dump());
  }
}
inline void __fastcall observe(void *input,void *,const char *line){
  if(GetCurrentThreadId()==gameThread&&enabled&&session&&isCommand(line)){
    try{capture();}
    catch(const std::exception &){
      until=withdrawUntil=0;
      withdrawal=false;
      log("Capture failed before forwarding");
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
    currentMount(p,ped,mount,live);
}
inline BYTE *currentEntity(){
  Mount live;
  return current(selected,live)?live.entity:nullptr;
}
inline bool current(const Mount &mount){
  Mount live;
  return current(mount,live);
}
inline void persistLearned(const std::filesystem::path &path){
  if(cacheWrite.valid()){
    if(cacheWrite.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    DWORD result=ERROR_WRITE_FAULT;
    try{result=cacheWrite.get();}catch(const std::exception &){}
    if(result)log("Could not save learned profile | Win32 "+std::to_string(result));
    else log("Learned profile from correlated equip and removal");
  }
  if(!saveLearned)return;
  std::packaged_task<DWORD()> task([path,snapshot=learned]{return writeConfig(path,snapshot);});
  auto result=task.get_future();
  try{std::thread(std::move(task)).detach();}
  catch(const std::system_error &){return;}
  cacheWrite=std::move(result);
  saveLearned=false;
}
inline void tick(const SampFocus &f,BYTE *net,BYTE *owner,BYTE *ownerClump,
                 const std::filesystem::path &cache){
  persistLearned(cache);
  if(!enabled||!net||!owner||!ownerClump){reset();return;}
  const auto now=GetTickCount64();
  if(session!=net||ped!=owner||clump!=ownerClump){
    reset();
    scope=apparatusCad::tiller::sync::serverScope(net);
    if(scope.empty())return;
    module=f.base;session=net;ped=owner;clump=ownerClump;
    gameThread=GetCurrentThreadId();
  }
  if(!send&&now>=nextObserverAttempt){
    if(!installObserver(f)){
      nextObserverAttempt=now+5000;
      log("Command observer unavailable");
    }
  }
  if(!selected.entity&&!until&&now>=nextKnownCheck){
    nextKnownCheck=now+500;
    const auto signature=learned.find(scope);
    Pools p;
    std::vector<Mount> mounts;
    if(signature!=learned.end()&&pools(session,ped,p)&&snapshot(p,ped,clump,mounts)){
      selected=uniqueHose(mounts,*signature);
      if(selected.entity){
        renderTarget=selected.entity;
        armedAt=now;
        log("Previously confirmed hose detected on local character");
      }
    }
  }
  if(selected.entity){
    renderTarget=currentEntity();
    if(!renderTarget&&!withdrawal&&now>=nextRebind){
      nextRebind=now+150;
      Pools p;
      std::vector<Mount> mounts;
      if(pools(session,ped,p)&&snapshot(p,ped,clump,mounts)){
        const auto replacement=uniqueHose(mounts,selected.profile());
        if(replacement.entity){
          selected=replacement;
          renderTarget=replacement.entity;
          hidden=false;
          log("Selected hose rebound after attachment recreation");
        }
      }
    }
    if(renderTarget)missingSince=0;
    else if(!missingSince)missingSince=now;
    const bool withdrawing=withdrawal&&now<=withdrawUntil;
    if(hoseMissingLongEnough(now,missingSince,withdrawing)){
      if(withdrawing){
        const auto signature=selected.profile();
        if(!learned.contains(scope)||learned[scope]!=signature){
          learned[scope]=signature;
          saveLearned=true;
        }
      }
      log("Selected hose remained absent; restoring original render");
      selected={};
      hidden=false;
      missingSince=armedAt=0;
      activationReported=false;
    }
  }
  if(!until||now<nextSample)return;
  if(now>until+500){
    until=0;
    log("Observation expired while game updates were suspended");
    return;
  }
  nextSample=now+100;
  Pools p;
  std::vector<Mount> after;
  if(!pools(session,ped,p)||!snapshot(p,ped,clump,after,!verbose)){
    until=0;
    log("Observation ended because the object snapshot is unavailable");
    return;
  }
  logChanges(after);
  if(verbose){
    const auto activeAnimations=animations(clump);
    if(activeAnimations!=lastAnimations){
      detail("Animations changed [group,id,hash] "+activeAnimations.dump());
      lastAnimations=activeAnimations;
    }
  }
  for(const auto &mount:after){
    if(!eligible(mount)||
       std::any_of(before.begin(),before.end(),[&](const Mount &old){
         return old.entity&&old.visible&&old.same(mount);
       })||has(seen,mount))continue;
    seen.push_back(mount);
    detailMount("Candidate | new or changed visible hand-linked mount | ",mount);
  }
  if(now<until){previous=std::move(after);return;}
  until=0;
  logSnapshot("After",after);
  if(verbose)log("After animations [group,id,hash] "+lastAnimations.dump());
  if(!selected.entity&&!withdrawal){
    const auto profile=learned.find(scope);
    selected=identify(seen,previous,after,profile==learned.end()?ConfigJson{}:*profile);
    for(const auto &mount:seen){
      const char *reason=selected.entity&&selected.same(mount)?"accepted":
        sameVisibleMount(after,mount)&&sameVisibleMount(previous,mount)?
          "discarded: competing live candidate":"discarded: absent, hidden or unstable at window end";
      detailMount(std::string("Candidate ")+reason+" | ",mount);
    }
    for(const auto &mount:after){
      if(has(seen,mount)||(!mount.linked&&!mount.hand))continue;
      const char *reason=!mount.linked?"not linked to the local character":
        !mount.hand?"no hand association":!mount.visible?"not visible":"already present or not streamed";
      detailMount(std::string("Excluded | ")+reason+" | ",mount);
    }
    if(selected.entity){
      renderTarget=selected.entity;
      armedAt=now;
      log("Identification accepted | "+describe(selected));
      if(!renderHook)activation("object render hook unavailable");
    }else log("Identification ended without an unambiguous live mount | candidates="+std::to_string(seen.size()));
  }else log(withdrawal?"Withdrawal observation complete":"Existing replacement retained");
  if(omittedLines) log("Diagnostic detail limit reached; omitted "+std::to_string(omittedLines)+" entries");
  withdrawal=false;
}
}
