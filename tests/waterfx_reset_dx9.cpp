#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "../client/waterfx/dx9.h"
#include <cassert>
#include <cstdio>

int main(int argc,char **argv){
  assert(argc==2);
  using namespace waterfx;
  FocusInput input;
  FlowLock lock;
  for(unsigned i=0;i<10;++i){
    lock.sample(true,true,true,0,5000);
    assert(lock.sample(true,true,true,5000,5000)==FlowLock::Notice::Locked);
    input.interrupt(FocusInput::Left|FocusInput::Alt|FocusInput::Middle);
    input.interrupt(FocusInput::Left|FocusInput::Alt|FocusInput::Middle);
    assert(input.takeInterruption() && !input.takeInterruption());
    lock.cancel(false);
    lock.sample((input.blocked()&FocusInput::Left)==0,true,true,6000,5000);
    assert(!lock.active() && !lock.locked);
    input.release(FocusInput::Left);
    lock.sample((input.blocked()&FocusInput::Left)==0,true,true,6001,5000);
    assert(lock.active() && !lock.locked);
    assert(input.blocked()==(FocusInput::Alt|FocusInput::Middle));
    input.release(FocusInput::Alt|FocusInput::Middle);
    lock.sample(false,true,true,6002,5000);
    assert(!lock.active() && input.blocked()==0);
  }
  // The first click can reach WndProc before the next game frame.
  input.interrupt(FocusInput::Left);
  input.release(FocusInput::Left);
  assert(input.takeInterruption() && input.blocked()==0);

  const auto window=CreateWindowExW(0,L"STATIC",L"WaterFX Reset",WS_OVERLAPPED,
    0,0,320,240,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  assert(window);
  auto *dx=Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx);
  D3DPRESENT_PARAMETERS params{};
  params.Windowed=TRUE;
  params.SwapEffect=D3DSWAPEFFECT_DISCARD;
  params.BackBufferWidth=320;
  params.BackBufferHeight=240;
  params.hDeviceWindow=window;
  IDirect3DDevice9 *device=nullptr;
  assert(SUCCEEDED(dx->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
    D3DCREATE_SOFTWARE_VERTEXPROCESSING,&params,&device)));
  GPU gpu;
  assert(gpu.load(device,argv[1],0,false));
  const auto atlas=gpu.atlas[Drops];
  for(int i=0;i<10;++i){
    assert(SUCCEEDED(gpu.state->Capture()));
    gpu.releaseDeviceObjects();
    gpu.releaseDeviceObjects();
    assert(!gpu.vb && !gpu.state && gpu.atlas[Drops]==atlas);
    auto resetParams=params;
    assert(SUCCEEDED(device->Reset(&resetParams)));
    assert(SUCCEEDED(gpu.createDeviceObjects(device)));
    const auto vb=gpu.vb;
    const auto state=gpu.state;
    assert(SUCCEEDED(gpu.createDeviceObjects(device)));
    assert(gpu.vb==vb && gpu.state==state && gpu.atlas[Drops]==atlas);
    assert(SUCCEEDED(gpu.state->Capture()));
  }
  gpu.reset();
  assert(device->Release()==0);
  dx->Release();
  DestroyWindow(window);
  puts("WaterFX focus and 10 DX9 Reset cycles passed");
}
