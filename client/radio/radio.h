#include "radio_hover.h"
#pragma once
#include "radio_audio.h"
namespace portable {
struct Preferences {
  bool power = true, reduce = true;
  int channel = 0, volume = 40, size = 64, x = 99, y = 99, key = 0;
  Options opt;
} prefs;
ULONGLONG volumeUntil = 0, lightUntil = 0;
float slide = 0;
bool dragging = false;
HudMotion hudMotion;
bool controlHeld = false;

void releaseOverlayInput() {
  controlHeld = dragging = false;
  hudMotion.hover(false, false, 0, 0);
  const auto now = GetTickCount64();
  hudMotion.aim(radioActivation.automatic() ? HudState::Collapsed : HudState::Hidden,
                now * .001);
}

constexpr int keysHeld[] = {VK_OEM_102, VK_F8, VK_F9};
const char *keyCode[] = {"LessThan", "F8", "F9"};
const char *keyText[] = {"<", "F8", "F9"};
struct Hit {
  S action;
  float x, y, w, h;
};
std::vector<Hit> hits;
Bytes shell, faces;
Surface body, screen;
bool valid = false, dirty = false;
ULONGLONG changed = 0;
void sync() {
  radioVisible = valid;
  onRadioInputReleased = releaseOverlayInput;
  radioKey = keysHeld[prefs.key];
  {
    std::lock_guard lock(mutex);
    options = prefs.opt;
  }
  gain = prefs.volume;
  duck = prefs.reduce;
  desired = prefs.power
                ? prefs.channel
                : -1;
}
void change() {
  if (gain != prefs.volume) {
    volumeUntil = GetTickCount64() + 1300;
    effect("volume_click");
  }
  if (desired >= 0 && prefs.channel != desired)
    effect("channel_change");
  lightUntil = GetTickCount64() + 1800;
  sync();
  dirty = true;
  changed = GetTickCount64();
}
void persist() {
  if (!dirty || GetTickCount64() - changed < 175)
    return;
  dirty = false;
  static std::atomic_int latest{0};
  int order = ++latest;
  std::thread([p = prefs, order] {
    static std::mutex lock;
    std::lock_guard guard(lock);
    if (latest != order)
      return;
    auto path = root + "config.ini";
    auto put = [&](const char *k, S v) {
      WritePrivateProfileStringA("Radio", k, v.c_str(), path.c_str());
    };
    auto flag = [&](const char *k, bool b) { put(k, b ? "true" : "false"); };
    flag("ambient", p.opt.ambient);
    flag("chat", p.opt.chat);
    flag("AllChat", p.opt.allChat);
    flag("Log", p.opt.record);
    flag("RawChat", p.opt.rawChat);
    put("TailVolume", std::to_string(p.opt.tail));
    put("TailVariant", std::to_string(p.opt.variant));
    flag("start", p.opt.start);
    flag("end", p.opt.end);
    flag("collapsed", p.opt.collapsed);
    flag("expand", p.opt.expand);
    flag("debug", p.opt.debug);
    put("bed", std::to_string(p.opt.bed));
    put("voice", std::to_string(p.opt.voice));
    put("fx", std::to_string(p.opt.fx));
    flag("Power", p.power);
    flag("Duck", p.reduce);
    put("Channel", std::to_string(p.channel + 1));
    put("Volume", std::to_string(p.volume));
    put("Size", std::to_string(p.size));
    put("X", std::to_string(p.x));
    put("Y", std::to_string(p.y));
    put("InteractionKey", keyCode[p.key]);
  }).detach();
}
void prepare() {
  auto number = [](const char *k, const char *d, int lo, int hi) {
    return std::clamp(atoi(cfg("Radio", k, d).c_str()), lo, hi);
  };
  prefs.opt.ambient =
      cfg("Radio", "ambient", prefs.opt.ambient ? "true" : "false") == "true";
  prefs.opt.chat =
      cfg("Radio", "chat", prefs.opt.chat ? "true" : "false") == "true";
  prefs.opt.allChat = cfg("Radio", "AllChat", "true") == "true";
  prefs.opt.record = cfg("Radio", "Log", "false") == "true";
  prefs.opt.rawChat = cfg("Radio", "RawChat", "false") == "true";
  sync();
  std::thread(captureChat).detach();
  prefs.opt.tail = number("TailVolume", "54", 0, 100);
  prefs.opt.variant = number("TailVariant", "0", 0, 10);
  prefs.opt.start =
      cfg("Radio", "start", prefs.opt.start ? "true" : "false") == "true";
  prefs.opt.end =
      cfg("Radio", "end", prefs.opt.end ? "true" : "false") == "true";
  prefs.opt.collapsed = cfg("Radio", "collapsed",
                            prefs.opt.collapsed ? "true" : "false") == "true";
  prefs.opt.expand =
      cfg("Radio", "expand", prefs.opt.expand ? "true" : "false") == "true";
  prefs.opt.debug =
      cfg("Radio", "debug", prefs.opt.debug ? "true" : "false") == "true";
  prefs.opt.bed = number("bed", std::to_string(prefs.opt.bed).c_str(), 0, 100);
  prefs.opt.voice =
      number("voice", std::to_string(prefs.opt.voice).c_str(), 0, 100);
  prefs.opt.fx = number("fx", std::to_string(prefs.opt.fx).c_str(), 0, 100);
  prefs.power = flag("Radio", "Power");
  prefs.reduce = flag("Radio", "Duck");
  prefs.channel = number("Channel", "1", 1, 7) - 1;
  prefs.volume = number("Volume", "40", 0, 100);
  prefs.size = number("Size", "64", 35, 94);
  prefs.x = number("X", "99", 0, 100);
  prefs.y = number("Y", "99", 0, 100);
    for (int j = 0; j < int(std::size(keysHeld)); j++)
    if (cfg("Radio", "InteractionKey") == keyCode[j])
      prefs.key = j;
  const S folder = "Resources/Radio/";
  auto json = [&](S file) {
    std::ifstream f(root + folder + file);
    return f ? J::parse(f, nullptr, false) : J();
  };
  try {
    auto list = json("radio_channels.json");
    auto controls = json("radio_controls.json");
    if (!controls.is_object() || !list.is_object() ||
        list.at("channels").size() != 7)
      return;
    for (auto &item : list.at("channels")) {
      int i = item.at("id").get<int>();
      if (i < 1 || i > 7 || !channels[i - 1].name.empty())
        return;
      auto &c = channels[i - 1];
      c.name = item.at("name");
      c.freq = item.at("frequency_ic");
      c.folder = item.value("folder", "0" + std::to_string(i));
      c.slot = -1;
      for (int n = 1; n <= 7; n++)
        if (item.at("visual") ==
            "Textures/channel_0" + std::to_string(n) + ".png")
          c.slot = n - 1;
      if (c.slot < 0 || c.name.empty())
        return;
    }
    if (controls.size() != 13)
      return;
    for (auto name : {"channel", "power", "left", "right", "up", "down", "1",
                      "2", "3", "4", "5", "6", "7"})
      if (!controls.contains(name))
        return;
    for (auto &[id, a] : controls.items()) {
      if (!a.is_array() || a.size() != 4)
        return;
      Hit h{id, a.at(0), a.at(1), a.at(2), a.at(3)};
      if (h.x < 0 || h.y < 0 || h.w <= 0 || h.h <= 0 || h.x + h.w > 1.001 ||
          h.y + h.h > 1.001)
        return;
      hits.push_back(h);
    }
  } catch (const J::exception &) {
    return;
  }
  readAsset(shell, folder + "body.bgra", 256 * 1024 * 4);
  readAsset(faces, folder + "lcd.bgra", 512 * 512 * 4);
  valid = !shell.empty() && !faces.empty() && hits.size() >= 13;
  sync();
  if (!valid)
    recordDiagnostic(Diagnostic::Resource);
  std::thread(listen).detach();
}
void reset() {
  body.release();
  screen.release();
}
S labelChannel(int i) {
  return "0" + std::to_string(i + 1) + "   " + channels[i].name + "   /   " +
         channels[i].freq;
}
S connection() {
  if (!valid)
    return tr("Radio assets missing");
  if (!prefs.power)
    return tr("Radio off");
  if (status == Unavailable)
    return tr("Audio unavailable");
  return rx ? "RX" : tr("Ready");
}
#ifdef RADIO_TEST
int qaPage = 0;
#endif
void settings() {
#ifdef RADIO_TEST
  if (qa)
    I::SetNextItemOpen(true);
#endif
  if (!I::CollapsingHeader(widget("Portable Radio").c_str()))
    return;
  if (!valid) {
    text("Radio assets missing", red);
    return;
  }
  auto toggle = [](const char *k, bool &v) {
    if (I::Checkbox(widget(k).c_str(), &v))
      change();
  };
  auto slider = [](const char *k, int &v, int lo, int hi) {
    I::SetNextItemWidth(std::max(100.f, width() - 210));
    if (I::SliderInt(widget(k).c_str(), &v, lo, hi, "%d%%",
                     ImGuiSliderFlags_AlwaysClamp))
      change();
  };
  auto &o = prefs.opt;
  if (!I::BeginTabBar("APX"))
    return;
  auto tab = [](const char *name, int n) {
    int flags = 0;
#ifdef RADIO_TEST
    if (qa && qaPage == n)
      flags = ImGuiTabItemFlags_SetSelected;
#endif
    return I::BeginTabItem(widget(name).c_str(), nullptr, flags);
  };
  if (tab("General", 0)) {
    line();
    if (I::Checkbox(widget("Power").c_str(), &prefs.power)) {
      effect(prefs.power ? "power_on" : "power_off");
      change();
    }
    I::SetNextItemWidth(std::max(160.f, width() - 156));
    if (I::BeginCombo(widget("Channel").c_str(),
                      labelChannel(prefs.channel).c_str())) {
      for (int j = 0; j < 7; j++)
        if (I::Selectable(labelChannel(j).c_str(), j == prefs.channel)) {
          prefs.channel = j;
          change();
        }
      I::EndCombo();
    }
    rawText(connection(), muted);
    toggle("Collapsed", o.collapsed);
    toggle("Expand on hover", o.expand);
    slider("Size", prefs.size, 35, 94);
    slider("Horizontal", prefs.x, 0, 100);
    slider("Vertical", prefs.y, 0, 100);
    if (btn("Default position")) {
      prefs.x = prefs.y = 99;
      prefs.size = 64;
      change();
    }

    I::SetNextItemWidth(std::max(100.f, width() - 242));
    if (I::BeginCombo(widget("Interaction key").c_str(),
                      tr(keyText[prefs.key]).c_str())) {
      for (int j = 0; j < int(std::size(keysHeld)); j++)
        if (I::Selectable(tr(keyText[j]).c_str(), j == prefs.key)) {
          prefs.key = j;
          change();
        }
      I::EndCombo();
    }
    I::EndTabItem();
  }
  if (tab("Audio", 1)) {
    slider("Radio volume", prefs.volume, 0, 100);
    slider("Ambient level", o.bed, 0, 100);
    slider("IC level", o.voice, 0, 100);
    slider("Effects", o.fx, 0, 100);
    toggle("Local recordings", o.ambient);
    toggle("Recognize messages", o.chat);
    if (badDictionary)
      text("Check radio JSON", red);
    toggle("Start tone", o.start);
    line();
    toggle("End tone", o.end);
    slider("End volume", o.tail, 0, 100);
    auto variant = [](int n) {
      return n ? tailName(n).substr(7) : tr("Random");
    };
    I::SetNextItemWidth(160);
    if (I::BeginCombo(widget("End variant").c_str(),
                      variant(o.variant).c_str())) {
      for (int n = 0; n <= 10; n++)
        if (I::Selectable(variant(n).c_str(), n == o.variant)) {
          o.variant = n;
          change();
        }
      I::EndCombo();
    }
    if (I::TreeNode(tr("Preview endings").c_str())) {
      for (int j = 1; j <= 10; j++) {
        if ((j - 1) % 5)
          line();
        if (btn(std::to_string(j)))
          effect(tailName(j));
      }
      I::TreePop();
    }
    toggle("Lower during dispatch", prefs.reduce);
    I::EndTabItem();
  }
  if (tab("Radio Voices", 2)) {
    std::vector<S> list;
    {
      std::lock_guard lock(mutex);
      list = installed;
    }
    if (list.empty())
      text("No audio", muted);
    else {
      text("GENERAL ? Onyx", white);
      text("FIRE_TAC ? Eric / Liam", white);
      for (auto u : units) {
        I::PushID(u);
        if (btn("Preview"))
          test(S("@preview ") + u);
        line();
        rawText(u, white);
        I::PopID();
      }
    }
    I::EndTabItem();
  }
  if (tab("Diagnostics", 3)) {
    toggle("Show diagnostics", o.debug);
    if (o.debug) {
      rawText(connection(), mint);
      I::TextWrapped("BASS %s   RX %d   %d%% / IC %d%%",
                     status == Unavailable ? "ERR"
                     : active >= 0         ? "OK"
                                           : "-",
                     int(rx.load()), prefs.volume, o.voice);
      toggle("Log chat locally", o.record);
      toggle("RAW CHAT diagnostic log", o.rawChat);
      I::TextWrapped("Chat %llu | Radio %llu | Parsed %llu | Intents %llu | Queued %llu | Dropped %llu",
                     captureStats.received.load(), captureStats.headers.load(),
                     captureStats.parsed.load(), captureStats.intents.load(),
                     captureStats.handedOff.load(), captureStats.dropped.load());
      {
        std::lock_guard lock(mutex);
        rawText(captureStats.latest, white);
        rawText(captureStats.reason, muted);
      }
      if (o.record)
        text("Messages saved to LSFD_Radio_Debug.log", muted);
      if (badDictionary)
        text("Check radio JSON", red);
      static S phrase = "Metro de RA811, en escena, GSW, necesitamos una "
                        "ambulancia y presencia policial.";
      I::InputTextMultiline("##phrase", &phrase, {width() - 8, 64});
      if (btn("Test recognition"))
        test(phrase);
      line();
      if (btn("Onyx"))
        test("@onyx");
      line();
      if (btn("Compound"))
        test("Metro de RA811 en escena GSW necesitamos una ambulancia y "
             "presencia policial");
      if (btn("Start tone"))
        effect("rx_start");
      line();
      if (btn("End tone"))
        effect(tailName(o.variant ? o.variant : 1));
      if (I::TreeNode(tr("Device effects").c_str())) {
        for (auto k :
             {"power_on", "power_off", "channel_change", "volume_click",
              "button_click", "confirm", "talk_permit", "squelch"})
          if (btn(k))
            effect(k);
        I::TreePop();
      }
      S capture, result, file, error;
      {
        std::lock_guard lock(mutex);
        capture = lastCapture;
        result = report;
        file = playing;
        error = lastError;
      }
      const char *stages[] = {"Idle", "Start tone", "Voice", "End tone", "Gap"};
      I::TextWrapped("%s %d  /  %s  /  CH %d", tr("Queue").c_str(),
                     queued.load(), tr(stages[audioStage.load()]).c_str(),
                     prefs.channel + 1);
      I::TextWrapped("%s\n%s", tr("Last capture").c_str(), capture.c_str());
      I::TextWrapped("%s\n%s\n%s", tr("Last playback").c_str(), result.c_str(),
                     file.c_str());
      if (!error.empty())
        I::TextWrapped("%s %s", tr("Audio error").c_str(), error.c_str());
    }
    I::EndTabItem();
  }
  I::EndTabBar();
  I::Separator();
}
Hover movement;
P cursor;
bool hasCursor = false;
void samplePointer(ImGuiIO &io) {
  hasCursor = false;
  if (!foreground() || (!radioVisible && !safe))
    return;
  if (!safe)
    return;
  RECT rc{};
  POINT pt{};
  if (!GetClientRect(window, &rc) || !GetCursorPos(&pt) ||
      !ScreenToClient(window, &pt) || rc.right <= 0 || rc.bottom <= 0)
    return;
  cursor = {Hover::scale(float(pt.x), float(rc.right), io.DisplaySize.x),
            Hover::scale(float(pt.y), float(rc.bottom), io.DisplaySize.y)};
  hasCursor = true;
  if (safe)
    io.AddMousePosEvent(cursor.x, cursor.y);
}
Box bounds() {
  P d = I::GetIO().DisplaySize;
  float h = std::max(1.f, std::min({roundf(d.y * prefs.size * .01f), d.y - 36,
                                    3.5f * (d.x - 24)})),
        w = h * 2 / 7;
  return {roundf(6 + (d.x - w - 12) * prefs.x * .01f),
          roundf(4 + (d.y - h - 32) * prefs.y * .01f), w, h};
}
void overlay() {
  persist();
  auto &motion = hudMotion;
  static Box presented{};
  static P presentedDisplay{};
  static bool shown = false;
  if (!radioVisible) {
    movement = {};
    motion = {};
    shown = controlHeld = false;
    slide = 0;
    dragging = false;
    return;
  }
  auto b = bounds();
  auto &io = I::GetIO();
  P mouse = qa ? io.MousePos : cursor;
  bool interaction =
      (qa ? safe || SampFocus::simulatedMode > 0 : hasCursor) &&
      !(opened && I::IsWindowHovered(ImGuiHoveredFlags_AnyWindow));
  if (!interaction)
    dragging = false;
  if (!std::isfinite(io.DisplaySize.x) || !std::isfinite(io.DisplaySize.y) ||
      io.DisplaySize.x <= 24 || io.DisplaySize.y <= 36) {
    shown = false;
    presented = {};
    return;
  }
  if (qa) {
    b.y = movement.move(b, io.DisplaySize.y, mouse.x, mouse.y, interaction,
                        dragging, prefs.opt.expand, prefs.opt.collapsed,
                        io.DeltaTime, slide);
  } else {
    interaction = interaction && radioOwns && radioHeld();
    if (presentedDisplay.x != io.DisplaySize.x || presentedDisplay.y != io.DisplaySize.y) {
      shown = false;
      presented = {};
      presentedDisplay = io.DisplaySize;
    }
    const auto now = GetTickCount64();
    const double time = now * .001;
    const bool show = radioActivation.visible(radioHeld() && radioOwns);
    const bool inside = shown && HudMotion::hit(presented, io.DisplaySize.y,
                                                mouse.x, mouse.y);
    if (!interaction)
      controlHeld = dragging = false;
    else if (!I::IsMouseDown(0) && !I::IsMouseDown(1))
      controlHeld = false;

    const bool over = motion.hover(interaction, inside, mouse.x, mouse.y);
    const float position = motion.update(
        time, show, interaction && (over || controlHeld || dragging));
    shown = position > 0;
    if (!shown) {
      presented = {};
      return;
    }
    b.y = HudMotion::top(b, io.DisplaySize.y, position);
    slide = std::max(0.f, position - 1.f);
  }

  static bool previousLeft = false, previousRight = false,
              previousActive = false;
  bool heldLeft = safe ? I::IsMouseDown(0)
                       : interaction && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
  bool heldRight = safe
                       ? I::IsMouseDown(1)
                       : interaction && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
  bool left =
      safe ? I::IsMouseClicked(0) : previousActive && heldLeft && !previousLeft;
  bool right = safe ? I::IsMouseClicked(1)
                    : previousActive && heldRight && !previousRight;
  previousLeft = heldLeft;
  previousRight = heldRight;
  previousActive = interaction;
  int delta = observedWheel.exchange(0);
  int wheel = safe ? (io.MouseWheel > 0) - (io.MouseWheel < 0)
                   : (delta > 0) - (delta < 0);
  auto *dl = opened && !interaction ? I::GetBackgroundDrawList()
                                    : I::GetForegroundDrawList();
  auto pt = [&](float x, float y) { return P(b.x + b.w * x, b.y + b.h * y); };
  // Input between frames belongs to the geometry the user saw.
  const Box hitBox = qa || !presented.h ? b : presented;
  presented = b;
  float u = (mouse.x - hitBox.x) / hitBox.w, v = (mouse.y - hitBox.y) / hitBox.h;
  const Hit *hover = nullptr;
  if (interaction) {
    for (auto &h : hits)
      if (mouse.y < io.DisplaySize.y && u >= h.x && v >= h.y && u < h.x + h.w && v < h.y + h.h) {
        hover = &h;
        break;
      }
    static float initialY;
    static int initialVol;
    static bool moved;

    if (!qa && hover && (left || right))
      controlHeld = true;
    S k = hover ? hover->action : "";
    auto volume = [](int n) {
      n = std::clamp(n, 0, 100);
      if (n != prefs.volume) {
        prefs.volume = n;
        change();
      }
    };
    if (k == "power" && left) {
      dragging = true;
      initialY = mouse.y;
      initialVol = prefs.volume;
      moved = false;
    }
    if (dragging) {
      float dy = initialY - mouse.y;
      if (fabs(dy) > 3)
        moved = true;
      if (moved)
        volume(initialVol + int(dy * .65f));
      if (!heldLeft) {
        dragging = false;
        if (!moved) {
          prefs.power = !prefs.power;
          effect(prefs.power ? "power_on" : "power_off");
          change();
        }
      }
    } else if (k == "power" && wheel)
      volume(prefs.volume + wheel * 5);
    else if (prefs.power && (!qa || slide > .95f)) {
      int step = k == "channel" ? (wheel ? wheel : int(left) - int(right))
                 : left         ? int(k == "right") - int(k == "left")
                                : 0;
      if (left && !k.empty() && k != "channel")
        effect("button_click");
      if (step) {
        prefs.channel = (prefs.channel + 7 + step) % 7;
        change();
      }
      if (left && (k == "up" || k == "down"))
        volume(prefs.volume + (k == "up" ? 5 : -5));
      if (left && k.size() == 1 && k[0] >= '1' && k[0] <= '7') {
        prefs.channel = k[0] - '1';
        change();
      }
    }
  }
  if (auto tex = body.get(shell.data(), 256, false, 1024))
    dl->AddImage(tex, pt(0, 0), pt(1, 1), {0, 0}, {1, .875f});
  if (prefs.power) {
    int k = channels[prefs.channel].slot;
    float x = float(k % 4) * .25f, y = float(k / 4) * .25f;
    if (auto tex = screen.get(faces.data(), 512))
      dl->AddImage(tex, pt(74.f / 256, 562.f / 896),
                   pt(198.f / 256, 686.f / 896), {x + 2.f / 512, y + 2.f / 512},
                   {x + 126.f / 512, y + 126.f / 512});
  }
  bool receiving =
      prefs.power && active == prefs.channel && status == Playing && rx;
  if (receiving)
    dl->AddCircleFilled(pt(.69f, .515f), std::max(2.f, b.w * .022f),
                        IM_COL32(78, 255, 116, 255));
  if (prefs.power) {
    auto t = GetTickCount64();
    if (t < lightUntil || receiving)
      dl->AddRectFilled(pt(.33f, .643f), pt(.67f, .731f), 0x207afffa);
    if (t < volumeUntil || receiving) {
      S txt = t < volumeUntil ? "VOL " + std::to_string(prefs.volume) : "RX";
      float font = b.w * .091f;
      dl->AddRectFilled(pt(.325f, .639f), pt(.675f, .671f), 0xff304733);
      dl->AddText(I::GetFont(), font, pt(.34f, .641f), 0xffbaffb0, txt.c_str());
    }
  }
  if (hover && (!qa || slide > .95f)) {
    auto &h = *hover;
    dl->AddRect(pt(h.x, h.y), pt(h.x + h.w, h.y + h.h), 0x89ffffff, 3);
  }
  float angle = (prefs.volume * .01f - .5f) * 2.2f;
  dl->AddLine(pt(.834f, .493f),
              pt(.834f + .043f * sinf(angle), .493f - .012f * cosf(angle)),
              0xccececec, 1.6f);
}
} // namespace portable
