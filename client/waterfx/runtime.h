#pragma once
#include <future>
#include <thread>
#include "config.h"
#include "audio.h"
#include "server_hose.h"
#include "equipment.h"
#include "streaming.h"
#include "performance.h"
namespace waterfx {
inline Flow flow;
inline GPU gpu;
inline Settings settings;
inline LockSettings lockSettings;
inline SoundSettings soundSettings;
inline FlowLock flowLock;
inline FocusInput focusInput;
inline ULONGLONG noticeStart=0;
inline FlowLock::Notice notice=FlowLock::Notice::None;
inline bool deviceLost=false;
inline ULONGLONG nextDeviceRetry=0;
inline float aimSensitivity=.18f;
inline float aimYaw=0,aimPitch=0,targetYaw=0,targetPitch=0;
inline bool aiming=false;
inline ULONGLONG hudStart=0,hudLast=0;
inline float hudInitial=0;
inline bool controls();
inline float hudAlpha(ULONGLONG now,ULONGLONG start,ULONGLONG last,float initial=0){
  if(!start)return 0;
  auto fadeStart=std::max(start+80,last+200);
  float t=now<fadeStart?sat(float(now-start)/80):1-sat(float(now-fadeStart)/200);
  const float eased=t*t*(3-2*t);
  return now<fadeStart?mix(initial,1,eased):eased;
}
inline Point aimDirection(Point forward,float yawDegrees,float pitchDegrees){
  const Point right=unit(cross(forward,std::abs(forward.z)>.999f?Point{0,1,0}:Point{0,0,1}));
  const Point up=cross(right,forward);
  const float yaw=yawDegrees*tau/360,pitch=pitchDegrees*tau/360;
  return unit((forward*std::cos(yaw)+right*std::sin(yaw))*std::cos(pitch)+up*std::sin(pitch));
}
inline bool equipped=false,firing=false,worldReady=false,loaded=false;
inline performance::Phase phase(){
  return firing?performance::Spraying:equipped?performance::Equipped:performance::Off;
}
inline std::atomic_bool toggle{false};
inline bool automaticEquip=false;
inline Equipment equipment=Equipment::None;
inline std::atomic_int wheel{0};
inline std::atomic_bool narrow{false};
inline BYTE *pedOwner=nullptr,*clumpOwner=nullptr,*assoc=nullptr,*sessionOwner=nullptr;
inline LONGLONG lastDraw=0;
inline unsigned hoseAssociations=0,animationStarts=0,movementTransitions=0;
inline float poseTime=0,poseSpeed=0,poseBlend=0;
inline bool moving=false;
inline ULONGLONG movementSince=0;
inline const char *animationState(){
  return !equipped?"UNEQUIPPED":moving?"EQUIPPED_MOVING":"EQUIPPED_IDLE";
}
inline Frame renderedHand{};
inline bool renderedHandValid=false;
inline std::string message;
inline const char *passStatus="Waiting for world pass";
inline const char *loggedStatus=nullptr;
inline void status(const char *value){
  passStatus=value;
  static ULONGLONG nextLog=0;
  if(gpu.debug && loggedStatus!=value && GetTickCount64()>=nextLog){
    nextLog=GetTickCount64()+1000;
    loggedStatus=value;
    cadlog::event(cadlog::Level::Info,"WaterFX",value);
  }
}
template<class T> T &field(BYTE *base,int n){return *reinterpret_cast<T*>(base+n);}
}
#include "pose.h"
#include "sync.h"
inline void waterfxReceive(const S &op,const J &message){waterfx::sync::receive(op,message);}
namespace waterfx {
inline PoseOwner localPose;
inline bool animationHook=false;
inline Attachment attachment=defaultMount;
inline NozzleAsset customNozzle,vanillaNozzle;
inline NozzleFiles nozzleFiles;
inline bool nozzleFilesReady=false;
inline WaterUpload waterUpload;
inline void prepareNozzle(){
  static std::future<NozzleFiles> pending;
  if(nozzleFilesReady)return;
  if(!pending.valid()){
    std::packaged_task<NozzleFiles()> task([base=resourceDirectory]{return NozzleFiles::load(base);});
    auto result=task.get_future();
    try{std::thread(std::move(task)).detach();}
    catch(const std::system_error &){return;}
    pending=std::move(result);
  }
  if(pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
  try{nozzleFiles=pending.get();}catch(const std::exception &){}
  nozzleFilesReady=true;
  if(nozzleFiles.valid)gpu.local=nozzleFiles.outlet;
  else cadlog::event(cadlog::Level::Warning,"WaterFX","Invalid or unavailable nozzle.wfx emitter");
}
inline bool attachmentDiagnostics=false,showOutlet=false,boneValid=false;
inline int attachmentTest=3;
inline Point modelPosition{},outletPosition{};
inline ImVec2 axisScreen[4]{},outletScreen[2]{};
inline bool axesOnscreen=false,outletOnscreen=false;
inline ULONGLONG lastModelPass=0;
inline bool pedRenderHook=false;
inline const auto &configPath(){
  static const auto path=configDirectory();
  return path;
}
template<class Decode>
bool loadConfig(const std::filesystem::path &path,Decode decode){
  if(path.empty())return false;
  std::error_code error;
  if(!std::filesystem::exists(path,error) && !error)return false;
  try{
    std::ifstream file(path);
    if(!file)throw std::system_error(errno,std::generic_category(),"open");
    decode(ConfigJson::parse(file));
    return true;
  }catch(const std::exception &e){
    cadlog::event(cadlog::Level::Warning,"WaterFX","Read "+path.u8string()+": "+e.what());
    return false;
  }
}
inline void saveLocal(const char *name,const ConfigJson &data,const char *success){
  const auto &dir=configPath();
  const auto path=dir.empty()?dir:dir/name;
  DWORD error=writeConfig(path,data);
  message=error?"WaterFX settings could not be saved. See LSFD_CAD.log.":success;
  if(error)cadlog::event(cadlog::Level::Warning,"WaterFX",
    "Write "+(path.empty()?std::string("%LOCALAPPDATA%/LSFD CAD/WaterFX/")+name:path.u8string())+
    ": Win32 "+std::to_string(error)+cadlog::errorText(error));
}
inline void saveAttachment(){
  saveLocal("waterfx-transform.json",mountJson(attachment),"Transform saved");
}
inline void attachmentPanel(){
  I::Checkbox("Enable attachment tests",&attachmentDiagnostics);
  if(!attachmentDiagnostics)return;
  I::Combo("Test",&attachmentTest,"A - Vanilla Object\0B - Custom Model World Render\0C - Bone Attachment\0D - Complete Nozzle\0");
  I::Checkbox("Show outlet marker",&showOutlet);
  const auto &asset=attachmentTest==0?vanillaNozzle:customNozzle;
  I::TextWrapped("Resource path: %s",asset.path.empty()?"Waiting for equip":asset.path.c_str());
  I::Text("DFF loaded: %s | TXD loaded: %s",asset.clump?"yes":"no",asset.dict?"yes":"no");
  I::Text("Clump valid: %s | Model instance valid: %s",asset.clump?"yes":"no",asset.geometries?"yes":"no");
  I::Text("Geometry count: %u | Atomic count: %u",asset.geometries,asset.atomics);
  I::Text("Bone matrix valid: %s | Sphere radius: %.3f",boneValid?"yes":"no",asset.radius);
  I::Text("World position: %.3f, %.3f, %.3f",modelPosition.x,modelPosition.y,modelPosition.z);
  I::Text("Emitter position: %.3f, %.3f, %.3f",outletPosition.x,outletPosition.y,outletPosition.z);
  I::Text("Render callback: %s | Submissions: %u",
    !pedRenderHook?"unavailable":lastModelPass&&GetTickCount64()-lastModelPass<1000?"active":"waiting",asset.submissions);
  I::Text("Animation state: %s",animationState());
  I::Text("Active animation: %s",assoc?"CHAINSAW:csaw_part (pose)":hoseAssociations?"External csaw_part":"None");
  I::Text("Association count: %u",hoseAssociations);
  I::Text("Current time: %.4f s | Playback speed: %.2f | Blend: %.2f",poseTime,poseSpeed,poseBlend);
  I::Text("Animation restart count: %u | Idle/moving transitions: %u",
          animationStarts?animationStarts-1:0,movementTransitions);
  I::TextWrapped("Last error: %s",asset.error.empty()?"None reported":asset.error.c_str());
}
inline void attachmentMarkers(){
  if(!equipped||!attachmentDiagnostics||!lastModelPass||GetTickCount64()-lastModelPass>500)return;
  auto *draw=I::GetForegroundDrawList();
  if(attachmentTest==2&&axesOnscreen){
    draw->AddCircleFilled(axisScreen[0],4,IM_COL32_WHITE);
    for(int i=0;i<3;i++)draw->AddLine(axisScreen[0],axisScreen[i+1],
      i==0?IM_COL32(255,70,70,255):i==1?IM_COL32(90,255,110,255):IM_COL32(95,185,255,255),3);
  }
  if(showOutlet&&outletOnscreen&&(attachmentTest==1||attachmentTest==3)){
    draw->AddCircleFilled(outletScreen[0],4,IM_COL32(255,195,60,255));
    draw->AddLine(outletScreen[0],outletScreen[1],IM_COL32(255,195,60,255),2);
  }
}
inline void readSettings(){
  if(loaded)return;
  loaded=true;
  const auto load=[&](const char *name,auto decode){
    const auto &dir=configPath();
    if(!dir.empty()){
      auto path=dir/name;
      std::error_code error;
      if(std::filesystem::exists(path,error)||error)return loadConfig(path,decode);
    }
    return loadConfig(dataDirectory/name,decode);
  };
  if(!load("waterfx-transform.json",[](const ConfigJson &data){attachment=decodeMount(data);}))
    loadConfig(resourceDirectory/"waterfx-transform.defaults.json",
      [](const ConfigJson &data){attachment=decodeMount(data);});
  load("waterfx.json",[](const ConfigJson &data){
    decodeStudio(data,settings,aimSensitivity,lockSettings,soundSettings);
    sync::show=data.value("remoteWaterFX",true);
    sync::volume=std::clamp(data.value("remoteWaterVolume",70),0,100);
    sync::distance=bounded(data.value("remoteRenderDistance",80.f),20,120);
    serverHose::enabled=data.value("automaticServerHoseReplacement",true);
  });
  if(!configPath().empty())
    loadConfig(configPath()/"server-hoses.json",[](const ConfigJson &data){
      if(data.is_object())serverHose::learned=data;
    });
}
inline void saveSettings(){
  auto data=studioJson(settings,aimSensitivity,lockSettings,soundSettings);
  data["remoteWaterFX"]=sync::show;
  data["remoteWaterVolume"]=sync::volume;
  data["remoteRenderDistance"]=sync::distance;
  data["automaticServerHoseReplacement"]=serverHose::enabled;
  saveLocal("waterfx.json",data,"Saved waterfx.json");
}
inline void mountControl(const char *label,float &value,float min,float max){
  I::PushID(label);
  I::SetNextItemWidth(140);
  I::SliderFloat("##slider",&value,min,max,"%.4f",ImGuiSliderFlags_AlwaysClamp);
  I::SameLine();
  I::SetNextItemWidth(100);
  float typed=value;
  if(I::InputFloat("##value",&typed,0,0,"%.6f") && std::isfinite(typed))
    value=std::clamp(typed,min,max);
  I::SameLine();
  I::TextUnformatted(label);
  I::PopID();
}
inline void studio(){
  if(!I::CollapsingHeader("WaterFX Studio"))return;
  readSettings();
  I::PushID("WaterFX");
  I::TextColored(mint,"Local nozzle   /   %s",equipped?"EQUIPPED":"OFF");
  if(I::Checkbox("Automatic Server Hose Replacement",&serverHose::enabled))saveSettings();
  I::SameLine();
  I::TextUnformatted(serverHose::enabled?"Enabled":"Disabled");
  if(I::Checkbox("Remote WaterFX",&sync::show))saveSettings();
  I::SliderInt("Remote Water Volume",&sync::volume,0,100,"%d%%");
  if(I::IsItemDeactivatedAfterEdit())saveSettings();
  I::SliderFloat("Remote Render Distance",&sync::distance,20,120,"%.0f m");
  if(I::IsItemDeactivatedAfterEdit())saveSettings();
  I::TextWrapped("/waterfx   |   LMB: spray   |   Left Alt + mouse: aim   |   Alt + wheel: spread   |   Alt + MMB: straight");
  if(I::CollapsingHeader("Attachment Settings")){
    I::TextWrapped("Equip /waterfx and move the CAD window aside to preview the right-hand mount.");
    mountControl("Position X",attachment.offset.x,-2,2);
    mountControl("Position Y",attachment.offset.y,-2,2);
    mountControl("Position Z",attachment.offset.z,-2,2);
    mountControl("Rotation X",attachment.angles.x,-180,180);
    mountControl("Rotation Y",attachment.angles.y,-180,180);
    mountControl("Rotation Z",attachment.angles.z,-180,180);
    float uniform=attachment.scale.x;
    mountControl("Scale",uniform,.05f,4.f);
    attachment.scale={uniform,uniform,uniform};
    if(I::Button("Save Transform"))saveAttachment();
    I::SameLine();
    if(I::Button("Reset to Default"))attachment=defaultMount;
  }
  for(int i=0;i<4;i++){
    if(i%2)I::SameLine();
    if(I::Button(names[i],ImVec2(145,0)))settings.spread=patterns[i].angle;
  }
  if(I::Combo("Quality",&settings.quality,"Low\0Medium\0High\0Ultra\0"))
    settings.budget=limits[settings.quality];
  for(auto &c:sliders)I::SliderFloat(c.name,&(settings.*c.value),c.lo,c.hi,
       c.hi<.1f?"%.3f":"%.2f",ImGuiSliderFlags_AlwaysClamp);
  I::SliderInt("Max particles",&settings.budget,128,8192,"%d",ImGuiSliderFlags_AlwaysClamp);
  I::SliderFloat("Aim sensitivity",&aimSensitivity,.03f,.8f,"%.3f deg/count");
  I::Checkbox("Water Sound",&soundSettings.enabled);
  I::SliderInt("Water Volume",&soundSettings.volume,0,100,"%d%%",ImGuiSliderFlags_AlwaysClamp);
  I::Checkbox("Continuous Flow Lock",&lockSettings.enabled);
  I::SliderFloat("Activation Time",&lockSettings.seconds,2,10,"%.1f s",ImGuiSliderFlags_AlwaysClamp);
  if(I::Button("Restore defaults")){settings={};aimSensitivity=.18f;lockSettings={};soundSettings={};}
  I::SameLine();if(I::Button("Save JSON"))saveSettings();
  if(!message.empty())I::TextWrapped("%s",message.c_str());
  if(!I::CollapsingHeader("WaterFX Diagnostics")){I::PopID();return;}
  if(I::Checkbox("Measure WaterFX frame costs",&performance::enabled)){
    for(auto &group:performance::samples)for(auto &sample:group)sample={};
    performance::lastFrame={};
  }
  if(performance::enabled){
    const char *phases[]{"Unequipped","Equipped, flow closed","Spraying"};
    for(int p=0;p<performance::PhaseCount;++p){
      I::TextUnformatted(phases[p]);
      for(int w=0;w<performance::WorkCount;++w){
        const auto &sample=performance::samples[p][w];
        if(sample.count)I::Text("%s  %.3f ms avg / %.3f ms max  (%llu)",
          performance::workNames[w],sample.total/(1000.0*sample.count),sample.peak/1000.0,
          static_cast<unsigned long long>(sample.count));
      }
    }
  }
  if(I::Checkbox("Visibility diagnostics",&gpu.debug))loggedStatus=nullptr;
  if(gpu.debug){
    I::Checkbox("Emitter and direction",&gpu.markers);
    I::Checkbox("Opaque particles",&gpu.opaque);
    I::Checkbox("Water core",&gpu.coreVisible);
    const char *layers[]={"Primary drops","Streaks","Fine mist","Surface crown","Ground impact","Breakup","Mist expansion"};
    for(int i=0;i<LayerCount;i++)I::Checkbox(layers[i],&gpu.visible[i]);
    I::Text("Pass: %s",passStatus);
    I::Text("Resources: %s | Atlases %d/7 | Core maps %d/4",gpu.loading,gpu.level<0?0:7,gpu.level<0?0:4);
    const auto &p=flow.last;
    I::Text("Emitter %.3f %.3f %.3f",p.origin.x,p.origin.y,p.origin.z);
    I::Text("Direction %.3f %.3f %.3f",p.axis.x,p.axis.y,p.axis.z);
    I::TextUnformatted("Fixed-function DX9 (no HLSL shaders)");
    I::Text("Particles %u | Submissions %u | Draw calls %u",unsigned(flow.pool.size()),gpu.submissions,gpu.draws);
    I::Text("Last render error: %08lX",(unsigned long)gpu.lastError);
    I::Text("Animation %s | Spray %s",assoc?"active":"pending",flow.active?"on":"off");
  }
  const auto remoteEquipped=std::count_if(sync::peers.begin(),sync::peers.end(),[](const auto &entry){
    return entry.second.equipped&&!entry.second.retired;
  });
  const auto cues=readRemoteSound();
  const auto audio=std::count_if(cues.begin(),cues.end(),[](const auto &entry){
    return entry.cue.active&&GetTickCount64()-entry.cue.time<=750;
  });
  I::Text("MFC WaterFX Sync: %s | Local: %s / %s",
    !online?"offline":sync::session.empty()?"joining":"online",
    equipped?"equipped":"off",firing?"flow":"closed");
  I::Text("Remote equipped %u | streams %u | audio %u",unsigned(remoteEquipped),sync::activeStreams,unsigned(audio));
  I::Text("Updates sent %u / received %u | Animation override %s",sync::sent,sync::received,
    !animationHook?"unavailable":automaticEquip&&assoc?"active":"ready");
  attachmentPanel();
  I::PopID();
}
inline void hud(){
  if(!controls())return;
  const auto now=GetTickCount64();
  const float notification=hudAlpha(now,noticeStart,noticeStart);
  const float alpha=notification>0?notification:hudAlpha(now,hudStart,hudLast,hudInitial);
  if(alpha<=0)return;
  const auto color=[alpha](ImU32 rgba){
    return (rgba&0xffffffu)|(ImU32(float(rgba>>24)*alpha)<<24);
  };
  char line[96];
  const float spread=flow.active?flow.angle:settings.spread;
  if(notification>0)
    snprintf(line,sizeof line,"%s",notice==FlowLock::Notice::Locked?"FLOW LOCKED":"FLOW CLOSED");
  else snprintf(line,sizeof line,"%s   %d%%    /    %s",names[nearest(spread)],
     int((spread-2)*1.25f+.5f),firing?"FLOW":"READY");
  auto box=I::GetIO().DisplaySize;
  auto dims=I::CalcTextSize(line);
  float x=(box.x-dims.x)*.5f,y=box.y*.885f;
  auto *canvas=I::GetForegroundDrawList();
  canvas->AddRectFilled({x-15,y-9},{x+dims.x+15,y+dims.y+9},color(IM_COL32(11,21,34,213)),5);
  if(notification<=0)canvas->AddRectFilled({x-14,y+dims.y+6},{x-12+(dims.x+26)*(spread-2)/80,y+dims.y+9},
                        color(IM_COL32(84,202,228,255)));
  canvas->AddText({x,y},firing?color(IM_COL32(140,226,206,255)):color(IM_COL32(237,244,251,255)),line);
}
inline bool controls(){
  if(!gameInputHookReady||!equipped||safe||opened||!foreground()||lostFocus||radioOwns||radioHeld()||mdtOwns||apparatusOwns||
      *reinterpret_cast<BYTE*>(0xBA67A4+0x5C))return false;
  SampFocus focus;
  return focus.sample()&&!focus.busy&&focus.mode==0;
}
inline void cancelInput(bool held){
  publishSound({});
  flowLock.cancel(held);
  firing=aiming=false;
  targetYaw=aimYaw;targetPitch=aimPitch;
  wheel=0;narrow=false;
  hudLast=hudStart=noticeStart=0;
}
inline unsigned heldControls(){
  return (GetAsyncKeyState(VK_LBUTTON)<0?FocusInput::Left:0u) |
    (GetAsyncKeyState(VK_MENU)<0?FocusInput::Alt:0u) |
    (GetAsyncKeyState(VK_MBUTTON)<0?FocusInput::Middle:0u);
}
inline unsigned sampleControls(){
  const unsigned held=heldControls();
  focusInput.release((FocusInput::Left|FocusInput::Alt|FocusInput::Middle)&~held);
  return held&~focusInput.blocked();
}
inline void updateFlowInput(bool allowed){
  if(focusInput.takeInterruption()){
    cancelInput(false);
    flow.clear();
    lastDraw=0;
  }
  const auto now=GetTickCount64();
  const auto transition=flowLock.sample((sampleControls()&FocusInput::Left)!=0,allowed,
    lockSettings.enabled,now,automaticEquip?5000u:uint64_t(lockSettings.seconds*1000));
  if(transition!=FlowLock::Notice::None){notice=transition;noticeStart=now;}
  firing=allowed && flowLock.active();
}
inline void beforeReset(){
  gpu.releaseDeviceObjects();
  for(auto &[id,peer]:sync::peers){
    peer.particles.reset();
    peer.rendered=0;
  }
  sync::activeStreams=0;
  publishRemoteSound({});
  lastDraw=0;
  flow.clear();
  if(equipped){
    if(!(focusInput.blocked()&FocusInput::Interrupted))
      focusInput.interrupt(heldControls());
    cancelInput(false);
  }
  if(!deviceLost && equipped)
    cadlog::event(cadlog::Level::Info,"WaterFX","DX9 Reset requested");
  deviceLost=true;nextDeviceRetry=0;
}
inline bool restoreDeviceObjects(IDirect3DDevice9 *d){
  if(gpu.level>=0){
    const auto now=GetTickCount64();
    if(now<nextDeviceRetry)return false;
    const HRESULT hr=gpu.createDeviceObjects(d);
    if(FAILED(hr)){
      nextDeviceRetry=now+1000;
      cadlog::event(cadlog::Level::Warning,"WaterFX","DX9 recovery failed: "+std::to_string(hr));
      return false;
    }
    cadlog::event(cadlog::Level::Info,"WaterFX","DX9 WaterFX resources restored");
  }
  deviceLost=false;
  nextDeviceRetry=0;
  return true;
}
inline void afterReset(IDirect3DDevice9 *d,HRESULT hr){
  if(SUCCEEDED(hr)){
    nextDeviceRetry=0;
    restoreDeviceObjects(d);
  }else if(equipped || !sync::peers.empty()){
    cadlog::event(cadlog::Level::Warning,"WaterFX","DX9 Reset failed: "+std::to_string(hr));
  }
}
inline bool deviceReady(){
  const HRESULT hr=device->TestCooperativeLevel();
  if(hr!=D3D_OK){
    if(!deviceLost){
      beforeReset();
      cadlog::event(cadlog::Level::Info,"WaterFX","DX9 device unavailable: "+std::to_string(hr));
    }
    return false;
  }
  return !deviceLost || restoreDeviceObjects(device);
}
inline bool mouse(UINT msg,WPARAM w){
  if(msg==WM_KILLFOCUS || msg==WM_SETFOCUS || msg==WM_ACTIVATEAPP ||
     msg==WM_CANCELMODE || msg==WM_DESTROY){
    focusInput.interrupt(heldControls());
    publishSound({});
    return false;
  }
  if(msg==WM_LBUTTONUP || msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK)
    focusInput.release(FocusInput::Left);
  if(msg==WM_MBUTTONUP || msg==WM_MBUTTONDOWN)
    focusInput.release(FocusInput::Middle);
  if(!equipped || (msg!=WM_MOUSEWHEEL && msg!=WM_MBUTTONDOWN && msg!=WM_MBUTTONUP) ||
     !(sampleControls()&FocusInput::Alt) || !controls())return false;
  if(msg==WM_MOUSEWHEEL)wheel.fetch_add(GET_WHEEL_DELTA_WPARAM(w));
  if(msg==WM_MBUTTONDOWN)narrow=true;
  return true;
}
inline void pads(bool after){
  if(!equipped)return;
  const bool allowed=controls();
  const unsigned held=sampleControls();
  const bool alt=allowed && (held&FocusInput::Alt);
  const bool steer=alt && GetAsyncKeyState(VK_LMENU)<0 &&
    GetAsyncKeyState(VK_TAB)>=0 && GetAsyncKeyState(VK_CONTROL)>=0;
  static bool middle=false;
  if(!after){
    const bool pressed=(held&FocusInput::Middle)!=0;
    if(pressed && !middle && alt)narrow=true;
    middle=pressed;
    if(allowed)for(int i=0;i<3;i++){
      auto *mouseState=reinterpret_cast<BYTE*>(0xB73404+20*i);
      mouseState[0]=0;
      if(alt){mouseState[2]=mouseState[3]=mouseState[4]=0;field<float>(mouseState,8)=0;}
    }
    return;
  }
  aiming=steer;
  if(!steer){targetYaw=aimYaw;targetPitch=aimPitch;}
  if(!allowed)return;
  // UpdatePads has populated NewMouseControllerState from the device.
  if(steer){
    auto *mouseState=reinterpret_cast<BYTE*>(0xB73418);
    targetYaw=std::clamp(targetYaw+field<float>(mouseState,12)*aimSensitivity,-55.f,55.f);
    targetPitch=std::clamp(targetPitch+field<float>(mouseState,16)*aimSensitivity,-40.f,40.f);
  }
  for(int i=0;i<3;i++){
    auto *m=reinterpret_cast<BYTE*>(0xB73404+20*i);
    m[0]=0;
    if(steer)field<float>(m,12)=field<float>(m,16)=0;
    if(alt){m[2]=m[3]=m[4]=0;field<float>(m,8)=0;}
  }
  if(after){
    auto *pad=reinterpret_cast<BYTE*(__cdecl*)(int)>(0x53FB70)(0);
    if(pad)field<short>(pad,0x22)=0;
    if(pad && alt){field<short>(pad,0xA)=field<short>(pad,0xE)=0;field<short>(pad,0x26)=0;}
  }
}
inline void __cdecl command(const char*){toggle=true;}
inline bool registered(SampFocus &f){
  BYTE *input=nullptr;
  if(!SampFocus::read(f.base+0x2aca14,input)||!input)return false;
  using Callback=void(__cdecl*)(const char*);
  auto get=reinterpret_cast<Callback(__thiscall*)(void*,const char*)>(f.base+0x69150);
  auto handler=get(input,"waterfx");
  if(handler)return handler==command;
  int count=0;
  if(!SampFocus::read(input+0x14dc,count)||count<0||count>=144)return false;
  reinterpret_cast<void(__thiscall*)(void*,const char*,Callback)>(f.base+0x691B0)(input,"waterfx",command);
  return get(input,"waterfx")==command;
}
inline BYTE *findPed(){return reinterpret_cast<BYTE*(__cdecl*)(int)>(0x56E210)(0);}
inline void stop(){
  releasePose(localPose,findPed());
  if(equipped)cadlog::event(cadlog::Level::Info,"WaterFX","Animation state UNEQUIPPED");
  hoseAssociations=0;
  poseTime=poseSpeed=poseBlend=0;
  moving=false;
  movementSince=0;
  renderedHandValid=false;
  pedOwner=clumpOwner=sessionOwner=assoc=nullptr;
  aimYaw=aimPitch=targetYaw=targetPitch=0;aiming=false;hudStart=hudLast=0;
  cancelInput(GetAsyncKeyState(VK_LBUTTON)<0);
  equipment=Equipment::None;
  equipped=automaticEquip=false;lastDraw=0;
  flow.clear();
  if(!customNozzle.geometries)customNozzle.clear();
  if(!vanillaNozzle.geometries)vanillaNozzle.clear();
  boneValid=false;lastModelPass=0;axesOnscreen=outletOnscreen=false;
}
inline void maintainAnim(ULONGLONG now){
  const auto velocity=field<Point>(pedOwner,0x44);
  const float planar=std::hypot(velocity.x,velocity.y);
  const bool change=moving?planar<.018f:planar>.038f;
  if(!change)movementSince=0;
  else if(!movementSince)movementSince=now;
  else if(now-movementSince>=(moving?200u:90u)){
    moving=!moving;
    movementSince=0;
    ++movementTransitions;
    if(attachmentDiagnostics)
      cadlog::event(cadlog::Level::Info,"WaterFX",animationState());
  }
  const bool started=maintainPose(localPose,now,automaticEquip&&animationHook,hoseAssociations);
  assoc=localPose.association;
  poseTime=assoc?field<float>(assoc,0x20):0;
  poseSpeed=assoc?field<float>(assoc,0x24):0;
  poseBlend=assoc?field<float>(assoc,0x18):0;
  if(started&&++animationStarts==1)
    cadlog::event(cadlog::Level::Info,"WaterFX","Persistent csaw_part pose attached");
}
inline Plane collide(Point from,Point to);
inline bool readHand(BYTE *clump,Frame &bone);
}
#include "remote.h"
namespace waterfx {
inline void (__thiscall *performAnimation)(BYTE *,const char *,const char *,float,int,int,int,int,int);
inline BOOL (__thiscall *deletePlayer)(BYTE *,unsigned short,int);
inline BOOL __fastcall retirePlayer(BYTE *pool,void *,unsigned short id,int reason){
  auto peer=sync::peers.find(id);
  const bool tracked=pool==sync::players&&peer!=sync::peers.end();
  if(tracked)sync::release(id,peer->second);
  const BOOL removed=deletePlayer(pool,id,reason);
  if(tracked&&removed)peer->second.retired=true;
  return removed;
}
inline void __fastcall filterAnimation(BYTE *wrapper,void *,const char *name,const char *block,float delta,
                                       int loop,int lockX,int lockY,int lockF,int time){
  if(name&&block&&!_stricmp(name,"csaw_part")&&!_stricmp(block,"CHAINSAW")){
    BYTE *ped=nullptr;
    if(SampFocus::read(wrapper+0x2a4,ped)&&ped){
      if(automaticEquip&&localPose.association&&ped==pedOwner)return;
      for(const auto &[id,peer]:sync::peers){
        if(peer.wrapper==wrapper&&peer.pose.ped==ped&&peer.equipped&&remoteCurrent(id,peer))return;
      }
    }
  }
  performAnimation(wrapper,name,block,delta,loop,lockX,lockY,lockF,time);
}
inline void installAnimationOverride(BYTE *module){
  if(animationHook)return;
  static bool attempted=false;
  if(attempted)return;
  attempted=true;
  auto *target=module+0xACE50; // DL-R1 CPed::PerformAnimation.
  constexpr BYTE performPrefix[]={0x55,0x8b,0xe9,0x8b,0x85,0xa4,0x02,0x00,0x00};
  if(!memcmp(target,performPrefix,sizeof performPrefix)&&
     MH_CreateHook(target,reinterpret_cast<void*>(filterAnimation),
     reinterpret_cast<void**>(&performAnimation))==MH_OK){
    animationHook=MH_EnableHook(target)==MH_OK;
    if(!animationHook)MH_RemoveHook(target);
  }
  cadlog::event(animationHook?cadlog::Level::Info:cadlog::Level::Warning,"WaterFX",
    animationHook?"Scoped csaw_part override installed":"Scoped csaw_part override unavailable");
  target=module+0x13F40; // DL-R1 CPlayerPool::Delete, not the stream-out callback.
  constexpr BYTE deletePrefix[]={0x66,0x8b,0x44,0x24,0x04,0x66,0x3d,0xec,0x03};
  bool rosterHook=false;
  if(!memcmp(target,deletePrefix,sizeof deletePrefix)&&
     MH_CreateHook(target,reinterpret_cast<void*>(retirePlayer),reinterpret_cast<void**>(&deletePlayer))==MH_OK){
    rosterHook=MH_EnableHook(target)==MH_OK;
    if(!rosterHook)MH_RemoveHook(target);
  }
  if(!rosterHook)cadlog::event(cadlog::Level::Warning,"WATERFX_MFC","Player deletion observer unavailable");
}
inline void updateControls(ULONGLONG now){
  const bool allowed=controls();
  updateFlowInput(allowed);
  if(aiming&&allowed&&GetAsyncKeyState(VK_LMENU)<0){
    const float blend=1-std::exp(-24*std::clamp(I::GetIO().DeltaTime,0.f,.1f));
    aimYaw=mix(aimYaw,targetYaw,blend);
    aimPitch=mix(aimPitch,targetPitch,blend);
  }
  const auto delta=wheel.exchange(0);
  const bool straight=narrow.exchange(false);
  if(!allowed)hudStart=hudLast=0;
  if(allowed && (straight || delta)){
    if(!hudLast || now>=hudLast+200){
      hudInitial=hudAlpha(now,hudStart,hudLast,hudInitial);
      hudStart=now;
    }
    hudLast=now;
    settings.spread=straight?2.f:std::clamp(settings.spread+delta*2.f/WHEEL_DELTA,2.f,82.f);
  }
}
inline void update(){
  if(testing)return;
  performance::frame(phase());
  performance::Measure measure(phase(),performance::Update);
  readSettings();
  prepareNozzle();
  SampFocus f;
  BYTE *session=apparatusCad::tiller::sync::netGame(f);
  int gameState=0;
  const bool live=session&&SampFocus::read(session+0x3cd,gameState)&&gameState==5;

  static ULONGLONG nextRegistration=0;
  if(live && GetTickCount64()>=nextRegistration){
    registered(f);
    nextRegistration=GetTickCount64()+1000;
  }
  if(!live){
    nextRegistration=0;toggle=false;
    serverHose::reset();
    if(equipped)stop();
    sync::tick(nullptr,nullptr,Equipment::None,false,false,0,0,settings,attachment);
    return;
  }
  installAnimationOverride(f.base);
  BYTE *ped=findPed();
  BYTE *clump=ped?field<BYTE*>(ped,0x18):nullptr;
  const bool valid=clump && field<float>(ped,0x540)>0 && !(ped[0x46D]&1) &&
    !reinterpret_cast<void*(__cdecl*)(int,bool)>(0x56E0D0)(0,false);
  {
    performance::Measure timing(phase(),performance::ServerHose);
    static const auto cache=configPath().empty()?configPath():configPath()/"server-hoses.json";
    serverHose::verbose=gpu.debug;
    serverHose::tick(f,valid?session:nullptr,ped,clump,cache);
  }
  if(equipped && (!valid || session!=sessionOwner || ped!=pedOwner ||
     clump!=clumpOwner))stop();
  const auto next=nextEquipment(equipment,valid,toggle.exchange(false),serverHose::selected.entity!=nullptr);
  if(equipped&&next!=equipment)stop();
  if(!equipped&&next!=Equipment::None){
    pedOwner=ped;clumpOwner=clump;sessionOwner=session;equipped=true;
    localPose={ped,clump};
    equipment=next;
    automaticEquip=next==Equipment::Gamemode;
    animationStarts=movementTransitions=0;
    if(automaticEquip)serverHose::log("Activation armed; waiting for model and render callbacks");
    else cadlog::event(cadlog::Level::Info,"WaterFX","Test nozzle equipped");
  }
  const auto now=GetTickCount64();
  if(equipped)updateControls(now);
  {
    performance::Measure timing(phase(),performance::Network);
    sync::tick(f.base,session,equipment,firing,flowLock.locked,aimYaw,aimPitch,settings,attachment);
  }
  updateRemote(now);
  static ULONGLONG nextGpuRetry=0;
  if(gpu.level==settings.quality&&waterUpload.level>=0&&
     (!waterUpload.read.valid()||waterUpload.read.wait_for(std::chrono::seconds(0))==std::future_status::ready))
    waterUpload.clear();
  if(worldReady&&device&&gpu.level!=settings.quality&&now>=nextGpuRetry&&deviceReady()){
    performance::Measure timing(phase(),performance::Resources);
    auto result=WaterUpload::Result::Failed;
    try{result=waterUpload.advance(device,gpu,resourceDirectory,settings.quality);}
    catch(const std::exception &){waterUpload.fail("Asynchronous asset preparation");}
    if(result==WaterUpload::Result::Failed){
      nextGpuRetry=now+10000;
      message=std::string("WaterFX load failed: ")+waterUpload.error;
      cadlog::event(cadlog::Level::Warning,"WaterFX",message);
    }else if(result==WaterUpload::Result::Ready){
      if(nextGpuRetry)message.clear();
      nextGpuRetry=0;
    }
  }
  if(!equipped)return;
  if(automaticEquip&&serverHose::armedAt&&GetTickCount64()-serverHose::armedAt>2500)
    serverHose::activation(!customNozzle.clump?"nozzle model or local ped render unavailable":
      !customNozzle.submissions?"nozzle never submitted":
      !serverHose::hidden?"nozzle rendered; original object render callback not observed":
      "nozzle rendered and original suppressed");
  maintainAnim(now);
  attachmentMarkers();
  hud();
}
inline Plane collide(Point from,Point to){
  struct Contact{Point pos;float pad;Point normal;BYTE tail[32];} c{};
  void *entity=nullptr;
  using Ray=bool(__cdecl*)(const Point&,const Point&,Contact&,void*&,bool,bool,bool,bool,bool,bool,bool,bool);
  if(reinterpret_cast<Ray>(0x56BA00)(from,to,c,entity,true,true,false,true,true,false,false,false)
      && len(c.normal)>.5f){
    Point n=unit(c.normal);if(dot(from-c.pos,n)<0)n=n*(-1);
    return {c.pos,n,true};
  }
  return {};
}
inline bool readHand(BYTE *clump,Frame &bone){
  auto *hierarchy=rw<void*>(0x734A40,clump);
  if(!hierarchy)return false;
  const int index=rw<int>(0x7C51A0,hierarchy,24);
  auto *matrices=rw<Frame*>(0x7C5120,hierarchy);
  if(!matrices||index<0||index>=128)return false;
  bone=matrices[index];
  const auto valid=[](Point v){return len(v)>.5f&&len(v)<1.5f;};
  return valid(bone.x)&&valid(bone.y)&&valid(bone.z)&&
    std::isfinite(bone.pos.x)&&std::isfinite(bone.pos.y)&&std::isfinite(bone.pos.z);
}
inline bool projectMarker(Point point,ImVec2 &out){
  Point screen{};
  float width=0,height=0;
  if(!rw<bool>(0x70CE30,&point,&screen,&width,&height,true,true))return false;
  out={screen.x,screen.y};
  return true;
}
inline void (__thiscall *renderPed)(BYTE *);
inline void __fastcall renderPedWithNozzle(BYTE *ped,void *){
  renderPed(ped);
  if(ped!=pedOwner)submitRemote(ped);
  if(!equipped||ped!=pedOwner||field<BYTE*>(ped,0x18)!=clumpOwner||
     !(field<float>(ped,0x540)>0)||(ped[0x46D]&1))return;
  performance::Measure timing(phase(),performance::Nozzle);
  if(automaticEquip){
    serverHose::renderTarget=serverHose::currentEntity();
    if(!serverHose::enabled||!serverHose::renderTarget)return;
  }
  if(!automaticEquip)lastModelPass=GetTickCount64();
  const int test=!automaticEquip&&attachmentDiagnostics?attachmentTest:3;
  Frame bone{};
  boneValid=readHand(clumpOwner,bone);
  renderedHandValid=boneValid;
  if(boneValid)renderedHand=bone;
  if(test!=1&&!boneValid)return;
  Frame model=attachment.apply(bone);
  if(test==1){
    const auto *pedWorld=field<Frame*>(ped,0x14);
    if(!pedWorld)return;
    model={{1,0,0},0,{0,1,0},0,{0,0,1},0,pedWorld->pos+pedWorld->x*1.25f+Point{0,0,1.35f},0};
  }
  modelPosition=model.pos;
  const Pose outlet=gpu.emitter(model);
  outletPosition=outlet.origin;
  if(test==2){
    axesOnscreen=projectMarker(bone.pos,axisScreen[0])&&
      projectMarker(bone.pos+bone.x*.24f,axisScreen[1])&&
      projectMarker(bone.pos+bone.y*.24f,axisScreen[2])&&
      projectMarker(bone.pos+bone.z*.24f,axisScreen[3]);
    return;
  }
  if(attachmentDiagnostics&&showOutlet){
    outletOnscreen=projectMarker(outletPosition,outletScreen[0])&&
      projectMarker(outletPosition+outlet.axis*.4f,outletScreen[1]);
  }
  auto &asset=test==0?vanillaNozzle:customNozzle;
  if(!asset.attempted){
    if(test!=0&&!nozzleFilesReady)return;
    const bool ok=asset.load(nozzleFiles,test==0);
    cadlog::event(ok?cadlog::Level::Info:cadlog::Level::Warning,"WaterFX",
      ok?"RenderWare nozzle loaded: "+asset.path:asset.error+" | "+asset.path);
    if(automaticEquip&&!ok)serverHose::activation("nozzle load failed | "+asset.error);
  }
  const bool first=asset.submissions==0;
  const auto submissions=asset.submissions;
  asset.submit(model,attachmentDiagnostics);
  if(automaticEquip&&asset.submissions!=submissions)lastModelPass=GetTickCount64();
  if(first&&asset.submissions)
    cadlog::event(cadlog::Level::Info,"WaterFX","First nozzle submission | "+asset.path);
}
inline void (__cdecl *fading)();
inline void __cdecl world(){
  fading();
  if(!device)return;
  const bool localPass=equipped&&(firing||flow.active||!flow.pool.empty()||
    !flow.rings.empty()||(gpu.debug&&gpu.markers));
  const bool remotePass=std::any_of(sync::peers.begin(),sync::peers.end(),[](const auto &entry){
    const auto &peer=entry.second;
    return peer.pose.ped&&(peer.flow||peer.particles);
  });
  if(!localPass&&lastDraw){
    publishSound({});
    lastDraw=0;
  }
  if(!remotePass&&remoteDraw){
    publishRemoteSound({});
    sync::activeStreams=0;
    remoteDraw=0;
  }
  if(!localPass&&!remotePass)return;
  performance::Measure timing(phase(),performance::WaterPass);
  const bool draw=gpu.level>=0&&deviceReady();
  const auto nowMs=GetTickCount64();
  const bool currentHand=renderedHandValid&&nowMs-lastModelPass<100;
  renderedHandValid=false;
  const bool remoteHand=std::any_of(sync::peers.begin(),sync::peers.end(),[nowMs](const auto &entry){
    return entry.second.rendered&&nowMs-entry.second.rendered<100;
  });
  if(!currentHand&&!remoteHand&&!backbuffer(device)){status("Skipping auxiliary world pass");return;}
  D3DMATRIX v{};
  D3DMATRIX projection{};
  using ReadTransform=void(__cdecl*)(unsigned,void*);
  const auto read=reinterpret_cast<ReadTransform>(0x7FA4F0);
  read(D3DTS_VIEW,&v);
  read(D3DTS_PROJECTION,&projection);
  if(!(len({v._13,v._23,v._33})>.5f) || !(std::abs(projection._11)>.001f)){
    status("Invalid RenderWare camera matrices");return;
  }
  if(remotePass)drawRemote(v,projection,draw);
  if(!localPass)return;
  if(findPed()!=pedOwner||
     !(field<float>(pedOwner,0x540)>0)||(pedOwner[0x46D]&1)||
     field<BYTE*>(pedOwner,0x18)!=clumpOwner)return;
  Frame bone{};
  if(currentHand)bone=renderedHand;
  else if(!readHand(clumpOwner,bone)){status("Right hand matrix unavailable");return;}
  Frame hand=attachment.apply(bone);
  Pose pose=gpu.emitter(hand);
  LARGE_INTEGER now,freq;
  QueryPerformanceCounter(&now);QueryPerformanceFrequency(&freq);
  float dt=lastDraw?float(now.QuadPart-lastDraw)/float(freq.QuadPart):.016f;
  lastDraw=now.QuadPart;
  float depth=std::abs(dot(hand.pos,{v._13,v._23,v._33})+v._43);
  float lod=sat(1-(depth-4)/(settings.range+6));
  pose.axis=aimDirection(pose.axis,aimYaw,aimPitch);
  const bool spray=firing && !(focusInput.blocked()&FocusInput::Interrupted) && foreground();
  if(spray && lod>0 && soundSettings.enabled){
    const Point right{v._11,v._21,v._31},up{v._12,v._22,v._32},forward{v._13,v._23,v._33};
    const Point listener=right*(-v._41)-up*v._42-forward*v._43;
    const Point offset=pose.origin-listener;
    const auto mix=soundPosition(len(offset),dot(offset,right),soundSettings.volume/100.f);
    publishSound({true,mix.gain,mix.pan,GetTickCount64()});
  }else publishSound({});
  if(!draw)return;
  flow.tick(settings,pose,spray,dt,lod,collide);
  if(flow.pool.empty() && flow.rings.empty() && !(gpu.debug&&gpu.markers)){
    gpu.draws=gpu.submissions=0;
    status("Idle");
    return;
  }
  gpu.draw(device,flow,hand,settings,&v,&projection,false);
  static ULONGLONG nextWarning=0;
  if(FAILED(gpu.drawError) && GetTickCount64()>=nextWarning){
    nextWarning=GetTickCount64()+5000;
    cadlog::event(cadlog::Level::Warning,"WaterFX","DX9 pass failed, HRESULT "+std::to_string(gpu.drawError));
  }
  status(FAILED(gpu.drawError)?"DX9 pass failed":gpu.draws?"WaterFX submitted":"No WaterFX submissions");
}
inline void (__thiscall *renderObject)(BYTE *);
inline void __fastcall renderObjectWithReplacement(BYTE *object,void *){
  if(automaticEquip&&serverHose::enabled&&!deviceLost&&
     object==serverHose::renderTarget&&customNozzle.submissions&&
     lastModelPass&&GetTickCount64()-lastModelPass<150&&
     serverHose::currentEntity()==object&&findPed()==pedOwner&&
     field<float>(pedOwner,0x540)>0&&!(pedOwner[0x46D]&1)&&
     !reinterpret_cast<void*(__cdecl*)(int,bool)>(0x56E0D0)(0,false)){
    if(!serverHose::hidden){
      serverHose::hidden=true;
      serverHose::log("Original hose render replaced locally");
      serverHose::activation("nozzle rendered and original suppressed");
    }
    return;
  }
  if(sync::show&&serverHose::enabled&&!deviceLost){
    for(auto &[id,peer]:sync::peers){
      if(!peer.equipped||!peer.integrated||
         !peer.rendered||GetTickCount64()-peer.rendered>=150)continue;
      const serverHose::Mount *replacement=nullptr;
      if(object==peer.original.entity)replacement=&peer.original;
      else{
        const auto jet=std::find_if(peer.originalJets.begin(),peer.originalJets.end(),
          [object](const auto &mount){return object==mount.entity;});
        if(jet!=peer.originalJets.end())replacement=&*jet;
      }
      if(replacement&&remoteCurrent(id,peer)&&remoteMountCurrent(peer,*replacement))return;
    }
  }
  renderObject(object);
}
inline bool install(){
  serverHose::renderHook=MH_CreateHook(reinterpret_cast<void*>(0x59F180),
    reinterpret_cast<void*>(renderObjectWithReplacement),reinterpret_cast<void**>(&renderObject))==MH_OK;
  if(!serverHose::renderHook)
    cadlog::event(cadlog::Level::Warning,"WATERFX_SERVER_HOSE","Object render hook unavailable");
  pedRenderHook=MH_CreateHook(reinterpret_cast<void*>(0x5E7680),
                     reinterpret_cast<void*>(renderPedWithNozzle),reinterpret_cast<void**>(&renderPed))==MH_OK;
  if(!pedRenderHook)cadlog::event(cadlog::Level::Warning,"WaterFX","Ped render hook unavailable");
  worldReady=MH_CreateHook(reinterpret_cast<void*>(0x733F10),reinterpret_cast<void*>(world),
                         reinterpret_cast<void**>(&fading))==MH_OK;
  return worldReady;
}
} // namespace waterfx
