#pragma once
#include <windows.h>
namespace cadQueue {
inline bool keyboard(unsigned message) {
  return (message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
         message == WM_IME_CHAR || message == WM_IME_KEYDOWN ||
         message == WM_IME_KEYUP;
}
template <class Handler>
bool route(MSG &msg, HWND window, bool captured, Handler handle) {
  if (msg.hwnd != window || !captured || !keyboard(msg.message))
    return false;
  if ((msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN))
    TranslateMessage(&msg);
  handle(msg.hwnd, msg.message, msg.wParam, msg.lParam);
  msg.message = WM_NULL;
  msg.wParam = msg.lParam = 0;
  return true;
}
} // namespace cadQueue
