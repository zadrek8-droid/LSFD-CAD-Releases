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
#include <shellapi.h>
#include "diagnostics/log.h"
#include "firetruck407/runtime.h"
#include "waterfx/resources.h"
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
bool backbuffer(V *);
#include "waterfx/runtime.h"
#ifdef RADIO_TEST
#include "../tests/portable_sim.h"
#endif
bool reportSamp(bool startup) {
  static std::atomic_bool reported{false};
  auto module = (BYTE *)GetModuleHandleW(L"samp.dll");
  if (!module) {
    if (startup)
      cadlog::event(cadlog::Level::Info,"SA-MP","samp.dll not loaded at startup");
    return false;
  }
  if (reported.exchange(true))
    return true;
  SampFocus samp;
  const auto pe = (IMAGE_NT_HEADERS *)(module+((IMAGE_DOS_HEADER *)module)->e_lfanew);
  const bool supported = samp.identify();
  cadlog::event(supported ? cadlog::Level::Info : cadlog::Level::Warning,"SA-MP",
      (supported ? S("0.3.DL-R1") : S("Version not identified"))+
      " | PE timestamp "+std::to_string(pe->FileHeader.TimeDateStamp)+
      " | entry RVA "+std::to_string(pe->OptionalHeader.AddressOfEntryPoint));
  return true;
}
void reportWindows() {
  OSVERSIONINFOW version{};
  version.dwOSVersionInfoSize = sizeof version;
  const auto query = reinterpret_cast<LONG (WINAPI *)(OSVERSIONINFOW *)>(
      GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion"));
  SYSTEM_INFO system{};
  GetNativeSystemInfo(&system);
  const auto arch = system.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x64" :
                    system.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL ? "x86" :
                    system.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "ARM64" : "unknown";
  const S number = query && query(&version) == 0 ?
      std::to_string(version.dwMajorVersion)+"."+std::to_string(version.dwMinorVersion)+
      "."+std::to_string(version.dwBuildNumber) : "version unavailable";
  cadlog::event(cadlog::Level::Info,"Startup","Windows "+number+" | "+arch+" | ASI x86");
}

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
    const bool imguiWin = ImGui_ImplWin32_Init(window);
    const bool imguiDx = ImGui_ImplDX9_Init(d);
    cadlog::event(imguiWin && imguiDx ? cadlog::Level::Info : cadlog::Level::Error,"ImGui",
        S("Context initialized | Win32 backend ")+(imguiWin ? "ready" : "failed")+
        " | DX9 backend "+(imguiDx ? "ready" : "failed"));
    I::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    waterStudio=waterfx::studio;
    setup();
    const auto fonts = root + "Resources/Apparatus/Fonts/";
    if (std::ifstream(fonts + "Inter-Medium.ttf") && std::ifstream(fonts + "Inter-SemiBold.ttf")) {
      apparatusCad::panelMedium = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-Medium.ttf").c_str(), 28.f);
      apparatusCad::panelSemiBold = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-SemiBold.ttf").c_str(), 30.f);
      apparatusCad::panelReadout = I::GetIO().Fonts->AddFontFromFileTTF((fonts + "Inter-SemiBold.ttf").c_str(), 100.f);
    }
    prevProc = (WNDPROC)SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)proc);
    if (!prevProc) {
      const auto error = GetLastError();
      cadlog::event(cadlog::Level::Error,"Input","Window subclass failed"+cadlog::errorText(error),
                    "Win32 "+std::to_string(error));
      ImGui_ImplDX9_Shutdown();
      ImGui_ImplWin32_Shutdown();
      I::DestroyContext();
      return endScene(d);
    }
    cadQueueHook = SetWindowsHookExW(WH_GETMESSAGE, captureQueue, nullptr, GetWindowThreadProcessId(window, nullptr));
    if (!cadQueueHook) {
      const auto error = GetLastError();
      cadlog::event(cadlog::Level::Error,"Input","Window queue hook unavailable"+cadlog::errorText(error),
                    "Win32 "+std::to_string(error));
    } else {
      cadlog::event(cadlog::Level::Info,"Input","Window hooks ready");
    }
    device = d;
    cadlog::event(cadlog::Level::Info,"DirectX9","Game render device initialized");
    if (qa)
      printf("shortcut mods=%d key=%c\n", shortcut.mods, shortcut.key);
  }
  static ULONGLONG nextSampReport = 0;
  static bool sampReported = false;
  if (!sampReported && GetTickCount64() >= nextSampReport) {
    sampReported = reportSamp(false);
    if (sampReported && !testing)
      Firetruck407Fix::installWhenReady();
    nextSampReport = GetTickCount64()+2000;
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
    if (!qa) {
      waterfx::update();
      apparatusCad::tick();
    }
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
    waterfx::beforeReset();
    portable::reset();
    releaseRadar();
    ImGui_ImplDX9_InvalidateDeviceObjects();
  }
  auto hr = resetDevice(d, p);
  if (device == d) {
    waterfx::afterReset(d,hr);
    if (SUCCEEDED(hr))
      ImGui_ImplDX9_CreateDeviceObjects();
  }
  return hr;
}
DWORD WINAPI boot(void *module) try {
  cadlog::start((HMODULE)module);
  reportWindows();
  const auto moduleDir = waterfx::moduleDirectory(static_cast<HMODULE>(module));
  if (moduleDir.empty()) {
    cadlog::event(cadlog::Level::Fatal,"Resources","ASI module directory unavailable");
    return 0;
  }
  waterfx::dataDirectory = moduleDir / L"LSFD_CAD";
  waterfx::resourceDirectory = waterfx::dataDirectory / L"Resources" / L"WaterFX";
  char path[MAX_PATH]{};
  const auto pathLength = GetModuleFileNameA((HMODULE)module, path, MAX_PATH);
  if (!pathLength || pathLength >= MAX_PATH) {
    const auto error = GetLastError();
    cadlog::event(cadlog::Level::Error,"Startup","Legacy resource path unavailable or truncated"+
                  cadlog::errorText(error), "Win32 "+std::to_string(error));
  }
  root = std::string(path).substr(0, std::string(path).find_last_of("\\") + 1) +
         "LSFD_CAD\\";
  auto exe = (BYTE *)GetModuleHandleA(nullptr);
  auto hdr = (IMAGE_NT_HEADERS *)(exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
  char app[MAX_PATH]{};
  GetModuleFileNameA(nullptr, app, MAX_PATH);
  const auto slash = strrchr(app,92);
  testing = !_stricmp(slash ? slash+1 : app,"host.exe");
  const bool supportedGame = hdr->OptionalHeader.AddressOfEntryPoint == 0x424570 &&
                             hdr->FileHeader.TimeDateStamp == 0x427101ca;
  const S gta = testing ? "Synthetic host" : supportedGame ? "GTA San Andreas 1.0 US" :
                                                             "GTA executable not identified";
  cadlog::event(cadlog::Level::Info,"Startup",gta+" | PE timestamp "+
      std::to_string(hdr->FileHeader.TimeDateStamp)+" | entry RVA "+
      std::to_string(hdr->OptionalHeader.AddressOfEntryPoint));
  reportSamp(true);
  if (!testing && !supportedGame) {
    cadlog::event(cadlog::Level::Fatal,"Startup","Unsupported game executable; initialization stopped");
    return 0;
  }
  HMODULE pinned = nullptr;
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN |
                          GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                          reinterpret_cast<LPCSTR>(module), &pinned))
  {
    const auto error = GetLastError();
    cadlog::event(cadlog::Level::Fatal,"Startup","Cannot pin ASI module"+cadlog::errorText(error),
                  "Win32 "+std::to_string(error));
    return 0;
  }
  debugLog = cfg("Debug", "Enabled", "false") == "true";
  cadlog::logger().enableDebug(debugLog);
  const auto config = GetFileAttributesA((root+"config.ini").c_str());
  cadlog::event(config == INVALID_FILE_ATTRIBUTES ? cadlog::Level::Warning : cadlog::Level::Info,
      "Configuration",config == INVALID_FILE_ATTRIBUTES ? "config.ini unavailable; defaults in use" :
                                                           "config.ini discovered");
  for (const char *name : {"radar.dxt","overview.raw","lib/lsfd_bass.dll","Resources/Radio",
                           "Resources/Apparatus/Fonts/Inter-Medium.ttf",
                           "Resources/Apparatus/Blender407/firetruck-407.json",
                           "Resources/Apparatus/Blender544/tiller-544.json",
                           "Resources/MDT/vehicles.json"}) {
    const auto present = GetFileAttributesA((root+name).c_str()) != INVALID_FILE_ATTRIBUTES;
    cadlog::event(present ? cadlog::Level::Info : cadlog::Level::Warning,"Resources",
                  S(name)+(present ? " present" : " unavailable"));
  }
  if (!shortcut.parse(cfg("Input", "ToggleShortcut", "Ctrl+O")))
    cadlog::event(cadlog::Level::Warning,"Configuration","Invalid shortcut. Using Ctrl+O");
  mdt::loadProfiles();
  cadlog::event(mdt::profiles.empty() ? cadlog::Level::Warning : cadlog::Level::Info,
      "MDT","Vehicle profiles loaded "+std::to_string(mdt::profiles.size()));
  prepare();
  HWND w = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 2, 2, 0, 0, 0, 0);
  if (!w) {
    const auto error = GetLastError();
    cadlog::event(cadlog::Level::Error,"DirectX9","Probe window creation failed"+cadlog::errorText(error),
                  "Win32 "+std::to_string(error));
  }
  auto a = Direct3DCreate9(32);
  if (!a)
    cadlog::event(cadlog::Level::Error,"DirectX9","Direct3DCreate9 returned no interface");
  V *d = nullptr;
  D3DPRESENT_PARAMETERS p{};
  p.Windowed = TRUE;
  p.SwapEffect = D3DSWAPEFFECT_DISCARD;
  p.hDeviceWindow = w;
  const auto result = a ? a->CreateDevice(0,D3DDEVTYPE_HAL,w,
                                         D3DCREATE_SOFTWARE_VERTEXPROCESSING,&p,&d) : E_FAIL;
  if (a && FAILED(result))
    cadlog::event(cadlog::Level::Error,"DirectX9","Probe device creation failed"+cadlog::errorText(DWORD(result)),
                  "HRESULT "+std::to_string(DWORD(result)));
  if (a && SUCCEEDED(result)) {
    auto vt = *(void ***)d;
    auto hook = MH_Initialize();
    if (hook == MH_OK && !testing)
      Firetruck407Fix::installWhenReady();
    if (hook == MH_OK)
      hook = MH_CreateHook(vt[42], (void *)frame, (void **)&endScene);
    if (hook == MH_OK)
      hook = MH_CreateHook(vt[16], (void *)reset, (void **)&resetDevice);
    if (hook == MH_OK) {
      if (!testing) {
        if(waterfx::install()){
          localMouseFilter=waterfx::mouse;
          localPadFilter=waterfx::pads;
        }else cadlog::event(cadlog::Level::Warning,"WaterFX","World pass unavailable");
        mdt::hookReady=mdt::installHooks();
        if (!mdt::hookReady)
          cadlog::event(cadlog::Level::Warning,"MDT","Game hooks unavailable");
        auto *target = reinterpret_cast<void *>(0x541DD0);
        gameInputHookReady =
            MH_CreateHook(target, reinterpret_cast<void *>(captureGamePads),
                          reinterpret_cast<void **>(&updateGamePads)) == MH_OK;
        mdtShortcutEnabled=mdt::hookReady && gameInputHookReady;
        if (!installKeyboardHooks())
          cadlog::event(cadlog::Level::Error,"Input","Keyboard polling hook initialization failed");
        if (!gameInputHookReady)
          cadlog::event(cadlog::Level::Error,"Input","Game input hook initialization failed");
      }
      hook = MH_EnableHook(MH_ALL_HOOKS);
      if (hook == MH_OK)
        cadlog::event(cadlog::Level::Info,"DirectX9","Render hooks enabled");
    }
    if (hook != MH_OK)
      cadlog::event(cadlog::Level::Error,"DirectX9",MH_StatusToString(hook),
                    "MinHook "+std::to_string(hook));
    d->Release();
  }
  if (a)
    a->Release();
  if (!endScene || !resetDevice)
    cadlog::event(cadlog::Level::Fatal,"DirectX9","Render hooks unavailable");
  DestroyWindow(w);
  return 0;
} catch (...) {
  cadlog::event(cadlog::Level::Fatal,"Startup","Unexpected initialization exception");
  return 0;
}
void diagnostic(const char *event) {
  cadlog::event(cadlog::Level::Debug,"Runtime",event);
}
BOOL WINAPI DllMain(HINSTANCE mod, DWORD why, LPVOID) {
  if (why == DLL_PROCESS_ATTACH) {
    HANDLE t = CreateThread(nullptr, 0, boot, mod, 0, nullptr);
    if (t)
      CloseHandle(t);
  }
  return TRUE;
}
