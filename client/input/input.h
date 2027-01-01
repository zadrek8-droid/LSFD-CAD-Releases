#pragma once
#include <atomic>
#include <cctype>
#include <cstring>
#include <sstream>
#include "../radio/radio_hover.h"
#include "queue.h"

// DL-R1 only. Never change an existing chat, dialog or TextDraw cursor.
struct SampFocus {
  BYTE *base = nullptr, *game = nullptr;
  int mode = -1;
  bool busy = true;
  template <class T> static bool read(BYTE *p, T &out) {
    return p &&
           ReadProcessMemory(GetCurrentProcess(), p, &out, sizeof out, nullptr);
  }
  static inline int simulatedMode = 0;
  static inline bool simulatedBusy = false;
  bool identify() {
    base = (BYTE *)GetModuleHandleA("samp.dll");
    if (!base)
      return false;
    auto pe = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    if (pe->FileHeader.TimeDateStamp != 0x5a6a3130 ||
        pe->OptionalHeader.AddressOfEntryPoint != 0xfdb60 ||
        pe->OptionalHeader.SizeOfImage != 0x2be000)
      return false;
    return true;
  }
  bool cursor() {
    if (qa) {
      mode = simulatedMode;
      return true;
    }
    return identify() && read(base + 0x2aca3c, game) && game &&
           read(game + 0x61, mode);
  }
  bool sample() {
    if (qa) {
      mode = simulatedMode;
      busy = simulatedBusy;
      return true;
    }
    if (!identify())
      return false;
    static constexpr unsigned char prologue[] = {
        0x55, 0x8b, 0xec, 0x8b, 0x45, 8, 0x83, 0xf8, 2, 0x56, 0x57, 0x8b, 0xf1};
    if (memcmp(base + 0xa0530, prologue, sizeof prologue))
      return false;
    BYTE *chat = nullptr, *dialog = nullptr, *selection = nullptr;
    int typing, modal, picking;
    if (!read(base + 0x2aca3c, game) || !game || !read(game + 0x61, mode) ||
        !read(base + 0x2aca14, chat) || !chat || !read(chat + 0x14e0, typing) ||
        !read(base + 0x2ac9e0, dialog) || !dialog ||
        !read(dialog + 0x28, modal) || !read(base + 0x2ac9f8, selection) ||
        !selection || !read(selection, picking))
      return false;
    busy = typing || modal || picking;
    return true;
  }
  void set(int value) {
    if (qa) {
      simulatedMode = value;
      return;
    }
    using SetCursorMode = void(__thiscall *)(void *, int, BOOL);
    reinterpret_cast<SetCursorMode>(base + 0xa0530)(game, value, TRUE);
  }
};
struct Chord {
  int key = 'O', mods = 1;
  bool parse(std::string s) {
    int mask = 0, k = 0;
    s.erase(std::remove_if(s.begin(), s.end(),
                           [](unsigned char c) { return isspace(c); }),
            s.end());
    if (s.empty() || s.back() == '+')
      return false;
    for (char &c : s)
      c = (char)toupper((unsigned char)c);
    std::istringstream in(s);
    std::string token;
    while (std::getline(in, token, '+')) {
      if (token == "CTRL")
        mask |= 1;
      else if (token == "SHIFT")
        mask |= 2;
      else if (token == "ALT")
        mask |= 4;
      else if (!k && token.size() == 1 && isalnum((unsigned char)token[0]))
        k = token[0];
      else
        return false;
    }
    if (!mask || !k)
      return false;
    mods = mask;
    key = k;
    return true;
  }
} shortcut;
std::atomic_bool radioExit{false}, cadTone{false};
std::atomic_int observedWheel{0};
bool radioVisible = false, radioOwns = false, radioSim = false;
bool mdtOwns = false, apparatusOwns=false;
void (*onMdtInputReleased)() = nullptr;
bool mdtShortcutEnabled = false, mdtKeyHeld = false;
LPARAM mdtKeyScan = 0;
std::atomic_bool mdtTogglePending{false};
std::atomic_int mdtWheel{0};
int radioKey = VK_OEM_102;
portable::RadioActivation radioActivation;
void (*onRadioInputReleased)() = nullptr;
WPARAM heldRadioKey = 0;
bool radioPhysicalHeld = false;
LPARAM radioKeyScan = 0, cadKeyScan = 0;
constexpr LPARAM scanCodeMask = 0x1ff0000;
bool pointerClipped = false;
RECT originalClip{};
std::atomic_bool radioTogglePending{false};
int radioCursorShowCalls = 0;
void setRadioPointer(bool show) {
  if (qa)
    return;
  if (show) {
    if (radioCursorShowCalls)
      return;
    ClipCursor(nullptr);
    if (device)
      device->ShowCursor(FALSE);
    SetCursor(LoadCursor(nullptr, IDC_ARROW));
    int calls = 0, result = 0;
    do {
      result = ShowCursor(TRUE);
      ++calls;
    } while (result < 0 && calls < 16);
    radioCursorShowCalls = calls;
  } else {
    if (pointerClipped) {
      ClipCursor(&originalClip);
      pointerClipped = false;
    }
    while (radioCursorShowCalls > 0) {
      ShowCursor(FALSE);
      --radioCursorShowCalls;
    }
  }
}
// GTA SA 1.0 US. The executable is identified in boot().
void (__cdecl *updateGamePads)();
bool gameInputHookReady = false;

std::atomic_bool cadKeyboard{false};
std::atomic_bool releaseKeys[256]{};
SHORT (WINAPI *readAsyncKey)(int);
SHORT (WINAPI *readQueueKey)(int);
BOOL (WINAPI *readKeyboard)(PBYTE);

bool gameKeyboardCaller(const void *caller) {
  MEMORY_BASIC_INFORMATION memory{};
  if (!VirtualQuery(caller, &memory, sizeof memory))
    return false;
  return memory.AllocationBase == GetModuleHandleW(nullptr) ||
         memory.AllocationBase == GetModuleHandleW(L"samp.dll");
}

bool keyboardKey(int key) {
  return key >= VK_BACK && key < 256;
}

bool maskGameKey(int key) {
  if (!keyboardKey(key))
    return false;
  if (cadKeyboard)
    return true;
  return releaseKeys[key];
}

SHORT WINAPI captureAsyncKey(int key) {
  if (keyboardKey(key) && (cadKeyboard || releaseKeys[key]) &&
      gameKeyboardCaller(__builtin_return_address(0)) && maskGameKey(key))
    return 0;
  return readAsyncKey(key);
}

SHORT WINAPI captureQueueKey(int key) {
  const SHORT state = readQueueKey(key);
  if (keyboardKey(key) && (cadKeyboard || releaseKeys[key]) &&
      gameKeyboardCaller(__builtin_return_address(0)) && maskGameKey(key))
    return state & 1;
  return state;
}

BOOL WINAPI captureKeyboard(PBYTE keys) {
  const BOOL result = readKeyboard(keys);
  if (result && gameKeyboardCaller(__builtin_return_address(0)))
    for (int key = VK_BACK; key < 256; ++key)
      if (maskGameKey(key))
        keys[key] &= 1;
  return result;
}

bool installKeyboardHooks() {
  return MH_CreateHookApi(L"user32", "GetAsyncKeyState", (void *)captureAsyncKey,
                          (void **)&readAsyncKey) == MH_OK &&
         MH_CreateHookApi(L"user32", "GetKeyState", (void *)captureQueueKey,
                          (void **)&readQueueKey) == MH_OK &&
         MH_CreateHookApi(L"user32", "GetKeyboardState", (void *)captureKeyboard,
                          (void **)&readKeyboard) == MH_OK;
}

void releaseKeyboard() {
  if (!cadKeyboard)
    return;
  if (readAsyncKey)
    for (int key = VK_BACK; key < 256; ++key)
      releaseKeys[key] = readAsyncKey(key) < 0;
  cadKeyboard = false;
}

void clearGameInput() {
  if (!gameInputHookReady)
    return;
  // Temporary, current and previous GTA keyboard and mouse snapshots.
  std::memset(reinterpret_cast<void *>(0xB72CB0), 0, 3 * 0x270);
  std::memset(reinterpret_cast<void *>(0xB73404), 0, 3 * 0x14);
  reinterpret_cast<void (__cdecl *)()>(0x541BD0)();
  using GetPad = void *(__cdecl *)(int);
  using ClearPad = void (__thiscall *)(void *, bool, bool);
  for (int index = 0; index < 2; ++index)
    if (auto *pad = reinterpret_cast<GetPad>(0x53FB70)(index))
      reinterpret_cast<ClearPad>(0x541A70)(pad, false, true);
}

inline void (*localPadFilter)(bool)=nullptr;
inline bool (*localMouseFilter)(UINT,WPARAM)=nullptr;
void __cdecl captureGamePads() {
  if(localPadFilter)localPadFilter(false);
  if (cadKeyboard)
    clearGameInput();
  updateGamePads();
  if(localPadFilter)localPadFilter(true);
  if (safe)
    clearGameInput();
}

bool radioHeld() {
  return radioVisible &&
         (qa ? radioSim : radioPhysicalHeld);
}
bool held = false, firstOpen = false;
std::atomic_bool outriggerAvailable{false}, outriggerHeld{false};
std::atomic_bool togglePending{false}, lostFocus{false};
BYTE *owner = nullptr;
int testModifiers = 0;
void releaseCAD() {
  SampFocus s;
  bool restore =
      safe && s.sample() && s.game == owner && s.mode == 2 && !s.busy;
  clearGameInput();
  releaseKeyboard();
  safe = false;
  apparatusOwns=false;
  const bool hadTerminal = mdtOwns;
  mdtOwns = false;
  mdtWheel = 0;
  const bool hadRadio = radioOwns;
  radioOwns = false;
  if (hadRadio && onRadioInputReleased)
    onRadioInputReleased();
  if (restore)
    s.set(0);
  setRadioPointer(false);
  opened = false;
  owner = nullptr;
  firstOpen = false;
  if (I::GetCurrentContext()) {
    auto &io = I::GetIO();
    io.ClearEventsQueue();
    io.ClearInputKeys();
    io.ClearInputMouse();
    if (GetCapture() == window)
      ReleaseCapture();
  }
  if (hadTerminal && onMdtInputReleased)
    onMdtInputReleased();
  diagnostic("CAD closed");
}
bool foreground() {
  return qa || (GetForegroundWindow() == window && !IsIconic(window));
}
bool discardReleasedKey(UINT message, WPARAM key, LPARAM state) {
  if (cadKeyboard || key >= 256 || !releaseKeys[key])
    return false;
  const bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
  const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
  if (!up && !down)
    return false;
  if (down && (state & (1L << 30)))
    return true;
  releaseKeys[key] = false;
  if (key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU) {
    const UINT scan = ((state >> 16) & 0xff) | ((state & (1L << 24)) ? 0xe000 : 0);
    const UINT side = MapVirtualKeyW(scan,MAPVK_VSC_TO_VK_EX);
    if (side < 256)
      releaseKeys[side] = false;
  }
  if (key == unsigned(shortcut.key))
    held = false;
  return up;
}

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
WNDPROC sampInputProc = nullptr;
BOOL (__cdecl *sampCharInput)(unsigned);
BYTE *sampInputModule = nullptr;

LRESULT CALLBACK captureSampInput(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (h == window && discardReleasedKey(m,w,l))
    return 0;
  if (h == window && cadKeyboard) {
    if (cadQueue::keyboard(m))
      return proc(h,m,w,l);
    if (m == WM_INPUT)
      return DefWindowProc(h,m,w,l);
  }
  return sampInputProc(h,m,w,l);
}

BOOL __cdecl captureSampChar(unsigned character) {
  if (cadKeyboard) {
    if (GetCurrentThreadId() == GetWindowThreadProcessId(window,nullptr) &&
        I::GetCurrentContext())
      proc(window,WM_CHAR,character,0);
    return TRUE;
  }
  return sampCharInput(character);
}

bool installSampInput(SampFocus &focus) {
  if (sampInputModule)
    return sampInputModule == focus.base;

  // DL-R1 WndProc has four stdcall arguments. The character handler is a
  // separate cdecl entry and can open chat without querying keyboard state.
  auto *wnd = focus.base+0x610d0;
  auto *character = focus.base+0x61010;
  constexpr BYTE wndPrologue[]{0xa1,0x60,0xca,0x2a,0x10,0x83,0xec,0x10};
  constexpr BYTE charPrologue[]{0x8b,0x0d,0x14,0xca,0x2a,0x10,0x85,0xc9,0x74,0x20};
  BYTE actualWnd[sizeof wndPrologue], actualChar[sizeof charPrologue];
  if (!SampFocus::read(wnd,actualWnd) || !SampFocus::read(character,actualChar))
    return false;
  // The absolute operands are relocated if samp.dll is loaded off its base.
  if (actualWnd[0] != wndPrologue[0] ||
      memcmp(actualWnd+5,wndPrologue+5,sizeof wndPrologue-5) ||
      memcmp(actualChar,charPrologue,2) ||
      memcmp(actualChar+6,charPrologue+6,sizeof charPrologue-6))
    return false;
  if (MH_CreateHook(wnd,(void *)captureSampInput,(void **)&sampInputProc) != MH_OK)
    return false;
  if (MH_CreateHook(character,(void *)captureSampChar,(void **)&sampCharInput) != MH_OK) {
    MH_RemoveHook(wnd);
    return false;
  }
  if (MH_EnableHook(wnd) != MH_OK || MH_EnableHook(character) != MH_OK) {
    MH_RemoveHook(character);
    MH_RemoveHook(wnd);
    return false;
  }
  sampInputModule = focus.base;
  return true;
}

bool claimInput(bool cad = false) {
  SampFocus s;
  if ((!qa && !gameInputHookReady) || !s.sample() || s.busy || s.mode != 0) {
    diagnostic("Shortcut blocked: SA-MP unavailable or input already owned");
    return false;
  }
  if (cad && !qa && !installSampInput(s)) {
    diagnostic("CAD shortcut blocked: SA-MP keyboard capture unavailable");
    return false;
  }
  if (!qa)
    pointerClipped = GetClipCursor(&originalClip) != 0;
  s.set(2);
  owner = s.game;
  safe = true;
  SampFocus check;
  if (!check.sample() || check.mode != 2 || check.game != owner || check.busy) {
    releaseCAD();
    return false;
  }
  clearGameInput();
  setRadioPointer(true);
  return true;
}

bool acquireMdtInput() {
  if (safe || !foreground() || !claimInput())
    return false;
  mdtOwns = true;
  return true;
}

void updateCAD() {
  bool toggle = togglePending.exchange(false);
  static bool last = false;
  bool radioToggle = radioTogglePending.exchange(false);
  bool down = radioHeld();
  bool acquire = down && (radioToggle || !last);
  if (!qa && radioOwns && !down)
    releaseCAD();
  last = down;
  if (lostFocus.exchange(false) || !foreground()) {
    if (safe)
      releaseCAD();
    return;
  }
  if (!safe && !toggle && !acquire)
    return;
  SampFocus s;
  if (safe) {
    if (!s.sample() || s.busy || s.mode != 2 || s.game != owner) {
      releaseCAD();
      return;
    }
    if (radioOwns && toggle) {
      if (!qa && !installSampInput(s)) {
        diagnostic("CAD shortcut blocked: SA-MP keyboard capture unavailable");
        return;
      }
      radioOwns = false;
      if (onRadioInputReleased)
        onRadioInputReleased();
      cadKeyboard = opened = firstOpen = true;
      return;
    }
    if (toggle || (radioOwns && !down))
      releaseCAD();
    return;
  }
  if (!claimInput(toggle))
    return;
  radioOwns = !toggle;
  if (radioOwns) {
    diagnostic("Radio cursor acquired");
    return;
  }
  cadKeyboard = opened = firstOpen = true;
  diagnostic("CAD opened");
}
bool encodeSampChat(const std::string &text, char (&encoded)[128]) {
  wchar_t wide[401];
  BOOL substituted = FALSE;
  const int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(),
                                        -1, wide, 401);
  return chars && WideCharToMultiByte(1252, WC_NO_BEST_FIT_CHARS, wide, chars,
                                      encoded, sizeof encoded, nullptr, &substituted) &&
         !substituted;
}
bool sendSampChat(const std::string &text) {
  SampFocus focus;
  BYTE *input = nullptr, *session = nullptr;
  if (qa || !safe || !opened || !foreground() || text.empty() ||
      text.front() != '/' || text.find_first_of("\r\n") != std::string::npos ||
      !focus.sample() || focus.busy || focus.game != owner || focus.mode != 2 ||
      !SampFocus::read(focus.base + 0x2aca14, input) || !input ||
      !SampFocus::read(focus.base + 0x2aca24, session) || !session)
    return false;
  // Verified against the DL-R1 input submit routine's server command branch.
  static constexpr BYTE signature[] = {0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff};
  static constexpr BYTE lookupSignature[] = {0x53, 0x55, 0x56, 0x57, 0x8b, 0xf9};
  if (memcmp(focus.base + 0x69340, signature, sizeof signature) ||
      memcmp(focus.base + 0x69150, lookupSignature, sizeof lookupSignature))
    return false;
  const auto command = text.substr(1, text.find(' ') - 1);
  using FindCommand = void *(__thiscall *)(void *, const char *);
  if (reinterpret_cast<FindCommand>(focus.base + 0x69150)(input, command.c_str()))
    return false;
  char encoded[128];
  if (!encodeSampChat(text, encoded))
    return false;
  using Send = void(__thiscall *)(void *, const char *);
  reinterpret_cast<Send>(focus.base + 0x69340)(input, encoded);
  return true;
}
HHOOK cadQueueHook = nullptr;
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (discardReleasedKey(m,w,l))
    return 0;
  if (m == WM_DESTROY)
    { radioExit = true; if (cadQueueHook) UnhookWindowsHookEx(cadQueueHook); cadQueueHook = nullptr; }
  if (m == WM_KILLFOCUS || (m == WM_ACTIVATEAPP && !w) || m == WM_CANCELMODE ||
      m == WM_DESTROY) {
    held = false;
    radioPhysicalHeld = false;
    lostFocus = true;
    if(localMouseFilter)localMouseFilter(m,w);
    outriggerHeld = false;
    outriggerAvailable = false;
    togglePending = false;
    radioTogglePending = false;
    mdtKeyHeld = false;
    mdtTogglePending = false;
    if (safe && GetCurrentThreadId() == GetWindowThreadProcessId(h, nullptr))
      releaseCAD();
  }
  const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN,
             up = m == WM_KEYUP || m == WM_SYSKEYUP;
  if (w == 'R' && up && outriggerHeld.exchange(false))
    return 0;
  if (!qa && w == 'R' && down && outriggerAvailable && foreground() && !safe) {
    SampFocus focus;
    if (focus.sample() && !focus.busy && focus.mode == 0 &&
        (!(l & (1L << 30)) || outriggerHeld)) {
      outriggerHeld = true;
      return 0;
    }
  }
  const bool interactionKey = w == radioKey ||
      (radioKey == VK_OEM_102 && w == VK_OEM_COMMA &&
       (GetKeyState(VK_SHIFT) & 0x8000));
  if (!qa && up && radioPhysicalHeld && w == heldRadioKey) {
    radioPhysicalHeld = false;
    if (radioOwns)
      releaseCAD();
    return 0;
  }
  if (!qa && down && interactionKey && foreground() && radioVisible && !opened && !mdtOwns && !apparatusOwns) {
    if (radioPhysicalHeld)
      return 0;
    SampFocus focus;
    if (!(l & (1L << 30)) && focus.sample() && !focus.busy &&
        (radioOwns ? focus.mode == 2 : focus.mode == 0)) {
      radioPhysicalHeld = true;
      radioKeyScan = l & scanCodeMask;
      heldRadioKey = w;
      radioTogglePending = true;
      updateCAD();
      return 0;
    }
  }
  if (radioPhysicalHeld && (l & scanCodeMask) == radioKeyScan &&
      (m == WM_CHAR || m == WM_SYSCHAR))
    return 0;
  if (safe && m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
    SetCursor(LoadCursor(nullptr, IDC_ARROW));
    return TRUE;
  }
  static bool mdtEsc = false;
  if (mdtEsc && up && w == VK_ESCAPE) {
    mdtEsc = false;
    return 0;
  }
  if ((mdtOwns || apparatusOwns) && down && w == VK_ESCAPE) {
    mdtEsc = true;
    releaseCAD();
    return 0;
  }
  const int mods = qa ? testModifiers
                      : ((GetKeyState(VK_CONTROL) < 0 ? 1 : 0) |
                         (GetKeyState(VK_SHIFT) < 0 ? 2 : 0) |
                         (GetKeyState(VK_MENU) < 0 ? 4 : 0));
  if (w == 'M' && (down || up)) {
    if (mdtKeyHeld) {
      if (up)
        mdtKeyHeld = false;
      return 0;
    }
    if (mdtShortcutEnabled && down && mods == 1 && !(l & (1L << 30)) &&
        foreground() && (!safe || mdtOwns)) {
      SampFocus focus;
      if (mdtOwns || (focus.sample() && !focus.busy && focus.mode == 0)) {
        mdtKeyHeld = true;
        mdtKeyScan = l & scanCodeMask;
        mdtTogglePending = true;
        return 0;
      }
    }
  }
  if (mdtKeyHeld && (l & scanCodeMask) == mdtKeyScan &&
      (m == WM_CHAR || m == WM_SYSCHAR))
    return 0;
  if (mdtOwns && m == WM_MOUSEWHEEL)
    mdtWheel.fetch_add(GET_WHEEL_DELTA_WPARAM(w));
  if (w == shortcut.key) {
    if (up && held) {
      held = false;
      return 0;
    }
    if (down) {
      if (held)
        return 0;
      if (!(l & (1L << 30)) && mods == shortcut.mods && foreground()) {
        SampFocus s;
        if (!mdtOwns && !apparatusOwns && (safe || (s.sample() && !s.busy && s.mode == 0))) {
          held = true;
          cadKeyScan = l & scanCodeMask;
          togglePending = !togglePending.load();
          if (!qa)
            updateCAD();
          return 0;
        }
      }
    }
  }
  if (held && (l & scanCodeMask) == cadKeyScan &&
      (m == WM_CHAR || m == WM_SYSCHAR))
    return 0;
  if(localMouseFilter && localMouseFilter(m,w))return 0;
  if (!safe && m == WM_MOUSEWHEEL)
    observedWheel = GET_WHEEL_DELTA_WPARAM(w);
  if (safe && I::GetCurrentContext()) {
    // Foreground raw input requires DefWindowProc cleanup.
    if (m == WM_INPUT)
      return DefWindowProc(h, m, w, l);
    if ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || cadQueue::keyboard(m)) {
      ImGui_ImplWin32_WndProcHandler(h, m, w, l);
      return 0;
    }
  }
  return CallWindowProc(prevProc, h, m, w, l);
}

// Run on the window thread before DispatchMessage and any later subclass.

LRESULT CALLBACK captureQueue(int code, WPARAM action, LPARAM data) {
  if (code == HC_ACTION && action == PM_REMOVE) {
    auto &msg = *reinterpret_cast<MSG *>(data);
    const bool captured = cadKeyboard && foreground() && !lostFocus && I::GetCurrentContext();
    if (msg.hwnd == window && captured && msg.message == WM_INPUT) {
      DefWindowProc(window, msg.message, msg.wParam, msg.lParam);
      msg.message = WM_NULL;
      msg.wParam = msg.lParam = 0;
    }
    if (msg.hwnd == window && cadQueue::keyboard(msg.message)) {
      const auto key = msg.wParam;
      const bool down = msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN;
      if (discardReleasedKey(msg.message,key,msg.lParam)) {
        msg.message = WM_NULL;
        msg.wParam = msg.lParam = 0;
        return CallNextHookEx(cadQueueHook, code, action, data);
      }
      if (!captured && !qa && key == 'R' &&
          ((down && outriggerAvailable) || (!down && outriggerHeld))) {
        // Route before TranslateMessage so a consumed R cannot emit WM_CHAR.
        SampFocus focus;
        if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP ||
            (down && foreground() && !safe && focus.sample() && !focus.busy &&
             focus.mode == 0 && (!(msg.lParam & (1L << 30)) || outriggerHeld))) {
          proc(msg.hwnd, msg.message, msg.wParam, msg.lParam);
          msg.message = WM_NULL;
          msg.wParam = msg.lParam = 0;
          return CallNextHookEx(cadQueueHook, code, action, data);
        }
      }
      const bool shortcutDown = down && key == unsigned(shortcut.key) &&
        ((GetKeyState(VK_CONTROL) < 0 ? 1 : 0) |
         (GetKeyState(VK_SHIFT) < 0 ? 2 : 0) |
         (GetKeyState(VK_MENU) < 0 ? 4 : 0)) == shortcut.mods;
      const bool legacyChatKey = safe && !opened && foreground() && !lostFocus &&
        I::GetCurrentContext() &&
        ((msg.message == WM_CHAR && (key == 'T' || key == 't')) ||
         ((msg.message == WM_KEYDOWN || msg.message == WM_KEYUP) && key == 'T'));
      if (captured || legacyChatKey || (shortcutDown && !safe && foreground() && !qa)) {
        // Let the normal chain handle the shortcut when SA-MP already owns input.
        SampFocus focus;
        if (shortcutDown && (captured || (focus.sample() && !focus.busy && focus.mode == 0))) {
          proc(msg.hwnd, msg.message, msg.wParam, msg.lParam);
          msg.message = WM_NULL;
          msg.wParam = msg.lParam = 0;
        } else if (captured || legacyChatKey) {
          cadQueue::route(msg, window, true, proc);
        }
      }
    }
  }
  return CallNextHookEx(cadQueueHook, code, action, data);
}
