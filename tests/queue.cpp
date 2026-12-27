#include "../client/input/queue.h"
#include <cassert>
#include <initializer_list>

int main() {
  for (const UINT message : {WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN, WM_SYSKEYUP,
                             WM_CHAR, WM_SYSCHAR, WM_DEADCHAR, WM_UNICHAR,
                             WM_IME_CHAR})
    assert(cadQueue::keyboard(message));
  assert(!cadQueue::keyboard(WM_MOUSEWHEEL));
  assert(!cadQueue::keyboard(WM_KILLFOCUS));
}
