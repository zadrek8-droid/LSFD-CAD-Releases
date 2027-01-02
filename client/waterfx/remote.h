#pragma once
namespace waterfx {
inline NozzleAsset remoteNozzle;
inline ULONGLONG remoteDraw=0;
inline BYTE *remoteOriginal(sync::Peer &peer){
  if(!peer.integrated||!serverHose::enabled||!peer.wrapper||!peer.pose.ped)return nullptr;
  const auto signature=serverHose::learned.find(sync::scope);
  serverHose::Pools pools{peer.wrapper};
  BYTE *all=nullptr;
  if(!SampFocus::read(sync::net+0x3de,all)||!all||
     !SampFocus::read(all+0x14,pools.objects)||!pools.objects)return nullptr;
  std::vector<serverHose::Mount> mounts;
  if(!serverHose::snapshot(pools,peer.pose.ped,peer.pose.clump,mounts))return nullptr;
  peer.possibleOriginal=std::any_of(mounts.begin(),mounts.end(),serverHose::eligible);
  const J profile=signature!=serverHose::learned.end()?*signature:peer.originalProfile;
  const auto match=serverHose::uniqueHose(mounts,profile);
  if(!match.entity){
    peer.originalCandidate=nullptr;
    return nullptr;
  }
  if(profile.is_null()&&peer.originalCandidate!=match.profile()){
    peer.originalCandidate=match.profile();
    return nullptr;
  }
  peer.originalSlot=match.slot;
  peer.originalProfile=match.profile();
  return match.entity;
}
inline bool remoteMountCurrent(const sync::Peer &peer,BYTE *object){
  if(!object||peer.originalSlot<0||peer.originalProfile.is_null())return false;
  serverHose::Pools pools{peer.wrapper};
  BYTE *all=nullptr;
  if(peer.originalSlot>=10&&(!SampFocus::read(sync::net+0x3de,all)||!all||
     !SampFocus::read(all+0x14,pools.objects)||!pools.objects))return false;
  serverHose::Mount mount;
  return serverHose::readMount(pools,peer.pose.ped,peer.originalSlot,mount)&&
    mount.entity==object&&mount.linked&&mount.visible&&mount.profile()==peer.originalProfile;
}
inline bool remoteValid(BYTE *player,BYTE *ped){
  BYTE state=0;
  BYTE flags=0,*clump=nullptr;
  float health=0;
  return player&&ped&&SampFocus::read(player+0x1a,state)&&(state==17||state==33)&&
    SampFocus::read(ped+0x18,clump)&&clump&&SampFocus::read(ped+0x540,health)&&health>0&&
    SampFocus::read(ped+0x46D,flags)&&!(flags&1);
}
inline bool remoteCurrent(unsigned id,const sync::Peer &peer){
  if(sync::lookup(id)!=peer.player)return false;
  BYTE *wrapper=nullptr,*clump=nullptr;
  auto *ped=sync::gamePed(peer.player,wrapper);
  return ped==peer.pose.ped&&wrapper==peer.wrapper&&remoteValid(peer.player,ped)&&
    SampFocus::read(ped+0x18,clump)&&clump==peer.pose.clump;
}
inline void updateRemote(ULONGLONG now){
  std::vector<std::pair<float,unsigned>> nearby;
  auto *local=findPed();
  const auto *matrix=local?field<Frame*>(local,0x14):nullptr;
  for(auto &[id,peer]:sync::peers){
    if(!peer.equipped||peer.retired)continue;
    auto *player=sync::lookup(id);
    if(peer.player&&player!=peer.player){
      sync::release(id,peer);
      peer.originalCheck=0;
      peer.originalProfile=nullptr;
      peer.originalSlot=-1;
    }
    peer.player=player;
    BYTE *wrapper=nullptr;
    auto *ped=sync::gamePed(player,wrapper);
    if(!sync::show||!matrix||!remoteValid(player,ped)){
      sync::release(id,peer);
      continue;
    }
    const auto *remoteMatrix=field<Frame*>(ped,0x14);
    const float distance=remoteMatrix?len(remoteMatrix->pos-matrix->pos):sync::distance;
    if(!(distance<sync::distance)){
      sync::release(id,peer);
      continue;
    }
    nearby.emplace_back(distance,id);
  }
  std::sort(nearby.begin(),nearby.end());
  unsigned visuals=0;
  const float dt=std::clamp(I::GetIO().DeltaTime,0.f,.1f);
  const float blend=1-std::exp(-18.f*dt);
  for(const auto &[distance,id]:nearby){
    auto &peer=sync::peers.at(id);
    if(visuals++>=sync::maxVisual){
      sync::release(id,peer);
      continue;
    }
    BYTE *wrapper=nullptr;
    auto *ped=sync::gamePed(peer.player,wrapper);
    auto *clump=field<BYTE*>(ped,0x18);
    if(ped!=peer.pose.ped||clump!=peer.pose.clump){
      sync::release(id,peer);
      peer.pose={ped,clump};
      peer.originalCheck=0;
    }
    peer.wrapper=wrapper;
    peer.range=distance;
    peer.shownYaw+=std::remainder(peer.yaw-peer.shownYaw,360.f)*blend;
    peer.shownPitch=mix(peer.shownPitch,peer.pitch,blend);
    unsigned count=0;
    maintainPose(peer.pose,now,animationHook,count);
    if(peer.integrated&&now>=peer.originalCheck){
      peer.hidden=remoteOriginal(peer);
      peer.originalCheck=now+(peer.hidden?1000:250);
    }
  }
  if(nearby.empty()&&remoteNozzle.attempted)remoteNozzle.clear();
}
inline void submitRemote(BYTE *ped){
  for(auto &[id,peer]:sync::peers){
    if(peer.pose.ped!=ped||!remoteCurrent(id,peer))continue;
    Frame bone{};
    if(!readHand(peer.pose.clump,bone))return;
    if(peer.integrated&&serverHose::enabled&&peer.possibleOriginal&&
       !remoteMountCurrent(peer,peer.hidden))return;
    if(!remoteNozzle.attempted&&!remoteNozzle.load(resourceDirectory,false))
      cadlog::event(cadlog::Level::Warning,"WATERFX_MFC",remoteNozzle.error);
    if(!remoteNozzle.clump)return;
    peer.hand=peer.mount.apply(bone);
    const auto submissions=remoteNozzle.submissions;
    remoteNozzle.submit(peer.hand);
    if(remoteNozzle.submissions!=submissions)peer.rendered=GetTickCount64();
    return;
  }
}
inline void drawRemote(const D3DMATRIX &view,const D3DMATRIX &projection,bool draw){
  const auto now=GetTickCount64();
  const float dt=remoteDraw?float(now-remoteDraw)/1000.f:.016f;
  remoteDraw=now;
  const Point right{view._11,view._21,view._31},up{view._12,view._22,view._32},
              forward{view._13,view._23,view._33};
  const Point listener=right*(-view._41)-up*view._42-forward*view._43;
  std::vector<std::pair<float,sync::Peer*>> streams;
  for(auto &[id,peer]:sync::peers){
    if(!peer.pose.ped||!remoteCurrent(id,peer)||
       (!peer.flow&&!peer.particles)){
      peer.particles.reset();
      continue;
    }
    if(!peer.rendered||now-peer.rendered>=150){
      Frame bone{};
      if(!readHand(peer.pose.clump,bone))continue;
      peer.hand=peer.mount.apply(bone);
    }
    streams.emplace_back(len(peer.hand.pos-listener),&peer);
  }
  std::sort(streams.begin(),streams.end(),[](const auto &a,const auto &b){return a.first<b.first;});
  RemoteCues cues{};
  unsigned voices=0,rays=0,considered=0;
  sync::activeStreams=0;
  std::array<Settings,sync::maxStreams> profiles{};
  std::array<GPU::StreamDraw,sync::maxStreams> batch{};
  unsigned draws=0;
  constexpr unsigned remoteBudget=4096;
  const auto quota=std::min<unsigned>(limits[settings.quality],remoteBudget)/
    std::max<unsigned>(1,std::min<unsigned>(unsigned(streams.size()),sync::maxStreams));
  for(const auto &[distance,peer]:streams){
    if(considered==sync::maxStreams||distance>=sync::distance){
      peer->particles.reset();
      continue;
    }
    ++considered;
    auto pose=gpu.emitter(peer->hand);
    if(peer->flow){
      ++sync::activeStreams;
      if(soundSettings.enabled&&sync::volume>0&&voices<remoteVoices){
        const auto offset=pose.origin-listener;
        const auto mix=soundPosition(len(offset),dot(offset,right),sync::volume/100.f);
        cues[voices++]={peer->session,{true,mix.gain,mix.pan,now}};
      }
    }
    if(!draw){
      peer->particles.reset();
      continue;
    }
    const float lod=std::clamp(1-distance/sync::distance,.12f,1.f);
    auto &profile=profiles[draws];
    profile=settings;
    profile.spread=peer->spread;
    profile.speed=peer->speed;
    profile.budget=std::max(128,int(quota*lod));
    profile.quality=std::min(settings.quality,distance<20?3:distance<40?1:0);
    profile.density*=lod;
    profile.mist*=lod;
    profile.splash*=lod;
    if(!peer->particles)peer->particles=std::make_unique<Flow>(unsigned(profile.budget),160);
    auto &effect=*peer->particles;
    pose.axis=aimDirection(pose.axis,peer->shownYaw,peer->shownPitch);
    const bool trace=distance<45;
    effect.tick(profile,pose,peer->flow,dt,lod,[&](Point from,Point to){
      return trace&&rays++<12?collide(from,to):Plane{};
    });
    if(!peer->flow&&effect.pool.empty()&&effect.rings.empty()){
      peer->particles.reset();
      continue;
    }
    batch[draws++]={&effect,&profile};
  }
  publishRemoteSound(std::move(cues));
  if(draws)gpu.draw(device,*batch[0].flow,streams.front().second->hand,*batch[0].settings,
    &view,&projection,false,batch.data(),draws);
}
}
