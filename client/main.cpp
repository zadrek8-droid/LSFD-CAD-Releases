#include "version.h"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <MinHook.h>
#include <algorithm>
#include <cstdio>
#include <d3d9.h>
#include <imgui.h>
#include <imgui_impl_dx9.h>
#include <imgui_impl_win32.h>
#include <string>
#include <windows.h>
#include <wincodec.h>
#include <filesystem>
#include <set>
#include <unordered_map>
#include "apparatus/panel_math.h"
namespace I = ImGui;
using V = IDirect3DDevice9;
HRESULT(WINAPI *endScene)(V *);
HRESULT(WINAPI *resetDevice)(V *, D3DPRESENT_PARAMETERS *);
WNDPROC prevProc;
HWND window;
V *device;
bool opened, qa, safe, debugLog, testing;
void diagnostic(const char *event);
std::string root;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM,
                                                             LPARAM);
#include "input/input.h"

#include "../tests/input_sim.h"
#include "cad/panel.h"
#include "mdt/interface.h"
#include "apparatus/runtime.h"
#ifdef RADIO_TEST
#include "../tests/portable_sim.h"
#endif
bool backbuffer(V *d) {
  IDirect3DSurface9 *target = nullptr, *back = nullptr;
  if (FAILED(d->GetRenderTarget(0, &target)))
    return false;
  bool ok = SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) &&
            back == target;
  target->Release();
  if (back)
    back->Release();
  return ok;
}
HRESULT WINAPI frame(V *d) {
  if (device && device != d)
    return endScene(d);
  if (!backbuffer(d)) {
    if (qa)
      printf("auxiliary target skipped\n");
    return endScene(d);
  }
  if (!device) {
    D3DDEVICE_CREATION_PARAMETERS cp{};
    if (FAILED(d->GetCreationParameters(&cp)) || !cp.hFocusWindow)
      return endScene(d);
    HWND focus = cp.hFocusWindow;
    char cls[100] = {};
    GetClassNameA(focus, cls, 100);
    qa = testing && std::string(cls) == "CadTest";
    if (!qa &&
        (!IsWindowVisible(focus) || GetAncestor(focus, GA_ROOT) != focus))
      return endScene(d);
    window = focus;
    I::CreateContext();
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX9_Init(d);
    I::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    setup();
    const auto fonts = root + "Resources/Apparatus/Fonts/";
    if (std::ifstream(fonts + "Inter-Medium.ttf") && std::ifstream(fonts + "Inter-SemiBold.ttf")) {
      apparatusCad::panelMedium = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-Medium.ttf").c_str(), 28.f);
      apparatusCad::panelSemiBold = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-SemiBold.ttf").c_str(), 30.f);
      apparatusCad::panelReadout = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-SemiBold.ttf").c_str(), 100.f);
    }
    prevProc = (WNDPROC)SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)proc);
    if (!prevProc) {
      diagnostic("Window subclass failed");
      ImGui_ImplDX9_Shutdown();
      ImGui_ImplWin32_Shutdown();
      I::DestroyContext();
      return endScene(d);
    }
    cadQueueHook = SetWindowsHookExW(WH_GETMESSAGE, captureQueue, nullptr, GetWindowThreadProcessId(window, nullptr));
    if (!cadQueueHook) diagnostic("Window queue hook unavailable");
    device = d;
    diagnostic("DX9 initialized");
    if (qa)
      printf("shortcut mods=%d key=%c\n", shortcut.mods, shortcut.key);
  }
  ++mapFrame;
  ImGui_ImplDX9_NewFrame();
  ImGui_ImplWin32_NewFrame();
  auto &io = I::GetIO();
  static int n = 0;
  if (qa)
#ifdef RADIO_TEST
    radioInput(++n, io);
#else
    simulate(++n, io);
#endif
  updateCAD();
  // DX9 backend renders an origin-zero viewport in DisplaySize pixels.
  if (!qa && io.DisplaySize.x > 0 && io.DisplaySize.y > 0) {
    IDirect3DSurface9 *bb = nullptr;
    if (SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
      D3DSURFACE_DESC desc{};
      if (SUCCEEDED(bb->GetDesc(&desc)) && desc.Width && desc.Height)
        io.DisplaySize = {float(desc.Width), float(desc.Height)};
      bb->Release();
    }
    portable::samplePointer(io);
  }
  if (!opened) {
    pin.clear();
    auth = false;
  }
  if (!mdt::positiveExtent(io.DisplaySize.x,io.DisplaySize.y)) {
    if (safe)
      releaseCAD();
    return endScene(d);
  }
  I::NewFrame();
  try {
#ifdef RADIO_TEST
    if (qa)
      radioRun(n);
#endif
    panel();
    if (!qa) apparatusCad::tick();
    if (!mdtOwns && !apparatusOwns)
      portable::overlay();
  } catch (const J::exception &) {
    ready = false;
    st = nullptr;
    mode.clear();
    sendOp("resync");
  }
  I::Render();
  if (!opened && safe && !radioOwns && !mdtOwns && !apparatusOwns)
    releaseCAD();
  ImGui_ImplDX9_RenderDrawData(I::GetDrawData());
  if (qa)
    testState(n);
  else {
    try {
      mdt::tick();
    } catch (const J::exception &) {
      mdt::closeTerminal();
    }
  }
  const auto result=endScene(d);
  if (!qa && !mdt::copyDisplay())
    mdt::displayFailed=true;
  return result;
}

HRESULT WINAPI reset(V *d, D3DPRESENT_PARAMETERS *p) {
  if (device == d) {
    if (safe)
      releaseCAD();
    togglePending = false;
    apparatusCad::finish();
    apparatusCad::tiller::close();
    apparatusCad::tiller::ui.fade = 0;
    portable::reset();
    releaseRadar();
    ImGui_ImplDX9_InvalidateDeviceObjects();
  }
  auto hr = resetDevice(d, p);
  if (device == d && SUCCEEDED(hr))
    ImGui_ImplDX9_CreateDeviceObjects();
  return hr;
}
DWORD WINAPI boot(void *module) {
  char path[MAX_PATH];
  GetModuleFileNameA((HMODULE)module, path, MAX_PATH);
  root = std::string(path).substr(0, std::string(path).find_last_of("\\") + 1) +
         "LSFD_CAD\\";
  auto exe = (BYTE *)GetModuleHandleA(nullptr);
  auto hdr = (IMAGE_NT_HEADERS *)(exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
  char app[MAX_PATH];
  GetModuleFileNameA(nullptr, app, MAX_PATH);
  testing = !_stricmp(strrchr(app, 92) + 1, "host.exe");
  if (!testing && (hdr->OptionalHeader.AddressOfEntryPoint != 0x424570 ||
                   hdr->FileHeader.TimeDateStamp != 0x427101ca))
    return 0;
  HMODULE pinned = nullptr;
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN |
                          GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                          reinterpret_cast<LPCSTR>(module), &pinned))
    return 0;
  debugLog = cfg("Debug", "Enabled", "false") == "true";
  diagnostic("LSFD CAD " CAD_VERSION_LABEL " loaded");
  if (!shortcut.parse(cfg("Input", "ToggleShortcut", "Ctrl+O")))
    diagnostic("Invalid shortcut. Using Ctrl+O");
  mdt::loadProfiles();
  prepare();
  HWND w = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 2, 2, 0, 0, 0, 0);
  auto a = Direct3DCreate9(32);
  V *d = nullptr;
  D3DPRESENT_PARAMETERS p{};
  p.Windowed = TRUE;
  p.SwapEffect = D3DSWAPEFFECT_DISCARD;
  p.hDeviceWindow = w;
  if (a &&
      SUCCEEDED(a->CreateDevice(0, D3DDEVTYPE_HAL, w,
                                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &p, &d))) {
    auto vt = *(void ***)d;
    if (MH_Initialize() == MH_OK &&
        MH_CreateHook(vt[42], (void *)frame, (void **)&endScene) == MH_OK &&
        MH_CreateHook(vt[16], (void *)reset, (void **)&resetDevice) == MH_OK) {
      if (!testing) {
        mdt::hookReady=mdt::installHooks();
        if (!mdt::hookReady)
          diagnostic("MDT game hooks unavailable");
        auto *target = reinterpret_cast<void *>(0x541DD0);
        gameInputHookReady =
            MH_CreateHook(target, reinterpret_cast<void *>(captureGamePads),
                          reinterpret_cast<void **>(&updateGamePads)) == MH_OK;
        mdtShortcutEnabled=mdt::hookReady && gameInputHookReady;
        if (!installKeyboardHooks())
          diagnostic("Keyboard polling hook initialization failed");
        if (!gameInputHookReady)
          diagnostic("Game input hook initialization failed");
      }
      if (MH_EnableHook(MH_ALL_HOOKS) == MH_OK)
        diagnostic("DX9 hooks enabled");
    }
    d->Release();
  }
  if (a)
    a->Release();
  if (!endScene || !resetDevice)
    diagnostic("DX9 hook initialization failed");
  DestroyWindow(w);
  return 0;
}
void diagnostic(const char *event) {
  if (debugLog)
    std::ofstream(root + "runtime.log", std::ios::app) << event << "\n";
}
BOOL WINAPI DllMain(HINSTANCE mod, DWORD why, LPVOID) {
  if (why == DLL_PROCESS_ATTACH) {
    HANDLE t = CreateThread(nullptr, 0, boot, mod, 0, nullptr);
    if (t)
      CloseHandle(t);
  }
  return TRUE;
}
