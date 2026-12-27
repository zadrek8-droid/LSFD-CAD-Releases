#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <cassert>

int main() {
  const auto window=CreateWindowA("STATIC","LSFD texture QA",WS_POPUP,
      0,0,64,64,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
  assert(window);
  auto *dx=Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx);
  D3DPRESENT_PARAMETERS p{};
  p.Windowed=TRUE;
  p.SwapEffect=D3DSWAPEFFECT_DISCARD;
  p.hDeviceWindow=window;
  IDirect3DDevice9 *device=nullptr;
  assert(SUCCEEDED(dx->CreateDevice(0,D3DDEVTYPE_HAL,window,
      D3DCREATE_SOFTWARE_VERTEXPROCESSING,&p,&device)));
  IDirect3DSurface9 *target=nullptr, *copy=nullptr, *back=nullptr;
  assert(SUCCEEDED(device->GetRenderTarget(0,&back)));
  assert(SUCCEEDED(device->CreateRenderTarget(512,512,D3DFMT_A8R8G8B8,
      D3DMULTISAMPLE_NONE,0,FALSE,&target,nullptr)));
  assert(SUCCEEDED(device->CreateOffscreenPlainSurface(512,512,D3DFMT_A8R8G8B8,
      D3DPOOL_SYSTEMMEM,&copy,nullptr)));
  assert(SUCCEEDED(device->BeginScene()));
  assert(SUCCEEDED(device->SetRenderTarget(0,target)));
  constexpr D3DCOLOR expected=0xff22a53b;
  assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,expected,1,0)));
  assert(SUCCEEDED(device->SetRenderTarget(0,back)));
  assert(SUCCEEDED(device->EndScene()));
  assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));
  D3DLOCKED_RECT data{};
  assert(SUCCEEDED(copy->LockRect(&data,nullptr,D3DLOCK_READONLY)));
  assert(data.Pitch>=512*4);
  const auto *start=static_cast<const DWORD *>(data.pBits);
  const auto *last=reinterpret_cast<const DWORD *>(static_cast<const BYTE *>(data.pBits)+511*data.Pitch);
  assert(start[0]==expected && last[511]==expected);
  copy->UnlockRect();
  back->Release();
  copy->Release();
  target->Release();
  device->Release();
  dx->Release();
  DestroyWindow(window);
}
