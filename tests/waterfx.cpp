#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "../client/waterfx/config.h"
#include "../client/waterfx/audio.h"
#include "../client/waterfx/hose_identity.h"
#include <cassert>
#include <cstdio>
using namespace waterfx;

static void physics(){
  for(const auto &p:patterns){
    const auto result=profile(p.angle);
    assert(std::abs(result.core-p.core)<.0001f && std::abs(result.fog-p.fog)<.0001f);
  }
  Settings s;
  s.budget=800;
  Flow sim;
  Pose nozzle{{0,0,1},{1,0,0}};
  int rays=0;
  auto trace=[&](Point,Point){++rays;return Plane{};};
  sim.tick(s,nozzle,true,.025f,1,trace);
  assert(!sim.pool.empty() && rays==1);
  auto first=sim.pool.front();
  nozzle.axis={0,1,0};
  sim.tick(s,nozzle,true,.025f,1,trace);
  assert(sim.pool.front().p.x>first.p.x && sim.pool.front().v.x>18);
  assert(sim.pool.back().v.y>18);
  sim.clear();
  auto wall=[](Point,Point){return Plane{{0,.52f,0},{0,-1,0},true};};
  bool impact=false,bounce=false;
  for(int i=0;i<120;i++){
    s.spread=2+i*.66f;
    sim.tick(s,nozzle,true,.016f,1,wall);
    assert(sim.pool.size()<=800);
    for(auto &p:sim.pool){
      assert(p.p.y<=.521f);
      bounce|=p.rebound && p.v.y<0;
      impact|=p.kind==Ground||p.kind==Crown;
    }
  }
  assert(impact && bounce);
  for(int i=0;i<125;i++)sim.tick(s,nozzle,false,.02f,1,wall);
  assert(sim.pool.empty() && sim.rings.empty());
  s={};
  sim.tick(s,nozzle,true,.016f,1,trace);
  assert(sim.opening>0 && sim.opening<1);
  s.spread=82;
  sim.tick(s,nozzle,true,.016f,1,trace);
  assert(sim.angle>2 && sim.angle<82);
  auto storage=sim.pool.data();
  bool split=false,plume=false;
  for(int i=0;i<80;++i){
    sim.tick(s,nozzle,true,.016f,1,trace);
    for(const auto &p:sim.pool){
      split|=p.kind==Break;
      plume|=p.kind==MistBloom;
      assert(std::isfinite(len(p.p)));
    }
  }
  assert(sim.angle>81.9f && sim.opening==1 && split && plume);
  const int stopped=rays;
  for(int i=0;i<110;++i){
    auto count=sim.pool.size();
    sim.tick(s,nozzle,false,.016f,1,trace);
    assert(!sim.active && sim.pool.size()<=count && rays==stopped);
  }
  assert(sim.pool.empty() && storage==sim.pool.data());
  s.speed=48;s.spread=2;
  for(int i=0;i<80;i++)sim.tick(s,nozzle,true,.004f,1,trace);
  for(size_t i=1;i<sim.rings.size();i++)assert(len(sim.rings[i-1].p-sim.rings[i].p)<.12f);
  puts("Profiles, rotation, budgets, breakup, rebounds, opening, cutoff and high-speed core OK");
}

static void persistence(const std::filesystem::path &file,const std::filesystem::path &defaults){
  assert(!std::filesystem::exists(file));
  std::ifstream supplied(defaults);
  assert(mountJson(decodeMount(ConfigJson::parse(supplied)))==mountJson(defaultMount));
  for(int q=0;q<4;++q){
    Settings saved;
    saved.quality=q;
    saved.budget=limits[q];
    for(const auto &control:sliders)saved.*control.value=mix(control.lo,control.hi,.27f+.13f*q);
    const float sensitivity=.17f+.12f*q;
    LockSettings lock{q%2==0,2.f+q*2.f};
    SoundSettings audio{q%2!=0,23*q};
    auto payload=studioJson(saved,sensitivity,lock,audio);
    payload["mount"]=mountJson(defaultMount);
    assert(writeConfig(file,payload)==ERROR_SUCCESS);
    ConfigJson loaded;
    {std::ifstream stream(file);loaded=ConfigJson::parse(stream);}
    Settings restored;
    float aim=0;
    LockSettings recoveredLock;
    SoundSettings recoveredAudio;
    decodeStudio(loaded,restored,aim,recoveredLock,recoveredAudio);
    assert(studioJson(restored,aim,recoveredLock,recoveredAudio)==studioJson(saved,sensitivity,lock,audio));
    assert(mountJson(decodeMount(loaded.at("mount")))==mountJson(defaultMount));
    HANDLE locked=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(locked!=INVALID_HANDLE_VALUE && writeConfig(file,ConfigJson::object())!=ERROR_SUCCESS);
    CloseHandle(locked);
    std::ifstream stream(file);
    assert(ConfigJson::parse(stream)==payload);
  }
  assert(writeConfig(file/"invalid.json",ConfigJson::object())!=ERROR_SUCCESS);
  {std::ofstream corrupt(file);corrupt<<"{";}
  std::ifstream corrupt(file);
  assert(ConfigJson::parse(corrupt,nullptr,false).is_discarded());
  auto legacy=mountJson(defaultMount);
  legacy["scale"]={1,2,3};
  assert(decodeMount(legacy).scale.x==2);
  puts("All presets and settings round-trip, defaults and failed replacement verified");
}

static void audioLifecycle(){
  struct TestBass {
    unsigned opened=0,played=0,freed=0;
    float level=0;
    DWORD create(BOOL,const void*,uint64_t,uint64_t,DWORD flags){
      assert(flags==0x80000004u);return ++opened;
    }
    BOOL release(DWORD){++freed;return TRUE;}
    BOOL play(DWORD,BOOL){++played;return TRUE;}
    BOOL volume(DWORD,DWORD attr,float value){if(attr==2)level=value;return TRUE;}
    int error(){return 0;}
  } bass;
  WaterLoop<TestBass> loop(bass);
  const auto fail=[](int){assert(false);};
  for(uint64_t now=100;now<=300;now+=10)
    loop.tick(L"fixture.wav",{true,.7f,float(now)*.001f,now},now,fail);
  assert(bass.opened==1 && bass.played==1 && bass.level>.69f);
  loop.tick(L"fixture.wav",{true,.2f,-.4f,310},310,fail);
  assert(bass.opened==1 && bass.level<.7f);
  loop.tick(L"fixture.wav",{},320,fail);
  assert(bass.freed==0);
  for(uint64_t now=330;now<=450;now+=10)loop.tick(L"fixture.wav",{},now,fail);
  assert(bass.freed==1);
  loop.tick(L"fixture.wav",{true,.7f,0,500},500,fail);
  assert(bass.opened==2);
  assert(soundPosition(12,6,.7f).gain<soundPosition(2,0,.7f).gain);
  assert(soundPosition(12,-6,.7f).pan<0);
  puts("WaterFX audio envelope, spatial gain and single-stream lifecycle OK");
}

static void serverHoseIdentity(){
  using namespace serverHose;
  BYTE entities[4]{};
  Mount accessory{2,12345,6,{.1f},entities,entities+1,true,true};
  Mount dynamic{20,8670,0,{.2f},entities+2,entities+3,true,true};
  assert(isCommand("/MANGUERA")&&isCommand("/manguera arg"));
  assert(!isCommand("/mangueras")&&!isCommand("manguera"));
  assert(identify({accessory},{accessory},{accessory},{}).same(accessory));
  assert(!identify({accessory},{},{accessory},{}).entity);
  assert(!identify({accessory},{accessory},{},{}).entity);
  assert(!identify({accessory,dynamic},{accessory,dynamic},{accessory,dynamic},{}).entity);
  assert(identify({accessory,dynamic},{accessory,dynamic},{accessory,dynamic},dynamic.profile()).same(dynamic));
  auto duplicate=dynamic;
  duplicate.slot=21;
  assert(!identify({dynamic,duplicate},{dynamic,duplicate},{dynamic,duplicate},dynamic.profile()).entity);
  auto changed=accessory;
  changed.transform[0]+=.1f;
  assert(!has({accessory},changed));
  auto recreated=accessory;
  recreated.wrapper=entities+2;
  recreated.entity=entities+3;
  assert(recreated.same(accessory)&&serverHose::changed(recreated,accessory));
  assert(identify({accessory,recreated},{accessory},{recreated},{}).entity==recreated.entity);
  auto reused=dynamic;
  reused.linked=false;
  assert(!reused.same(dynamic)&&!eligible(reused)&&eligible(dynamic));
  assert(identify({dynamic},{dynamic},{reused},{}).entity==nullptr);
  auto remote=dynamic;
  remote.linked=false;
  assert(!identify({remote},{remote},{remote},{}).entity);
  puts("Server hose command, attachment changes, ambiguity and learned match OK");
}

int main(int argc,char**argv){
  serverHoseIdentity();
  physics();
  audioLifecycle();
  FlowLock lock;
  using Notice=FlowLock::Notice;
  assert(lock.sample(true,true,true,1000,5000)==Notice::None && lock.active());
  assert(lock.sample(false,true,true,5999,5000)==Notice::None && !lock.active());
  assert(lock.sample(true,true,true,6000,5000)==Notice::None);
  assert(lock.sample(true,true,true,11000,5000)==Notice::Locked);
  assert(lock.sample(false,true,true,11001,5000)==Notice::None && lock.active());
  assert(lock.sample(true,true,true,12000,5000)==Notice::Closed && !lock.active());
  assert(lock.sample(true,true,true,30000,5000)==Notice::None && !lock.active());
  lock.sample(false,true,true,30001,5000);
  lock.sample(true,true,true,30002,2000);
  assert(lock.sample(true,true,true,32002,2000)==Notice::Locked);
  lock.sample(true,false,true,32003,2000);
  assert(!lock.active() && lock.sample(true,true,true,34004,2000)==Notice::None && !lock.active());
  lock.sample(false,true,true,34005,2000);
  lock.sample(true,true,false,34006,2000);
  assert(lock.sample(true,true,false,44006,2000)==Notice::None && !lock.locked);
  puts("Flow lock, cancellation and fresh click verified");
  for(int cycle=0;cycle<12;++cycle){
    assert(equipAction(false,false,true)==EquipAction::Wait);
    assert(equipAction(true,false,true)==EquipAction::Equip);
    assert(equipAction(true,true,false)==EquipAction::None);
    assert(equipAction(true,true,true)==EquipAction::Unequip);
    assert(equipAction(false,true,false)==EquipAction::Unequip);
  }
  assert(argc==4);
  persistence(argv[2],argv[3]);
  auto window=CreateWindowA("STATIC","WaterFX DX9 test",WS_POPUP,0,0,384,256,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
  auto dx=Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx && window);
  D3DPRESENT_PARAMETERS p{};
  p.Windowed=TRUE;p.SwapEffect=D3DSWAPEFFECT_DISCARD;p.hDeviceWindow=window;
  p.BackBufferWidth=384;p.BackBufferHeight=256;
  p.EnableAutoDepthStencil=TRUE;p.AutoDepthStencilFormat=D3DFMT_D16;
  IDirect3DDevice9 *d=nullptr;
  assert(SUCCEEDED(dx->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&p,&d)));
  static GPU gpu;
  Flow f;
  Settings s;
  Frame hand{{1,0,0},0,{0,1,0},0,{0,0,1},0,{0,0,.35f},0};
  for(int q=0;q<=3;q++){
    assert(gpu.load(d,std::string(argv[1])+"/",q));
    assert(gpu.parts[0].mesh.size()==620*3);
    Attachment adjustment{{.2f,.3f,.4f},{0,0,90},{2,3,4}};
    Frame bone{{0,1,0},0,{-1,0,0},0,{0,0,1},0,{41,62,8},0};
    auto adjusted=gpu.emitter(adjustment.apply(bone));
    assert(len(adjusted.origin-Point{40.7f-2*.2409578f,62.2f-3*.07916281f,8.4f+4*.15479086f})<.0001f);
    assert(len(adjusted.axis-unit({-2*.75880384f,-3*.55485731f,4*.34110132f}))<.0001f);
    s.quality=q;s.spread=patterns[q].angle;
    f.clear();
    f.tick(s,{hand.apply(gpu.local.origin),hand.rotate(gpu.local.axis)},true,.03f,1,[](Point,Point){return Plane{};});
    for(bool fixture:{true,false})for(auto z:{0.f,1.f}){
      assert(SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff000000,z,0)));
      d->SetRenderState(D3DRS_LIGHTING,TRUE);
      d->SetRenderState(D3DRS_ZENABLE,FALSE);
      d->SetRenderState(D3DRS_COLORWRITEENABLE,0);
      assert(SUCCEEDED(d->BeginScene()));
      D3DMATRIX view{},projection{};
      assert(SUCCEEDED(d->GetTransform(D3DTS_VIEW,&view)));
      assert(SUCCEEDED(d->GetTransform(D3DTS_PROJECTION,&projection)));
      gpu.draw(d,f,hand,s,&view,&projection,fixture);
      assert(gpu.submissions==gpu.draws && gpu.draws<=(fixture?12u:8u));
      assert(gpu.draws>0 && SUCCEEDED(gpu.drawError));
      assert(SUCCEEDED(d->EndScene()));
      DWORD v=0;d->GetRenderState(D3DRS_LIGHTING,&v);assert(v);
      d->GetRenderState(D3DRS_ZENABLE,&v);assert(!v);
      d->GetRenderState(D3DRS_COLORWRITEENABLE,&v);assert(!v);
      IDirect3DSurface9 *src=nullptr,*dst=nullptr;
      assert(SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&src)));
      D3DSURFACE_DESC desc;src->GetDesc(&desc);
      assert(SUCCEEDED(d->CreateOffscreenPlainSurface(384,256,desc.Format,D3DPOOL_SYSTEMMEM,&dst,nullptr)));
      assert(SUCCEEDED(d->GetRenderTargetData(src,dst)));
      D3DLOCKED_RECT r;assert(SUCCEEDED(dst->LockRect(&r,nullptr,D3DLOCK_READONLY)));
      int lit=0;
      for(int y=0;y<256;y++)for(int x=0;x<384;x++)
        if(((DWORD*)((BYTE*)r.pBits+r.Pitch*y))[x]&0xffffff)++lit;
      printf("Level %d fixture %d depth %.0f pixels %d\n",q,int(fixture),z,lit);
      assert(z>0 ? lit>30 : lit==0);
      dst->UnlockRect();dst->Release();src->Release();
    }
    auto *atlas=gpu.atlas[0];
    gpu.releaseDeviceObjects();
    gpu.releaseDeviceObjects();
    assert(!gpu.vb && !gpu.state && gpu.atlas[0]==atlas);
    assert(SUCCEEDED(d->Reset(&p)));
    assert(SUCCEEDED(gpu.createDeviceObjects(d)) && gpu.atlas[0]==atlas && gpu.level==q);
  }
  assert(gpu.load(d,std::string(argv[1])+"/",2,false));
  assert(!gpu.parts[0].tex);
  // Isolate every atlas with no nozzle geometry, core or diagnostic markers.
  gpu.debug=true;gpu.coreVisible=false;
  for(int i=0;i<LayerCount;i++){
    f.clear();
    f.pool.push_back({{0,0,.5f},{1,0,0},.12f,.6f,.2f,0,.6f,1,Layer(i),0,{}});
    assert(SUCCEEDED(d->BeginScene()));
    gpu.draw(d,f,hand,s,nullptr,nullptr,false);
    assert(gpu.draws==1 && SUCCEEDED(gpu.drawError));
    gpu.visible[i]=false;
    gpu.draw(d,f,hand,s,nullptr,nullptr,false);
    assert(!gpu.submissions);
    gpu.visible[i]=true;
    assert(SUCCEEDED(d->EndScene()));
  }
  gpu.reset();
  for(int cycle=0;cycle<12;++cycle){
    assert(gpu.load(d,std::string(argv[1])+"/",0,false));
    f.clear();f.clear();
    gpu.reset();gpu.reset();
    assert(!f.active && f.pool.empty() && f.rings.empty() && gpu.level<0 && !gpu.vb && !gpu.state);
    for(auto *atlas:gpu.atlas)assert(!atlas);
  }
  d->Release();dx->Release();DestroyWindow(window);
  puts("DX9 assets, depth, state restore and four resets OK");
}
