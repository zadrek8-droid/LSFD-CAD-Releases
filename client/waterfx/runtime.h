#pragma once
#include "model.h"
namespace waterfx {
inline Flow flow;
inline GPU gpu;
inline Settings settings;
inline float aimSensitivity=.18f;
inline float aimYaw=0,aimPitch=0,targetYaw=0,targetPitch=0;
inline bool aiming=false;
inline ULONGLONG hudStart=0,hudLast=0;
inline float hudInitial=0;
inline bool controls();
inline float hudAlpha(ULONGLONG now){
  if(!hudStart)return 0;
  auto fadeStart=std::max(hudStart+80,hudLast+200);
  float t=now<fadeStart?sat(float(now-hudStart)/80):1-sat(float(now-fadeStart)/200);
  const float eased=t*t*(3-2*t);
  return now<fadeStart?mix(hudInitial,1,eased):eased;
}
inline Point aimDirection(Point forward){
  const Point right=unit(cross(forward,std::abs(forward.z)>.999f?Point{0,1,0}:Point{0,0,1}));
  const Point up=cross(right,forward);
  const float yaw=aimYaw*tau/360,pitch=aimPitch*tau/360;
  return unit((forward*std::cos(yaw)+right*std::sin(yaw))*std::cos(pitch)+up*std::sin(pitch));
}
inline bool equipped=false,firing=false,worldReady=false,loaded=false;
inline std::atomic_bool toggle{false};
inline std::atomic_int wheel{0};
inline std::atomic_bool narrow{false};
inline BYTE *pedOwner=nullptr,*clumpOwner=nullptr,*assoc=nullptr,*sessionOwner=nullptr;
inline ULONGLONG nextAnim=0;
inline LONGLONG lastDraw=0;
inline void *hoseHierarchy=nullptr;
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
inline Attachment attachment;
inline NozzleAsset customNozzle,vanillaNozzle;
inline bool attachmentDiagnostics=false,showOutlet=false,boneValid=false;
inline int attachmentTest=3;
inline Point modelPosition{},outletPosition{};
inline ImVec2 axisScreen[4]{},outletScreen[2]{};
inline bool axesOnscreen=false,outletOnscreen=false;
inline ULONGLONG lastModelPass=0;
inline bool pedRenderHook=false;
inline void readAttachment(){
  std::ifstream file(root+"waterfx-transform.json");
  if(!file)return;
  try {
    auto data=J::parse(file);
    auto offset=data.at("position").get<std::array<float,3>>();
    auto angles=data.at("rotation").get<std::array<float,3>>();
    for(float &v:offset)v=std::clamp(v,-2.f,2.f);
    for(float &v:angles)v=std::clamp(v,-180.f,180.f);
    std::array<float,3> scale;
    const auto &value=data.at("scale");
    if(value.is_number())scale.fill(value.get<float>());
    else scale=value.get<std::array<float,3>>();
    for(float &v:scale)v=std::clamp(v,.05f,4.f);
    const float uniform=(scale[0]+scale[1]+scale[2])/3.f;
    attachment={{offset[0],offset[1],offset[2]},{angles[0],angles[1],angles[2]},
                {uniform,uniform,uniform}};
  }catch(const J::exception &){
    cadlog::event(cadlog::Level::Warning,"WaterFX","Invalid waterfx-transform.json");
  }
}
inline void saveAttachment(){
  const std::string path=root+"waterfx-transform.json",temp=path+".new";
  const auto &a=attachment;
  std::ofstream file(temp);
  file<<J{{"position",{a.offset.x,a.offset.y,a.offset.z}},
          {"rotation",{a.angles.x,a.angles.y,a.angles.z}},{"scale",a.scale.x}}.dump(2);
  file.close();
  message=file && MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
    ?"Transform saved":"Transform could not be saved";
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
  readAttachment();
  std::ifstream file(root+"waterfx.json");
  if(!file)return;
  try{
    J data=J::parse(file);
    Settings tmp;
    for(auto &c:sliders)tmp.*c.value=std::clamp(data.value(c.name,tmp.*c.value),c.lo,c.hi);
    tmp.quality=std::clamp(data.value("quality",2),0,3);
    tmp.budget=std::clamp(data.value("budget",limits[tmp.quality]),128,8192);
    aimSensitivity=std::clamp(data.value("aimSensitivity",.18f),.03f,.8f);
    settings=tmp;
  }catch(const J::exception &){message="Invalid waterfx.json. Defaults loaded.";}
}
inline void saveSettings(){
  J data={{"quality",settings.quality},{"budget",settings.budget},{"aimSensitivity",aimSensitivity}};
  for(auto &c:sliders)data[c.name]=settings.*c.value;
  std::string path=root+"waterfx.json",tmp=path+".new";
  std::ofstream file(tmp);
  file<<data.dump(2);file.close();
  message=file && MoveFileExA(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
          ?"Saved waterfx.json":"Could not save waterfx.json";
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
    if(I::Button("Reset to Default"))attachment={};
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
  if(I::Button("Restore defaults")){settings={};aimSensitivity=.18f;}
  I::SameLine();if(I::Button("Save JSON"))saveSettings();
  if(!message.empty())I::TextWrapped("%s",message.c_str());
  if(!I::CollapsingHeader("WaterFX Diagnostics")){I::PopID();return;}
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
  attachmentPanel();
  I::PopID();
}
inline void hud(){
  if(!hudLast || !controls())return;
  const float alpha=hudAlpha(GetTickCount64());
  if(alpha<=0)return;
  const auto color=[alpha](ImU32 rgba){
    return (rgba&0xffffffu)|(ImU32(float(rgba>>24)*alpha)<<24);
  };
  char line[96];
  const float spread=flow.active?flow.angle:settings.spread;
  snprintf(line,sizeof line,"%s   %d%%    /    %s",names[nearest(spread)],
     int((spread-2)*1.25f+.5f),firing?"FLOW":"READY");
  auto box=I::GetIO().DisplaySize;
  auto dims=I::CalcTextSize(line);
  float x=(box.x-dims.x)*.5f,y=box.y*.885f;
  auto *canvas=I::GetForegroundDrawList();
  canvas->AddRectFilled({x-15,y-9},{x+dims.x+15,y+dims.y+9},color(IM_COL32(11,21,34,213)),5);
  canvas->AddRectFilled({x-14,y+dims.y+6},{x-12+(dims.x+26)*(spread-2)/80,y+dims.y+9},
                        color(IM_COL32(84,202,228,255)));
  canvas->AddText({x,y},firing?color(IM_COL32(140,226,206,255)):color(IM_COL32(237,244,251,255)),line);
}
inline bool controls(){
  if(!equipped||safe||opened||!foreground()||lostFocus||radioOwns||radioHeld()||mdtOwns||apparatusOwns||
      *reinterpret_cast<BYTE*>(0xBA67A4+0x5C))return false;
  SampFocus focus;
  return focus.sample()&&!focus.busy&&focus.mode==0;
}
inline bool mouse(UINT msg,WPARAM w){
  if(!equipped || (msg!=WM_MOUSEWHEEL && msg!=WM_MBUTTONDOWN && msg!=WM_MBUTTONUP) ||
     !(GetKeyState(VK_MENU)&0x8000) || !controls())return false;
  if(msg==WM_MOUSEWHEEL)wheel.fetch_add(GET_WHEEL_DELTA_WPARAM(w));
  if(msg==WM_MBUTTONDOWN)narrow=true;
  return true;
}
inline void pads(bool after){
  const bool allowed=controls();
  const bool alt=allowed && GetAsyncKeyState(VK_MENU)<0;
  const bool steer=alt && GetAsyncKeyState(VK_LMENU)<0 &&
    GetAsyncKeyState(VK_TAB)>=0 && GetAsyncKeyState(VK_CONTROL)>=0;
  static bool middle=false;
  if(!after){
    const bool pressed=GetAsyncKeyState(VK_MBUTTON)<0;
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
  if(!SampFocus::read(input+0x14dc,count)||count<1||count>=144)return false;
  reinterpret_cast<void(__thiscall*)(void*,const char*,Callback)>(f.base+0x691B0)(input,"waterfx",command);
  return get(input,"waterfx")==command;
}
inline BYTE *findPed(){return reinterpret_cast<BYTE*(__cdecl*)(int)>(0x56E210)(0);}
inline bool scanHosePose(){
  hoseAssociations=0;
  bool owns=false;
  if(!clumpOwner||!hoseHierarchy)return false;
  auto *item=rw<BYTE*>(0x4D15E0,clumpOwner);
  for(unsigned i=0;item&&i<128;i++,item=rw<BYTE*>(0x4D6AB0,item)){
    if(field<void*>(item,0x14)!=hoseHierarchy)continue;
    ++hoseAssociations;
    owns|=item==assoc;
  }
  return owns;
}
inline void stop(){
  if(assoc&&pedOwner&&findPed()==pedOwner&&field<BYTE*>(pedOwner,0x18)==clumpOwner&&scanHosePose()){
    field<unsigned short>(assoc,0x2E)|=4; // Delete after our blend reaches zero.
    field<float>(assoc,0x1C)=-6.f;
  }
  if(equipped)cadlog::event(cadlog::Level::Info,"WaterFX","Animation state UNEQUIPPED");
  hoseHierarchy=nullptr;
  hoseAssociations=0;
  poseTime=poseSpeed=poseBlend=0;
  moving=false;
  movementSince=0;
  renderedHandValid=false;
  pedOwner=clumpOwner=sessionOwner=assoc=nullptr;
  aimYaw=aimPitch=targetYaw=targetPitch=0;aiming=false;hudStart=hudLast=0;
  equipped=firing=false;wheel=0;narrow=false;nextAnim=lastDraw=0;
  flow.clear();gpu.reset();customNozzle.clear();vanillaNozzle.clear();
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
  if(scanHosePose()){
    poseTime=field<float>(assoc,0x20);
    poseSpeed=field<float>(assoc,0x24);
    poseBlend=field<float>(assoc,0x18);
    return;
  }
  if(assoc){
    assoc=nullptr;
    poseTime=poseSpeed=poseBlend=0;
    nextAnim=now+750;
    if(attachmentDiagnostics)
      cadlog::event(cadlog::Level::Warning,"WaterFX","Game removed owned hose association");
  }
  if(now<nextAnim||hoseAssociations)return;
  nextAnim=now+750;
  auto *block=rw<BYTE*>(0x4D3940,"CHAINSAW");
  if(!block)return;
  if(!block[0x10]){
    const int idx=rw<int>(0x4D3990,"CHAINSAW");
    if(idx>=0&&idx<180)rw<void>(0x4087E0,25575+idx,0);
    return;
  }
  hoseHierarchy=rw<void*>(0x4D42F0,"csaw_part",block);
  if(!hoseHierarchy||scanHosePose()||hoseAssociations)return;

  // Read the stock pose at t=0. Only the tracks present in this partial
  // association are blended, so the base locomotion still drives the legs.
  assoc=rw<BYTE*>(0x4D4330,clumpOwner,hoseHierarchy,0x11);
  if(!assoc)return;
  using SetTime=void(__thiscall*)(BYTE*,float);
  reinterpret_cast<SetTime>(0x4CEA80)(assoc,0.f);
  field<float>(assoc,0x24)=0.f;
  field<float>(assoc,0x28)=0.f;
  field<float>(assoc,0x18)=0.f;
  field<float>(assoc,0x1C)=6.5f;
  ++animationStarts;
  hoseAssociations=1;
  if(animationStarts==1||attachmentDiagnostics)
    cadlog::event(cadlog::Level::Info,"WaterFX","Persistent csaw_part pose attached");
}
inline void update(){
  if(testing||!worldReady||!gameInputHookReady)return;
  readSettings();
  SampFocus f;
  BYTE *session=nullptr;
  bool live=f.identify() && SampFocus::read(f.base+0x2aca24,session) && session &&
    reinterpret_cast<int(__thiscall*)(void*)>(f.base+0x2E60)(session)==5;
  bool request=toggle.exchange(false);
  static ULONGLONG nextRegistration=0;
  static BYTE *bound=nullptr;
  if(live && (session!=bound || GetTickCount64()>=nextRegistration)){
    bound=registered(f)?session:nullptr;
    nextRegistration=GetTickCount64()+1000;
  }
  if(!live || !bound){
    bound=nullptr;
    if(equipped)stop();
    return;
  }
  if(!equipped&&!request)return;
  BYTE *ped=findPed();
  BYTE *clump=ped?field<BYTE*>(ped,0x18):nullptr;
  if(!clump || !(field<float>(ped,0x540)>0) || (ped[0x46D]&1) ||
     reinterpret_cast<void*(__cdecl*)(int,bool)>(0x56E0D0)(0,false) ||
     (equipped&&(request||session!=sessionOwner||ped!=pedOwner||clump!=clumpOwner))){
    if(equipped)stop();
    return;
  }
  if(!equipped){pedOwner=ped;clumpOwner=clump;sessionOwner=session;equipped=true;
    animationStarts=movementTransitions=0;}
  if(gpu.level!=settings.quality){
    bool ok=false;
    try{ok=gpu.load(device,root+"Resources/WaterFX/",settings.quality,false);}catch(const std::bad_alloc&){}
    if(!ok){
      message=std::string("WaterFX load failed: ")+gpu.loading;
      cadlog::event(cadlog::Level::Warning,"WaterFX",message);
      stop();flash(message);return;
    }
  }
  maintainAnim(GetTickCount64());
  bool allowed=controls();
  auto delta=wheel.exchange(0);auto straight=narrow.exchange(false);
  if(!allowed)hudStart=hudLast=0;
  if(allowed && (straight || delta)){
    const auto now=GetTickCount64();
    if(!hudLast || now>=hudLast+200){
      hudInitial=hudAlpha(now);
      hudStart=now;
    }
    hudLast=now;
    settings.spread=straight?2.f:std::clamp(settings.spread+delta*2.f/WHEEL_DELTA,2.f,82.f);
  }
  firing=allowed && GetAsyncKeyState(VK_LBUTTON)<0;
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
inline bool readHand(Frame &bone){
  auto *hierarchy=rw<void*>(0x734A40,clumpOwner);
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
  if(!equipped||ped!=pedOwner||field<BYTE*>(ped,0x18)!=clumpOwner||
     !(field<float>(ped,0x540)>0)||(ped[0x46D]&1))return;
  lastModelPass=GetTickCount64();
  const int test=attachmentDiagnostics?attachmentTest:3;
  Frame bone{};
  boneValid=readHand(bone);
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
    const bool ok=asset.load(root+"Resources/WaterFX/",test==0);
    cadlog::event(ok?cadlog::Level::Info:cadlog::Level::Warning,"WaterFX",
      ok?"RenderWare nozzle loaded: "+asset.path:asset.error+" | "+asset.path);
  }
  const bool first=asset.submissions==0;
  asset.submit(model);
  if(first&&asset.submissions)
    cadlog::event(cadlog::Level::Info,"WaterFX","First nozzle submission | "+asset.path);
}
inline void (__cdecl *fading)();
inline void __cdecl world(){
  fading();
  if(!equipped||gpu.level<0||!device)return;
  // Post-processing may redirect the main scene to a color surface before EndScene.
  // Accept it only when this pass also rendered the local hand.
  const bool currentHand=renderedHandValid && GetTickCount64()-lastModelPass<100;
  renderedHandValid=false;
  if(!currentHand && !backbuffer(device)){status("Skipping auxiliary world pass");return;}
  if(findPed()!=pedOwner||
     !(field<float>(pedOwner,0x540)>0)||(pedOwner[0x46D]&1)||
     field<BYTE*>(pedOwner,0x18)!=clumpOwner)return;
  Frame bone{};
  if(currentHand)bone=renderedHand;
  else if(!readHand(bone)){status("Right hand matrix unavailable");return;}
  Frame hand=attachment.apply(bone);
  Pose pose=gpu.emitter(hand);
  LARGE_INTEGER now,freq;
  QueryPerformanceCounter(&now);QueryPerformanceFrequency(&freq);
  float dt=lastDraw?float(now.QuadPart-lastDraw)/float(freq.QuadPart):.016f;
  lastDraw=now.QuadPart;
  D3DMATRIX v{};
  D3DMATRIX projection{};
  using ReadTransform=void(__cdecl*)(unsigned,void*);
  const auto read=reinterpret_cast<ReadTransform>(0x7FA4F0);
  read(D3DTS_VIEW,&v);
  read(D3DTS_PROJECTION,&projection);
  if(!(len({v._13,v._23,v._33})>.5f) || !(std::abs(projection._11)>.001f)){
    status("Invalid RenderWare camera matrices");return;
  }
  float depth=std::abs(dot(hand.pos,{v._13,v._23,v._33})+v._43);
  float lod=sat(1-(depth-4)/(settings.range+6));
  firing=controls() && GetAsyncKeyState(VK_LBUTTON)<0;
  if(aiming && controls() && GetAsyncKeyState(VK_LMENU)<0){
    const float blend=1-std::exp(-24*std::clamp(dt,0.f,.1f));
    aimYaw=mix(aimYaw,targetYaw,blend);
    aimPitch=mix(aimPitch,targetPitch,blend);
  }
  pose.axis=aimDirection(pose.axis);
  flow.tick(settings,pose,firing,dt,lod,collide);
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
inline bool install(){
  pedRenderHook=MH_CreateHook(reinterpret_cast<void*>(0x5E7680),
                     reinterpret_cast<void*>(renderPedWithNozzle),reinterpret_cast<void**>(&renderPed))==MH_OK;
  if(!pedRenderHook)cadlog::event(cadlog::Level::Warning,"WaterFX","Ped render hook unavailable");
  worldReady=MH_CreateHook(reinterpret_cast<void*>(0x733F10),reinterpret_cast<void*>(world),
                         reinterpret_cast<void**>(&fading))==MH_OK;
  return worldReady;
}
} // namespace waterfx
