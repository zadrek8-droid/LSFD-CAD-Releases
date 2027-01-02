#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace waterfx {
struct SoundCue {
  bool active=false;
  float gain=0,pan=0;
  uint64_t time=0;
};
inline std::mutex soundMutex;
inline SoundCue soundCue;
inline std::atomic_bool soundSilent{true},remoteSilent{true};
inline void publishSound(SoundCue cue){
  if(!cue.active){soundSilent=true;return;}
  std::unique_lock lock(soundMutex,std::try_to_lock);
  if(!lock)return;
  soundCue=cue;
  soundSilent=false;
}
inline SoundCue readSound(){
  std::lock_guard lock(soundMutex);
  return soundSilent?SoundCue{}:soundCue;
}
inline constexpr unsigned remoteVoices=6;
struct RemoteCue {std::string session;SoundCue cue;};
using RemoteCues=std::array<RemoteCue,remoteVoices>;
inline RemoteCues remoteCues;
inline void publishRemoteSound(RemoteCues cues){
  if(!cues.front().cue.active){remoteSilent=true;return;}
  std::unique_lock lock(soundMutex,std::try_to_lock);
  if(!lock)return;
  remoteCues=std::move(cues);
  remoteSilent=false;
}
inline RemoteCues readRemoteSound(){
  std::lock_guard lock(soundMutex);
  return remoteSilent?RemoteCues{}:remoteCues;
}
struct SoundMix {float gain=0,pan=0;};
inline SoundMix soundPosition(float distance,float right,float volume){
  const float scaled=distance/6.f;
  return {volume/(1+scaled*scaled),std::clamp(right/std::max(2.f,distance),-.85f,.85f)};
}

// One stream owned by the existing audio worker. API names follow portable::Bass.
template<class Bass>
struct WaterLoop {
  Bass &api;
  uint32_t stream=0;
  uint64_t previous=0;
  float envelope=0,gain=0,pan=0;
  bool failed=false;
  explicit WaterLoop(Bass &engine):api(engine){}
  ~WaterLoop(){close();}
  WaterLoop(const WaterLoop &)=delete;
  void close(){
    if(stream)api.release(stream);
    stream=0;
    envelope=gain=pan=0;
  }
  template<class Report>
  void tick(const wchar_t *path,SoundCue cue,uint64_t now,Report report){
    const float dt=previous?float(std::min<uint64_t>(now-previous,100)):12.f;
    previous=now;
    const bool active=cue.active && now-cue.time<=750;
    if(!active)failed=false;
    if(active && !stream && !failed){
      constexpr uint32_t unicode=0x80000000u,loop=4u;
      stream=api.create(false,path,0,0,unicode|loop);
      if(!stream || !api.volume(stream,2,0) || !api.volume(stream,3,cue.pan) || !api.play(stream,false)){
        const int error=api.error();
        close();
        failed=true;
        report(error);
      }else pan=cue.pan;
    }
    if(!stream)return;
    envelope=std::clamp(envelope+(active?dt/60.f:-dt/120.f),0.f,1.f);
    if(active){
      const float blend=1-std::exp(-dt/32.f);
      gain+=(cue.gain-gain)*blend;
      pan+=(cue.pan-pan)*blend;
    }
    if(envelope<=0){close();return;}
    if(!api.volume(stream,2,envelope*gain) || !api.volume(stream,3,pan)){
      const int error=api.error();
      close();
      failed=active;
      report(error);
    }
  }
};
}
