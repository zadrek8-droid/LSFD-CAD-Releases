#include "../client/input/queue.h"
#include <cassert>
#include <initializer_list>
#include <windows.h>
static bool capture = false;
static HWND owner;
static int gameDown, gameUp, gameText, cadDown, cadUp, cadText, wheel, escape;
LRESULT CALLBACK sample(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_KEYDOWN && w != VK_ESCAPE)
    ++gameDown;
  if (m == WM_KEYUP)
    ++gameUp;
  if (m == WM_CHAR)
    ++gameText;
  if (m == WM_MOUSEWHEEL)
    ++wheel;
  if (m == WM_KEYDOWN && w == VK_ESCAPE) {
    ++escape;
    capture = false;
  }
  if (m == WM_KILLFOCUS)
    capture = false;
  return DefWindowProcW(h, m, w, l);
}
LRESULT CALLBACK route(int code, WPARAM action, LPARAM data) {
  if (code == HC_ACTION && action == PM_REMOVE)
    cadQueue::route(*reinterpret_cast<MSG *>(data), owner, capture,
                    [](HWND, UINT m, WPARAM, LPARAM) {
                      cadDown += m == WM_KEYDOWN;
                      cadUp += m == WM_KEYUP;
                      cadText += m == WM_CHAR;
                    });
  return CallNextHookEx(nullptr, code, action, data);
}
void testKey(WPARAM key = 'T') {
  LPARAM scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC) << 16;
  PostMessageW(owner, WM_KEYDOWN, key, scan | 1);
  PostMessageW(owner, WM_KEYUP, key, scan | 0xc0000001);
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}
int main() {
  WNDCLASSW wc{};
  wc.lpfnWndProc = sample;
  wc.hInstance = GetModuleHandle(nullptr);
  wc.lpszClassName = L"CADTestMessageOnly";
  assert(RegisterClassW(&wc));
  owner = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                          nullptr, wc.hInstance, nullptr);
  assert(owner);
  auto hk =
      SetWindowsHookExW(WH_GETMESSAGE, route, nullptr, GetCurrentThreadId());
  assert(hk);
  testKey();
  assert(gameDown == 1 && gameUp == 1 && gameText == 1);
  capture = true;
  for (WPARAM key : {'T','W','A','S','D','F','G','7',' ', '\b', '\r'})
    testKey(key);
  testKey(VK_DELETE);
  testKey(VK_LEFT);
  assert(gameDown == 1 && gameUp == 1 && gameText == 1 && cadText == 11 &&
         cadDown == 13 && cadUp == 13);
  SendMessageW(owner, WM_MOUSEWHEEL, 0, 0);
  assert(wheel == 1);
  SendMessageW(owner, WM_KEYDOWN, VK_ESCAPE, 0);
  testKey();
  assert(gameDown == 2 && escape == 1);
  capture = true;
  SendMessageW(owner, WM_KILLFOCUS, 0, 0);
  testKey();
  assert(gameText == 3);
  assert(UnhookWindowsHookEx(hk));
  DestroyWindow(owner);
}
