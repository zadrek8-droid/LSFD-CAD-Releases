// Only presentation keys are translated. The protocol always uses the original
// IDs.
J dictionary[2];
bool spanish = true, pulse = true, rememberWindow = true;
S tr(const S &key) {
  auto &d = dictionary[spanish];
  auto it = d.find(key);
  if (it != d.end() && it->is_string())
    return it->get<S>();
  return key;
}
S widget(const S &key) {
  return tr(key.substr(0, key.find("##"))) + "###" + key;
}
void languages() {
  spanish = cfg("Interface", "Language", "es") != "en";
  pulse = flag("Interface", "Highlight");
  rememberWindow = flag("Interface", "RememberWindowPosition");
  for (int i = 0; i < 2; i++) {
    std::ifstream file(root + "Resources/Languages/" + (i ? "es" : "en") +
                       ".json");
    if (file)
      dictionary[i] = J::parse(file, nullptr, false);
    if (!dictionary[i].is_object())
      dictionary[i] = J::object();
  }
}
S localizedError(S e) {
  S suffix = " unavailable";
  if (e.size() > suffix.size() &&
      e.compare(e.size() - suffix.size(), suffix.size(), suffix) == 0)
    return e.substr(0, e.size() - suffix.size()) + " " + tr("unavailable");
  return tr(e);
}
std::wstring folded(const S &s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
  std::wstring w(n, 0);
  if (n) {
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    w.pop_back();
  }
  CharLowerBuffW(w.data(), (DWORD)w.size());
  for (auto &c : w) {
    auto ix = std::wstring_view(L"áéíóúü").find(c);
    if (ix != std::wstring_view::npos)
      c = L"aeiouu"[ix];
  }
  return w;
}
bool typeCombo(S name, S &value, const J &list) {
  static std::wstring prefix;
  static int cursor = 0;
  static double last = 0;
  bool changed = false;
  I::SetNextItemWidth(std::max(95.f, width() - 185));
  if (!I::BeginCombo(widget(name).c_str(),
                     tr(value.empty() ? "None" : value).c_str(),
                     ImGuiComboFlags_HeightLarge))
    return false;
  bool init = I::IsWindowAppearing(), focus = I::IsWindowFocused();
  if (init) {
    prefix.clear();
    cursor = 0;
  }
  if (focus) {
    double t = I::GetTime();
    if (t - last > 1.35 && !prefix.empty()) {
      prefix.clear();
      init = true;
    }
    for (ImWchar c : I::GetIO().InputQueueCharacters)
      if (c >= 32 && c != 127) {
        char b[8] = {};
        wchar_t wc = c;
        WideCharToMultiByte(CP_UTF8, 0, &wc, 1, b, 7, nullptr, nullptr);
        if (prefix.size() < 64)
          prefix += folded(b);
        last = t;
        cursor = 0;
      }
    if (I::IsKeyPressed(ImGuiKey_Backspace) && !prefix.empty()) {
      prefix.pop_back();
      cursor = 0;
      last = t;
    }
  }
  std::vector<S> choices;
  for (auto &x : list) {
    auto k = str(x);
    if (prefix.empty() || folded(tr(k)).find(prefix) == 0)
      choices.push_back(k);
  }
  std::sort(choices.begin(), choices.end(),
            [](auto &a, auto &b) { return tr(a) < tr(b); });
  int count = int(choices.size());
  if (init && prefix.empty()) {
    auto a = std::find(choices.begin(), choices.end(), value);
    if (a != choices.end())
      cursor = int(a - choices.begin());
  }
#ifdef CAD_GALLERY
  if (I::GetFrameCount() == 376 || I::GetFrameCount() == 394)
    printf("matches=%d focus=%d\n", count, focus);
#endif
  bool move = init;
  if (focus && count) {
    int step = int(I::IsKeyPressed(ImGuiKey_DownArrow)) -
               int(I::IsKeyPressed(ImGuiKey_UpArrow));
    if (step) {
      cursor = (cursor + step + count) % count;
      move = true;
      last = I::GetTime();
    }
  }
  bool cancel = focus && I::IsKeyPressed(ImGuiKey_Escape);
  if (cancel)
    I::CloseCurrentPopup();
  for (int j = 0; j < count; j++) {
    bool here = j == cursor;
    if (here)
      I::PushStyleColor(ImGuiCol_Header, blue);
    bool clicked = I::Selectable(
        widget(choices[j].empty() ? "None" : choices[j]).c_str(), here);
    if (here) {
      if (move)
        I::SetScrollHereY(.5);
      I::PopStyleColor();
    }
    if (!cancel &&
        (clicked || (here && focus &&
                     (I::IsKeyPressed(ImGuiKey_Enter, false) ||
                      I::IsKeyPressed(ImGuiKey_KeypadEnter, false))))) {
      value = choices[j];
      changed = true;
      I::CloseCurrentPopup();
    }
  }
  if (!count)
    I::TextDisabled("%s", tr("No matches").c_str());
  I::EndCombo();
  return changed;
}
