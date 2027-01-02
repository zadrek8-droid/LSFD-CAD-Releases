#pragma once
#include "equipment.h"
namespace waterfx::sync {
inline bool enabled=true,show=true,supported=false;
inline int volume=70;
inline float distance=80.f;
inline BYTE *net=nullptr,*module=nullptr,*players=nullptr;
inline unsigned short localId=0xffff;
inline S scope,session,joinRequest;
inline ULONGLONG nextJoin=0,nextPulse=0,lastSent=0;
inline unsigned sequence=0,sent=0,received=0;
inline J previous;
inline constexpr unsigned maxVisual=24,maxStreams=8;
struct Peer {
  S session;
  unsigned revision=0;
  bool equipped=false,flow=false,continuous=false,integrated=false,retired=false;
  float yaw=0,pitch=0,spread=2,speed=23,shownYaw=0,shownPitch=0,range=0;
  Attachment mount=defaultMount;
  BYTE *player=nullptr,*wrapper=nullptr,*hidden=nullptr;
  ULONGLONG rendered=0,originalCheck=0;
  int originalSlot=-1;
  J originalProfile,originalCandidate;
  Frame hand{};
  PoseOwner pose;
  std::unique_ptr<Flow> particles;
};
inline std::map<unsigned,Peer> peers;
inline unsigned activeStreams=0;
inline BYTE *lookup(unsigned id){
  if(!players||!module||!net||id>=1004)return nullptr;
  BYTE *current=nullptr;
  int state=0;
  if(!SampFocus::read(module+0x2aca24,current)||current!=net||
     !SampFocus::read(net+0x3cd,state)||state!=5)return nullptr;
  using GetPlayer=BYTE*(__thiscall*)(BYTE*,unsigned short);
  return reinterpret_cast<GetPlayer>(module+0x10F0)(players,static_cast<unsigned short>(id));
}
inline BYTE *gamePed(BYTE *player,BYTE *&wrapper){
  BYTE *ped=nullptr;
  wrapper=nullptr;
  if(player&&SampFocus::read(player+4,wrapper)&&wrapper)
    SampFocus::read(wrapper+0x2a4,ped);
  return ped;
}
inline void release(unsigned id,Peer &peer){
  BYTE *wrapper=nullptr;
  auto *player=lookup(id);
  releasePose(peer.pose,player==peer.player?gamePed(player,wrapper):nullptr);
  peer.particles.reset();
  peer.wrapper=peer.hidden=nullptr;
  peer.originalCandidate=nullptr;
  peer.rendered=0;
}
inline void clear(){
  for(auto &[id,peer]:peers)release(id,peer);
  peers.clear();
  activeStreams=0;
  publishRemoteSound({});
}
inline void reset(){
  if(!session.empty())cadlog::event(cadlog::Level::Info,"WATERFX_MFC","Session ended");
  clear();
  session.clear();joinRequest.clear();
  sequence=0;nextJoin=nextPulse=lastSent=0;
  previous=nullptr;
}
inline void state(const J &data){
  const auto id=data.at("player").get<unsigned>();
  const auto token=data.at("session").get<S>();
  const auto revision=data.at("sequence").get<unsigned>();
  if(id>=1004||id==localId||token.size()!=36||!revision)return;
  auto it=peers.find(id);
  if(it!=peers.end()&&it->second.session==token&&it->second.revision>=revision)return;
  if(!data.at("equipped").get<bool>()){
    if(it!=peers.end()&&it->second.session==token){
      release(id,it->second);
      it->second.revision=revision;
      it->second.equipped=false;
      it->second.flow=false;
      it->second.continuous=false;
    }
    ++received;
    return;
  }
  const auto mount=decodeMount(data.at("mount"));
  const float yaw=bounded(data.at("yaw").get<float>(),-55,55);
  const float pitch=bounded(data.at("pitch").get<float>(),-40,40);
  const float speed=bounded(data.at("speed").get<float>(),6,48);
  const float spread=bounded(data.at("spread").get<float>(),2,82);
  const bool flowing=data.at("flow").get<bool>(),continuing=data.at("continuous").get<bool>();
  const bool integrated=data.at("mode")=="gamemode";
  auto &peer=peers[id];
  if(peer.session!=token){
    release(id,peer);
    peer={};
    peer.session=token;
    peer.shownYaw=yaw;peer.shownPitch=pitch;
  }
  peer.revision=revision;
  if(peer.integrated!=integrated){
    peer.originalProfile=nullptr;
    peer.originalCandidate=nullptr;
    peer.originalSlot=-1;
    peer.hidden=nullptr;
    peer.originalCheck=0;
  }
  peer.equipped=true;
  peer.mount=mount;
  peer.yaw=yaw;peer.pitch=pitch;peer.speed=speed;peer.spread=spread;
  peer.flow=flowing;peer.continuous=continuing;peer.integrated=integrated;
  ++received;
}
inline void receive(const S &op,const J &message){
  const auto &data=message["payload"];
  try{
    if(op=="connected"||op=="lost"){supported=false;reset();}
    else if(op=="session"){
      supported=data.value("waterfxVersion",0)==1;
      cadlog::event(supported?cadlog::Level::Info:cadlog::Level::Warning,"WATERFX_MFC",
        supported?"MFC supports WaterFX protocol 1":"MFC session does not advertise WaterFX protocol 1");
    }
    else if(op=="waterfx.snapshot"){
      if(joinRequest.empty()||message.value("requestId",S{})!=joinRequest||data.at("scope")!=scope){
        cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","WaterFX snapshot did not match the pending join");
        return;
      }
      const auto token=data.at("session").get<S>();
      const auto &states=data.at("states");
      if(token.size()!=36||!states.is_array()||states.size()>128)return;
      clear();
      session=token;
      joinRequest.clear();
      cadlog::event(cadlog::Level::Info,"WATERFX_MFC","Snapshot received");
      for(const auto &item:states)state(item);
    }else if(op=="waterfx.state"&&!session.empty())state(data);
    else if(op=="waterfx.remove"&&!session.empty()){
      const auto id=data.at("player").get<unsigned>();
      const auto it=peers.find(id);
      if(it!=peers.end()&&data.at("session")==it->second.session){
        release(id,it->second);
        peers.erase(it);
      }
    }else if(op=="error"&&!joinRequest.empty()&&message.value("requestId",S{})==joinRequest){
      cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","MFC rejected the WaterFX join request");
      joinRequest.clear();
    }else if(op=="waterfx.error"){
      const auto code=data.value("code",S{});
      if(code=="expired"||code=="join_required")reset();
      if(code=="slot_busy"||code=="room_full"||code=="invalid"){
        static ULONGLONG nextWarning=0;
        if(GetTickCount64()>=nextWarning){
          nextWarning=GetTickCount64()+10000;
          cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","State rejected | "+code);
        }
      }
    }
  }catch(const J::exception &){
    cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","Invalid WaterFX message");
  }catch(const std::runtime_error &){
    cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","Invalid WaterFX value");
  }
}
inline void tick(BYTE *base,BYTE *connection,Equipment equipment,bool fire,bool continuous,
                 float yaw,float pitch,const Settings &settings,const Attachment &mount){
  BYTE *pools=nullptr,*pool=nullptr;
  unsigned short id=0xffff;
  const auto nextScope=connection?apparatusCad::tiller::sync::serverScope(connection):S{};
  if(connection&&SampFocus::read(connection+0x3de,pools)&&pools&&
     SampFocus::read(pools+8,pool)&&pool)SampFocus::read(pool,id);
  if(!enabled||!supported||!online||nextScope.empty()||id>=1004||
     connection!=net||pool!=players||id!=localId||nextScope!=scope){
    if(online&&supported&&(!session.empty()||!joinRequest.empty()))
      sendOp("waterfx.sync",{{"action","leave"}});
    if(!session.empty()||!joinRequest.empty()||!peers.empty())reset();
    net=connection;module=base;players=pool;localId=id;scope=nextScope;
  }
  static const char *lastGate=nullptr;
  const char *gateStatus=!enabled?"Synchronization disabled":
    !online?"Waiting for CAD WebSocket":!supported?"Waiting for WaterFX protocol capability":
    !connection?"Waiting for connected SA-MP 0.3.DL-R1":scope.empty()?"SA-MP server scope unavailable":
    !players||localId>=1004?"SA-MP player identity unavailable":"SA-MP identity ready";
  if(gateStatus!=lastGate){
    cadlog::event(cadlog::Level::Info,"WATERFX_MFC",gateStatus);
    lastGate=gateStatus;
  }
  if(!enabled||!supported||!online||scope.empty()||localId>=1004)return;
  const auto now=GetTickCount64();
  if(session.empty()){
    if(now>=nextJoin){
      if(!joinRequest.empty())
        cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","WaterFX snapshot timed out");
      joinRequest=sendOp("waterfx.sync",{{"action","join"},{"scope",scope},{"player",localId}});
      cadlog::event(joinRequest.empty()?cadlog::Level::Warning:cadlog::Level::Info,"WATERFX_MFC",
        joinRequest.empty()?"WaterFX join could not be queued":"WaterFX join queued");
      nextJoin=now+10000;
    }
    return;
  }
  if(now>=nextPulse&&!sendOp("waterfx.sync",{{"action","pulse"}}).empty())nextPulse=now+4000;
  const bool active=equipment!=Equipment::None;
  const bool integrated=equipment==Equipment::Gamemode;
  if(!active&&previous.is_null())return;
  fire=active&&fire;
  const auto quantize=[](float v){return std::round(v*20.f)/20.f;};
  J data={{"action","state"},{"equipped",active},{"mode",integrated?"gamemode":"manual"},
          {"flow",fire},{"continuous",fire&&continuous},{"yaw",quantize(yaw)},{"pitch",quantize(pitch)},
          {"speed",settings.speed},{"spread",settings.spread},{"mount",mountJson(mount)}};
  const bool important=previous.is_null()||
    previous["equipped"]!=data["equipped"]||previous["flow"]!=data["flow"]||
    previous["mode"]!=data["mode"]||previous["continuous"]!=data["continuous"];
  if(data==previous||(!important&&(!active||now-lastSent<66)))return;
  auto frame=data;
  frame["sequence"]=sequence+1;
  if(!sendOp("waterfx.sync",frame).empty()){
    if(previous.is_null()||previous["equipped"]!=data["equipped"]||previous["mode"]!=data["mode"])
      cadlog::event(cadlog::Level::Info,"WATERFX_MFC",
        S(active?"Equipment published | ":"Unequip published | ")+(integrated?"gamemode":"manual"));
    ++sequence;++sent;
    lastSent=now;
    previous=std::move(data);
  }
}
}
