#pragma once
#include "dx9.h"
namespace waterfx {
inline Flow flow;
inline GPU gpu;
inline Settings settings;
inline bool equipped=false,firing=false,worldReady=false,loaded=false;
inline std::atomic_bool toggle{false};
inline std::atomic_int wheel{0};
inline std::atomic_bool narrow{false};
inline BYTE *pedOwner=nullptr,*clumpOwner=nullptr,*assoc=nullptr,*sessionOwner=nullptr;
inline ULONGLONG nextAnim=0,lastDraw=0;
inline std::string message;
inline const char *passStatus="Waiting for world pass";
inline const char *loggedStatus=nullptr;
inline void status(const char *value){
  passStatus=value;
  if(gpu.debug && loggedStatus!=value){
    loggedStatus=value;
    cadlog::event(cadlog::Level::Info,"WaterFX",value);
  }
}
template<class T> T &field(BYTE *base,int n){return *reinterpret_cast<T*>(base+n);}
inline void readSettings(){
  if(loaded)return;
  loaded=true;
  std::ifstream file(root+"waterfx.json");
  if(!file)return;
  try{
    J data=J::parse(file);
    Settings tmp;
    for(auto &c:sliders)tmp.*c.value=std::clamp(data.value(c.name,tmp.*c.value),c.lo,c.hi);
    tmp.quality=std::clamp(data.value("quality",2),0,3);
    tmp.budget=std::clamp(data.value("budget",limits[tmp.quality]),128,8192);
    settings=tmp;
  }catch(const J::exception &){message="Invalid waterfx.json. Defaults loaded.";}
}
inline void saveSettings(){
  J data={{"quality",settings.quality},{"budget",settings.budget}};
  for(auto &c:sliders)data[c.name]=settings.*c.value;
  std::string path=root+"waterfx.json",tmp=path+".new";
  std::ofstream file(tmp);
  file<<data.dump(2);file.close();
  message=file && MoveFileExA(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
          ?"Saved waterfx.json":"Could not save waterfx.json";
}
inline void studio(){
  if(!I::CollapsingHeader("WaterFX Studio"))return;
  readSettings();
  I::PushID("WaterFX");
  I::TextColored(mint,"Local nozzle   /   %s",equipped?"EQUIPPED":"OFF");
  I::TextWrapped("/waterfx   |   LMB: spray   |   Alt + wheel: spread   |   Alt + MMB: straight");
  for(int i=0;i<4;i++){
    if(i%2)I::SameLine();
    if(I::Button(names[i],ImVec2(145,0)))settings.spread=patterns[i].angle;
  }
  if(I::Combo("Quality",&settings.quality,"Low\0Medium\0High\0Ultra\0"))
    settings.budget=limits[settings.quality];
  for(auto &c:sliders)I::SliderFloat(c.name,&(settings.*c.value),c.lo,c.hi,
       c.hi<.1f?"%.3f":"%.2f",ImGuiSliderFlags_AlwaysClamp);
  I::SliderInt("Max particles",&settings.budget,128,8192,"%d",ImGuiSliderFlags_AlwaysClamp);
  if(I::Button("Restore defaults"))settings={};
  I::SameLine();if(I::Button("Save JSON"))saveSettings();
  if(!message.empty())I::TextWrapped("%s",message.c_str());
  if(I::Checkbox("Visibility diagnostics",&gpu.debug))loggedStatus=nullptr;
  if(gpu.debug){
    I::Checkbox("Emitter and direction",&gpu.markers);
    I::Checkbox("Opaque particles",&gpu.opaque);
    I::Checkbox("Water core",&gpu.coreVisible);
    const char *layers[]={"Primary drops","Streaks","Fine mist","Surface crown","Ground impact","Breakup","Mist expansion"};
    for(int i=0;i<LayerCount;i++)I::Checkbox(layers[i],&gpu.visible[i]);
    I::Text("Pass: %s",passStatus);
    I::Text("Resources: %s",gpu.loading);
    I::TextUnformatted("Fixed-function DX9 (no HLSL shaders)");
    I::Text("Part. %u | Draw calls %u | HRESULT %08lX",unsigned(flow.pool.size()),gpu.draws,(unsigned long)gpu.drawError);
    I::Text("Animation %s | Spray %s",assoc?"active":"pending",firing?"on":"off");
  }
  I::PopID();
}
inline void hud(){
  if(!equipped||opened||safe)return;
  char line[96];
  snprintf(line,sizeof line,"%s   %d%%    /    %s",names[nearest(settings.spread)],
     int((settings.spread-2)*1.25f+.5f),!assoc?"LOADING":firing?"FLOW":"READY");
  auto box=I::GetIO().DisplaySize;
  auto dims=I::CalcTextSize(line);
  float x=(box.x-dims.x)*.5f,y=box.y*.885f;
  auto *canvas=I::GetForegroundDrawList();
  canvas->AddRectFilled({x-15,y-9},{x+dims.x+15,y+dims.y+9},IM_COL32(11,21,34,213),5);
  canvas->AddRectFilled({x-14,y+dims.y+6},{x-12+(dims.x+26)*(settings.spread-2)/80,y+dims.y+9},
                        IM_COL32(84,202,228,255));
  canvas->AddText({x,y},firing?IM_COL32(140,226,206,255):IM_COL32(237,244,251,255),line);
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
  if(!controls())return;
  bool alt=GetAsyncKeyState(VK_MENU)<0;
  static bool middle=false;
  if(!after){
    bool pressed=GetAsyncKeyState(VK_MBUTTON)<0;
    if(pressed && !middle && alt)narrow=true;
    middle=pressed;
  }
  // Only discard the mapped mouse actions. Leave relative X/Y and movement intact.
  for(int i=0;i<3;i++){
    auto *m=reinterpret_cast<BYTE*>(0xB73404+20*i);
    m[0]=0;
    if(alt){m[2]=m[3]=m[4]=0;field<float>(m,8)=0;}
  }
  if(after){
    auto *pad=reinterpret_cast<BYTE*(__cdecl*)(int)>(0x53FB70)(0);
    if(pad && GetAsyncKeyState(VK_LBUTTON)<0)field<short>(pad,0x22)=0;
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
inline BYTE *playing(BYTE *clump){
  return reinterpret_cast<BYTE*(__cdecl*)(void*,const char*)>(0x4D6870)(clump,"csaw_part");
}
inline void stop(){
  // Dereference only an association still owned by the current clump.
  if(assoc && pedOwner && findPed()==pedOwner && field<BYTE*>(pedOwner,0x18)==clumpOwner &&
      playing(clumpOwner)==assoc){
    field<unsigned short>(assoc,0x2E)|=4;
    field<float>(assoc,0x1C)=-6.f;
  }
  pedOwner=clumpOwner=sessionOwner=assoc=nullptr;
  equipped=firing=false;wheel=0;narrow=false;nextAnim=lastDraw=0;
  flow.clear();gpu.reset();
}
inline void maintainAnim(ULONGLONG now){
  if(now<nextAnim)return;
  nextAnim=now+250;
  auto *existing=playing(clumpOwner);
  if(existing==assoc && assoc)return;
  assoc=nullptr;
  if(existing)return; // another local task owns the same clip
  auto *block=reinterpret_cast<BYTE*(__cdecl*)(const char*)>(0x4D3940)("CHAINSAW");
  if(!block)return;
  if(!block[0x10]){
    int idx=reinterpret_cast<int(__cdecl*)(const char*)>(0x4D3990)("CHAINSAW");
    if(idx>=0 && idx<180)reinterpret_cast<void(__cdecl*)(int,int)>(0x4087E0)(25575+idx,0);
    return;
  }
  auto *hier=reinterpret_cast<void*(__cdecl*)(const char*,const void*)>(0x4D42F0)("csaw_part",block);
  if(!hier)return;
  // Add only our partial clip; the association takes a streaming reference.
  assoc=reinterpret_cast<BYTE*(__cdecl*)(void*,void*,int)>(0x4D4330)(clumpOwner,hier,0x13);
  if(assoc){
    field<float>(assoc,0x18)=0;
    field<float>(assoc,0x1C)=6.5f;
  }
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
  if(!equipped){pedOwner=ped;clumpOwner=clump;sessionOwner=session;equipped=true;}
  if(gpu.level!=settings.quality){
    bool ok=false;
    try{ok=gpu.load(device,root+"Resources/WaterFX/",settings.quality);}catch(const std::bad_alloc&){}
    if(!ok){
      message=std::string("WaterFX load failed: ")+gpu.loading;
      cadlog::event(cadlog::Level::Warning,"WaterFX",message);
      stop();flash(message);return;
    }
  }
  maintainAnim(GetTickCount64());
  bool allowed=controls();
  auto delta=wheel.exchange(0);auto straight=narrow.exchange(false);
  if(allowed)settings.spread=straight?2.f:std::clamp(settings.spread+delta*2.f/WHEEL_DELTA,2.f,82.f);
  firing=allowed && GetAsyncKeyState(VK_LBUTTON)<0;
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
inline void (__cdecl *fading)();
inline void __cdecl world(){
  fading();
  if(!equipped||gpu.level<0||!device)return;
  if(!backbuffer(device)){status("World target is not the backbuffer");return;}
  if(findPed()!=pedOwner||
     !(field<float>(pedOwner,0x540)>0)||(pedOwner[0x46D]&1)||
     field<BYTE*>(pedOwner,0x18)!=clumpOwner)return;
  auto *h=reinterpret_cast<void*(__cdecl*)(void*)>(0x734A40)(clumpOwner);
  if(!h){status("No skin hierarchy");return;}
  int slot=reinterpret_cast<int(__cdecl*)(void*,int)>(0x7C51A0)(h,24);
  auto *bones=reinterpret_cast<Frame*(__cdecl*)(void*)>(0x7C5120)(h);
  if(!bones||slot<0||slot>=128){status("Right hand matrix unavailable");return;}
  Frame hand=bones[slot];
  if(!(len(hand.x)>.5f && len(hand.x)<1.5f)){status("Invalid hand transform");return;}
  Pose pose{hand.apply(gpu.local.origin),unit(hand.rotate(gpu.local.axis))};
  auto now=GetTickCount64();
  float dt=lastDraw?float(now-lastDraw)*.001f:.016f;lastDraw=now;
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
  flow.tick(settings,pose,firing && controls(),dt,lod,collide);
  gpu.draw(device,flow,hand,settings,&v,&projection);
  status(FAILED(gpu.drawError)?"DX9 DrawPrimitive failed":gpu.draws?"World pass drew WaterFX":"World pass did not draw");
}
inline bool install(){
  worldReady=MH_CreateHook(reinterpret_cast<void*>(0x733F10),reinterpret_cast<void*>(world),
                         reinterpret_cast<void**>(&fading))==MH_OK;
  return worldReady;
}
} // namespace waterfx
