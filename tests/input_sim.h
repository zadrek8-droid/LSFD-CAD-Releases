// Only used by the standalone host.exe with the CadTest window class.
void simulate(int n, ImGuiIO &io) {
  io.DisplaySize = {1084, 721};
  io.ClearEventsQueue();
  io.AddFocusEvent(true);
  auto chord = [&](int mods, int key, bool repeat = false, bool up = true) {
    testModifiers = mods;
    SendMessage(window, WM_KEYDOWN, key, repeat ? (1L << 30) : 1);
    if (up)
      SendMessage(window, WM_KEYUP, key, 0);
  };
  auto toggle = []() {
    testModifiers = shortcut.mods;
    SendMessage(window, WM_KEYDOWN, shortcut.key, 1);
    SendMessage(window, WM_KEYUP, shortcut.key, 0);
  };
  if (n == 2 && shortcut.key != 'O')
    chord(1, 'O');
  if (n == 3)
    chord(0, shortcut.key);
  if (n == 5) {
    SampFocus::simulatedBusy = true;
    toggle();
  }
  if (n == 7) {
    SampFocus::simulatedBusy = false;
    SampFocus::simulatedMode = 3;
    toggle();
  }
  if (n == 9)
    SampFocus::simulatedMode = 0;
  if (n == 12)
    chord(shortcut.mods, shortcut.key, false, false);
  if (n > 12 && n < 20)
    chord(shortcut.mods, shortcut.key, true, false);
  if (n == 20)
    SendMessage(window, WM_KEYUP, shortcut.key, 0);
  if (n == 22 || n == 25 || n == 163 || n == 284 || n == 316)
    toggle();
  if (n == 32)
    SendMessage(window, WM_KILLFOCUS, 0, 0);
  if (n == 35)
    toggle();
  if (n == 37) {
    SampFocus::simulatedBusy = true;
  }
  if (n == 39) {
    SampFocus::simulatedBusy = false;
    SampFocus::simulatedMode = 0;
    toggle();
  }
  auto click = [&](int start, float x, float y) {
    int k = n - start;
    if (k >= 0 && k <= 5) {
      io.AddMousePosEvent(x, y);
      if (k == 2 || k == 4)
        io.AddMouseButtonEvent(0, k == 2);
    }
  };
#ifdef CAD_GALLERY
  if (n >= 399)
    io.DisplaySize = n < 414 ? ImVec2(800, 600) : ImVec2(1600, 900);
  click(299, 416, 172);
  click(365, 320, 195);
  if (n == 373)
    io.AddInputCharactersUTF8("inc");
  if (n == 380 || n == 381)
    io.AddKeyEvent(ImGuiKey_DownArrow, n == 380);
  if (n == 383 || n == 384)
    io.AddKeyEvent(ImGuiKey_Enter, n == 383);
  click(386, 320, 195);
  if (n == 392)
    io.AddInputCharactersUTF8("G");
  if (n == 396 || n == 397)
    io.AddKeyEvent(ImGuiKey_Escape, n == 396);
#else
  click(42, 173, 116);
  click(72, 118, 211);
  click(181, 88, 115);
  click(270, 66, 33);
  click(302, 1018, 32);
#endif
}
void testState(int n) {
  if (n == 3 || n == 5 || n == 7 || n == 19 || n == 23 || n == 30 || n == 33 ||
      n == 38 || n == 100 || n == 170 || n == 280 || n == 300 || n == 312 ||
      n == 320 || n == 10) {
    printf("frame %d open=%d mode=%d vertices=%d\n", n, opened,
           SampFocus::simulatedMode, I::GetDrawData()->TotalVtxCount);
    fflush(stdout);
  }
}
