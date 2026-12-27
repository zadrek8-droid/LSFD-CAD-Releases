#pragma once
#include "geometry.h"
#include "../gps/route.h"

namespace mdt {
struct Raster {
  void *parent;
  BYTE *pixels, *palette;
  int width, height, depth, stride;
};
struct Texture {
  Raster *raster;
  void *dictionary;
  void *links[2];
  char name[32], mask[32];
  unsigned filter;
};
struct Material {
  Texture *texture;
  BYTE red,green,blue,alpha;
  void *pipeline;
  float ambient,specular,diffuse;
};
static_assert(offsetof(Material,ambient)==12);
struct SurfaceMatch {
  const char *name;
  Material *material=nullptr;
  unsigned count=0;
};

inline Material *__cdecl collectMaterial(Material *material, void *data) {
  auto &match=*static_cast<SurfaceMatch *>(data);
  if (material->texture &&
      std::strncmp(material->texture->name,match.name,32)==0 &&
      match.material!=material) {
    match.material=material;
    ++match.count;
  }
  return material;
}
inline void *__cdecl collectAtomic(void *atomic, void *data) {
  const auto geometry=*reinterpret_cast<void **>(static_cast<BYTE *>(atomic)+0x18);
  using Enumerate=void *(__cdecl *)(void *,Material *(__cdecl *)(Material *,void *),void *);
  if (geometry)
    reinterpret_cast<Enumerate>(0x74C790)(geometry,collectMaterial,data);
  return atomic;
}
inline Material *screenMaterial(void *clump,const char *name) {
  if (!clump || *static_cast<BYTE *>(clump)!=2)
    return nullptr;
  SurfaceMatch match{name};
  using Enumerate=void *(__cdecl *)(void *,void *(__cdecl *)(void *,void *),void *);
  reinterpret_cast<Enumerate>(0x749B70)(clump,collectAtomic,&match);
  return match.count==1 ? match.material : nullptr;
}

constexpr int pixels = 512;
constexpr float logicalWidth=640.f, logicalHeight=480.f;
inline Texture *texture=nullptr;
inline IDirect3DSurface9 *target=nullptr, *readback=nullptr;
inline ImGuiContext *context=nullptr;
inline bool populated=false, awaitingReadback=false;

inline bool displayReady() {
  return device && context && target && readback;
}

struct ContextScope {
  ImGuiContext *previous=I::GetCurrentContext();
  ContextScope() { I::SetCurrentContext(context); }
  ~ContextScope() { I::SetCurrentContext(previous); }
};
inline void releaseDisplay() {
  populated=awaitingReadback=false;
  if (target) target->Release();
  if (readback) readback->Release();
  if (texture)
    reinterpret_cast<int (__cdecl *)(Texture *)>(0x7F3820)(texture);
  target=readback=nullptr;
  texture=nullptr;
  if (context) {
    auto *previous=I::GetCurrentContext();
    I::SetCurrentContext(context);
    if (I::GetIO().BackendRendererUserData)
      ImGui_ImplDX9_Shutdown();
    I::DestroyContext(context);
    I::SetCurrentContext(previous==context ? nullptr : previous);
    context=nullptr;
  }
}
inline void terminalStyle();
inline bool createDisplay() {
  if (context) return displayReady() && texture;
  if (!device) return false;
  if (FAILED(device->CreateRenderTarget(pixels,pixels,D3DFMT_A8R8G8B8,
            D3DMULTISAMPLE_NONE,0,FALSE,&target,nullptr)) ||
      FAILED(device->CreateOffscreenPlainSurface(pixels,pixels,D3DFMT_A8R8G8B8,
            D3DPOOL_SYSTEMMEM,&readback,nullptr))) {
    releaseDisplay();
    return false;
  }
  auto *raster=reinterpret_cast<Raster *(__cdecl *)(int,int,int,int)>(0x7FB230)(
      pixels,pixels,32,0x504);
  if (raster)
    texture=reinterpret_cast<Texture *(__cdecl *)(Raster *)>(0x7F37C0)(raster);
  if (!texture) {
    if (raster)
      reinterpret_cast<int (__cdecl *)(Raster *)>(0x7FB020)(raster);
    releaseDisplay();
    return false;
  }
  // Linear filter with clamped UVs.
  texture->filter=0x3302;
  ImGuiContext *previous=I::GetCurrentContext();
  context=I::CreateContext();
  I::SetCurrentContext(context);
  terminalStyle();
  const bool ok=ImGui_ImplDX9_Init(device);
  I::SetCurrentContext(previous);
  if (!ok)
    releaseDisplay();
  return ok;
}

inline void terminalStyle() {
  auto &io=I::GetIO();
  io.IniFilename=nullptr;
  io.LogFilename=nullptr;
  const auto path=root+"Resources/MDT/ShareTechMono-Regular.ttf";
  if (std::ifstream(path,std::ios::binary))
    io.Fonts->AddFontFromFileTTF(path.c_str(),23.f,nullptr,io.Fonts->GetGlyphRangesDefault());
  else
    io.Fonts->AddFontDefault();
  auto &style=I::GetStyle();
  style.WindowRounding=0;
  style.FrameRounding=0;
  style.WindowPadding={5,4};
  style.ItemSpacing={4,4};
  style.FramePadding={5,3};
  style.FrameBorderSize=1;
  style.Colors[ImGuiCol_WindowBg]={.025f,.025f,.035f,1};
  style.Colors[ImGuiCol_ChildBg]={.04f,.04f,.05f,1};
  style.Colors[ImGuiCol_Border]={.45f,.45f,.47f,1};
  style.Colors[ImGuiCol_Button]={.12f,.21f,.25f,1};
  style.Colors[ImGuiCol_ButtonHovered]={.18f,.34f,.40f,1};
  style.Colors[ImGuiCol_ButtonActive]={.23f,.44f,.47f,1};
}

inline bool uploadDisplay(ImDrawData *draw, float brightness) {
  if (!displayReady() || !draw || !draw->Valid || !std::isfinite(brightness) ||
      brightness<0 || brightness>1)
    return false;
  IDirect3DSurface9 *previous=nullptr, *depth=nullptr;
  D3DVIEWPORT9 viewport{};
  if (FAILED(device->GetViewport(&viewport)) ||
      FAILED(device->GetRenderTarget(0,&previous)))
    return false;
  device->GetDepthStencilSurface(&depth);
  bool success=SUCCEEDED(device->SetDepthStencilSurface(nullptr)) &&
               SUCCEEDED(device->SetRenderTarget(0,target));
  if (success) {
    const float sx=pixels/logicalWidth, sy=pixels/logicalHeight;
    for (int i=0;i<draw->CmdListsCount;++i) {
      auto *list=draw->CmdLists[i];
      for (auto &vertex:list->VtxBuffer) {
        vertex.pos.x*=sx;
        vertex.pos.y*=sy;
        const ImU32 color=vertex.col;
        vertex.col=(color&0xff000000u) |
          (ImU32(float((color>>16)&255)*brightness)<<16) |
          (ImU32(float((color>>8)&255)*brightness)<<8) |
          ImU32(float(color&255)*brightness);
      }
    }
    draw->ScaleClipRects({sx,sy});
    draw->DisplaySize={float(pixels),float(pixels)};
    success=SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1.f,0));
    if (success)
      ImGui_ImplDX9_RenderDrawData(draw);
  }
  device->SetRenderTarget(0,previous);
  device->SetDepthStencilSurface(depth);
  device->SetViewport(&viewport);
  previous->Release();
  if (depth) depth->Release();
  awaitingReadback=success;
  return success;
}
inline bool copyDisplay() {
  if (!awaitingReadback)
    return true;
  awaitingReadback=false;
  if (!displayReady() || !texture || !texture->raster)
    return false;
  if (FAILED(device->GetRenderTargetData(target,readback)))
    return false;
  D3DLOCKED_RECT source{};
  if (FAILED(readback->LockRect(&source,nullptr,D3DLOCK_READONLY)))
    return false;
  auto *raster=texture->raster;
  auto *dest=reinterpret_cast<BYTE *(__cdecl *)(Raster *,BYTE,int)>(0x7FB2D0)(raster,0,1);
  const bool copied=dest && raster->stride>=pixels*4 && raster->height>=pixels;
  if (copied)
    for (int y=0;y<pixels;++y)
      std::memcpy(dest+y*raster->stride,
                  static_cast<const BYTE *>(source.pBits)+y*source.Pitch,pixels*4);
  if (dest)
    reinterpret_cast<Raster *(__cdecl *)(Raster *)>(0x7FAEC0)(raster);
  readback->UnlockRect();
  populated=copied;
  return copied;
}
}
