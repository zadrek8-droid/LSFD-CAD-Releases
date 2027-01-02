#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "../client/waterfx/dx9.h"
#include "../client/waterfx/streaming.h"
#include <cassert>
#include <cstdio>

using namespace waterfx;
using Clock=std::chrono::steady_clock;
static double elapsed(Clock::time_point start){
  return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}

int main(int argc,char **argv){
  assert(argc==2);
  const std::filesystem::path assets=argv[1];
  const auto window=CreateWindowExW(0,L"STATIC",L"WaterFX Timing",WS_OVERLAPPED,
    0,0,640,480,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  assert(window);
  auto *dx=Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx);
  D3DPRESENT_PARAMETERS params{};
  params.Windowed=TRUE;
  params.SwapEffect=D3DSWAPEFFECT_DISCARD;
  params.BackBufferWidth=640;
  params.BackBufferHeight=480;
  params.EnableAutoDepthStencil=TRUE;
  params.AutoDepthStencilFormat=D3DFMT_D16;
  params.hDeviceWindow=window;
  IDirect3DDevice9 *device=nullptr;
  assert(SUCCEEDED(dx->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
    D3DCREATE_SOFTWARE_VERTEXPROCESSING,&params,&device)));

  GPU previous,current;
  const auto start=Clock::now();
  assert(previous.load(device,assets,2,false));
  const double synchronous=elapsed(start);
  WaterUpload staged;
  unsigned frames=0;
  double stagedMax=0,stagedTotal=0;
  const auto deadline=Clock::now()+std::chrono::seconds(30);
  while(current.level<0&&Clock::now()<deadline){
    const auto frame=Clock::now();
    assert(staged.advance(device,current,assets,2)!=WaterUpload::Result::Failed);
    const auto duration=elapsed(frame);
    stagedMax=std::max(stagedMax,duration);
    stagedTotal+=duration;
    ++frames;
    Sleep(1);
  }
  assert(current.level==2&&current.fields==previous.fields);
  for(int i=0;i<LayerCount;++i){
    auto *a=previous.atlas[i],*b=current.atlas[i];
    assert(a->GetLevelCount()==b->GetLevelCount());
    for(UINT mip=0;mip<a->GetLevelCount();++mip){
      D3DSURFACE_DESC desc{};
      assert(SUCCEEDED(a->GetLevelDesc(mip,&desc)));
      D3DLOCKED_RECT left{},right{};
      assert(SUCCEEDED(a->LockRect(mip,&left,nullptr,D3DLOCK_READONLY)));
      assert(SUCCEEDED(b->LockRect(mip,&right,nullptr,D3DLOCK_READONLY)));
      for(UINT y=0;y<desc.Height;++y)
        assert(std::memcmp(static_cast<char*>(left.pBits)+left.Pitch*y,
          static_cast<char*>(right.pBits)+right.Pitch*y,desc.Width*4)==0);
      assert(SUCCEEDED(a->UnlockRect(mip))&&SUCCEEDED(b->UnlockRect(mip)));
    }
  }
  std::printf("Equip preparation, high: synchronous %.2f ms; staged peak %.2f ms, total %.2f ms across %u polls\n",
    synchronous,stagedMax,stagedTotal,frames);
  current.local=previous.local;
  const Frame hand{{1,0,0},0,{0,1,0},0,{0,0,1},0,{0,0,.5f},0};
  Settings config;
  config.spread=55;
  auto measure=[&](GPU &gpu,bool fire){
    Flow flow;
    unsigned probes=0,draws=0;
    double peak=0;
    for(int i=0;i<120;++i){
      const auto frameStart=Clock::now();
      assert(SUCCEEDED(device->BeginScene()));
      flow.tick(config,gpu.emitter(hand),fire,1.f/60,1,[&](Point,Point){++probes;return Plane{};});
      if(!flow.rings.empty()||!flow.pool.empty())gpu.draw(device,flow,hand,config,nullptr,nullptr,false);
      assert(SUCCEEDED(device->EndScene()));
      if(fire)draws+=gpu.draws;
      peak=std::max(peak,elapsed(frameStart));
      if(i==0)std::printf("%s first frame %.2f ms\n",fire?"Spraying":"Equipped, closed",elapsed(frameStart));
    }
    assert((probes>0)==fire&&(draws>0)==fire);
    std::printf("%s peak over 120 frames %.2f ms\n",fire?"Spraying":"Equipped, closed",peak);
    return draws;
  };
  measure(current,false);
  const unsigned oldDraws=measure(previous,true);
  assert(oldDraws==measure(current,true));
  previous.reset();
  current.reset();
  assert(device->Release()==0);
  dx->Release();
  DestroyWindow(window);
  puts("Identical textures, mip levels, core maps and spray draw counts");
}
