#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d3d9.h>
#include <algorithm>
#include <cassert>
#include <string>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_win32.h>

namespace I = ImGui;
bool opened = false, qa = true, safe = false;
HWND window;
IDirect3DDevice9 *device;
WNDPROC prevProc;
void diagnostic(const char *) {}
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
#include "../client/input/input.h"

int forwarded = 0;
LRESULT CALLBACK previous(HWND, UINT, WPARAM, LPARAM) {
  ++forwarded;
  return 1;
}

int main() {
  window = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 10, 10, nullptr,
                         nullptr, GetModuleHandle(nullptr), nullptr);
  assert(window);
  prevProc = previous;
  I::CreateContext();
  assert(ImGui_ImplWin32_Init(window));

  proc(window, WM_KEYDOWN, 'T', 0);
  assert(forwarded == 1);
  togglePending = true;
  updateCAD();
  assert(opened && safe && SampFocus::simulatedMode == 2);
  proc(window, WM_KEYDOWN, 'T', 0);
  proc(window, WM_CHAR, 't', 0);
  proc(window, WM_KEYUP, 'T', 0);
  proc(window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
  assert(forwarded == 1);
  bool typed = false, scrolled = false;
  for (const auto &event : I::GetCurrentContext()->InputEventsQueue) {
    typed |= event.Type == ImGuiInputEventType_Text && event.Text.Char == 't';
    scrolled |= event.Type == ImGuiInputEventType_MouseWheel &&
                event.MouseWheel.WheelY == 1.0f;
  }
  assert(typed && scrolled);

  proc(window, WM_KILLFOCUS, 0, 0);
  assert(!safe && !opened && SampFocus::simulatedMode == 0);
  assert(I::GetCurrentContext()->InputEventsQueue.empty());
  proc(window, WM_KEYDOWN, 'T', 0);
  assert(forwarded == 3);
  updateCAD();
  radioVisible = radioSim = true;
  updateCAD();
  assert(safe && radioOwns && !opened);
  proc(window, WM_KEYDOWN, 'T', 0);
  assert(forwarded == 3);
  radioSim = false;
  updateCAD();
  assert(!safe && !radioOwns && SampFocus::simulatedMode == 0);

  mdtShortcutEnabled = true;
  testModifiers = 1;
  SampFocus::simulatedBusy = true;
  proc(window, WM_KEYDOWN, 'M', 0);
  assert(!mdtTogglePending && forwarded == 4);
  SampFocus::simulatedBusy = false;
  proc(window, WM_KEYDOWN, 'M', 0);
  assert(mdtTogglePending.exchange(false));
  proc(window, WM_CHAR, 13, 0);
  proc(window, WM_KEYDOWN, 'M', 1L << 30);
  assert(!mdtTogglePending && forwarded == 4);
  proc(window, WM_KEYUP, 'M', 0);
  assert(acquireMdtInput());
  proc(window, WM_KEYDOWN, 'M', 0);
  proc(window, WM_KEYUP, 'M', 0);
  assert(mdtTogglePending.exchange(false) && forwarded == 4);
  releaseCAD();

  ImGui_ImplWin32_Shutdown();
  I::DestroyContext();
  DestroyWindow(window);
}
