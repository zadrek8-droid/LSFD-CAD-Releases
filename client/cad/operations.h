#include "../radio/radio.h"
const S MDT = "Mobile Data Terminal", BOARD = "Station Alerting",
        VIEW = "Modern Viewer";
const C amber(1, .79, .19, 1), black(.026, .032, .035, 1);
bool stationMatch(J &call) {
  if (station.empty())
    return true;
  for (auto &u : call["units"])
    if (str(st["units"][str(u)]["station"]) == station)
      return true;
  return false;
}
void savePrefs() {
  static std::atomic_int latest{0};
  const int order = ++latest;
  std::thread([order, layout = layout, station = station, scalePct = scalePct,
               durationSec = durationSec, enabled = alerts.load(),
               audio = sound.load(), gain = volume.load(), es = spanish,
               blink = pulse, closed = closedSound.load(),
               remember = rememberWindow, again = reconnect.load()] {
    static std::mutex serial;
    std::lock_guard lock(serial);
    if (order != latest)
      return;
    auto write = [](const char *group, const char *key, S value) {
      WritePrivateProfileStringA(group, key, value.c_str(),
                                 (root + "config.ini").c_str());
    };
    write("Interface", "Language", es ? "es" : "en");
    write("Interface", "Highlight", blink ? "true" : "false");
    write("Interface", "RememberWindowPosition", remember ? "true" : "false");
    write("Interface", "RememberWindowSize", remember ? "true" : "false");
    write("Notifications", "WhenClosed", closed ? "true" : "false");
    write("Connection", "Reconnect", again ? "true" : "false");
    write("Interface", "Layout", layout);
    write("Interface", "Scale", std::to_string(scalePct));
    write("Notifications", "Duration", std::to_string(durationSec));
    write("Notifications", "Station", station);
    write("Notifications", "Enabled", enabled ? "true" : "false");
    write("Notifications", "SoundEnabled", audio ? "true" : "false");
    write("Notifications", "Volume", std::to_string(gain * .01));
  }).detach();
}
S linkState() {
  return ready && online ? "ONLINE"
                         : (retrying && connectOn ? "RECONNECTING" : "OFFLINE");
}
void preferences() {
  portable::settings();
  title("General");
  text("Language");
  line();
  if (btn("Español", spanish ? blue : slate)) {
    spanish = true;
    savePrefs();
  }
  line();
  if (btn("English", !spanish ? blue : slate)) {
    spanish = false;
    savePrefs();
  }
#ifdef CAD_GALLERY
  if (I::GetFrameCount() == 290)
    printf("English x%.0f y%.0f\n", I::GetItemRectMin().x,
           I::GetItemRectMin().y);
#endif
  I::Spacing();
  title("Interface Layout");
  for (S name : {MDT, BOARD, VIEW}) {
    if (btn(name, layout == name ? blue : slate, 235)) {
      layout = name;
      section = name == MDT ? "INCIDENT" : name == BOARD ? "Board" : "Overview";
      savePrefs();
    }
    if (width() > 350)
      line();
    text(name == MDT     ? "In-cab terminal and dispatch log"
         : name == BOARD ? "Station clock and alarm board"
                         : "Incident cards and fleet overview",
         muted);
  }
  I::SliderInt(widget("Scale").c_str(), &scalePct, 75, 135, "%d%%");
  if (I::IsItemDeactivatedAfterEdit())
    savePrefs();
  I::Separator();
  title("Audio");
  auto toggle = [](const char *key, std::atomic_bool &v) {
    bool a = v;
    if (I::Checkbox(widget(key).c_str(), &a)) {
      v = a;
      savePrefs();
    }
  };
  toggle("Sound", sound);
  line();
  toggle("Sound when closed", closedSound);
  int gain = volume;
  if (I::SliderInt(widget("Volume").c_str(), &gain, 0, 100))
    volume = gain;
  if (I::IsItemDeactivatedAfterEdit())
    savePrefs();
  I::Separator();
  title("Appearance");
  if (I::Checkbox(widget("Pulse active titles").c_str(), &pulse))
    savePrefs();
  line();
  toggle("Notifications", alerts);
  if (I::Checkbox(widget("Remember window").c_str(), &rememberWindow)) {
    rememberSize = rememberWindow;
    I::GetIO().IniFilename = rememberWindow && !qa ? ini.c_str() : nullptr;
    savePrefs();
  }
  I::SliderInt(widget("Alert seconds").c_str(), &durationSec, 2, 30);
  if (I::IsItemDeactivatedAfterEdit())
    savePrefs();
  if (st.contains("units")) {
    J stations = J::array({""});
    for (auto &[k, u] : st["units"].items())
      if (!contains(stations, str(u["station"])))
        stations.push_back(str(u["station"]));
    if (combo("Station filter", station, stations))
      savePrefs();
    text("None = all stations. Applies to alerts and the station board.",
         muted);
  }
  I::Separator();
  title("Connection");
  text(linkState(), online && ready ? mint : red);
  line();
  toggle("Auto reconnect", reconnect);
}
void wrap(S s, C c = white, ImFont *f = nullptr) {
  if (f)
    I::PushFont(f);
  I::PushTextWrapPos(0);
  rawText(s, c);
  I::PopTextWrapPos();
  if (f)
    I::PopFont();
}
S timerText(J &i) {
  if (!i.contains("dispatch"))
    return tr("PENDING");
  return ready && online ? elapsed(i["dispatch"], now() + skew) : tr("OFFLINE");
}
S dispatchTime(J &i) {
  return i.contains("dispatch") ? stamp(i["dispatch"]).substr(11)
                                : tr("Pending");
}
void showMessages(J &i, bool extra) {
  int count = 0;
  for (auto &m : i["messages"]) {
    bool additional = m["kind"] == "update" || m["kind"] == "additional";
    if (additional)
      bulletin(i, m);
    else if (!extra) {
      wrap(stamp(m["time"]) + "   /   " + tr("DISPATCH"), mint);
      wrap(str(m["text"]));
    }
    count++;
  }
  if (!count && !extra)
    text("No messages", muted);
}
void summary(J &i, bool terminal) {
  if (terminal) {
    I::PushStyleColor(ImGuiCol_Text, C(.68, .75, .84, 1));
    I::TextUnformatted((tr("DISPATCH") + "    " + dispatchTime(i) + "       P" +
                        str(i["priority"]) + "       " + tr(str(i["state"])))
                           .c_str());
    I::PopStyleColor();
    I::Separator();
    headline(i, mono, false, true);
    S units;
    for (auto &u : i["units"])
      units += str(u) + "   ";
    wrap(units, C(1, .89, .27, 1), mono);
    I::Spacing();
    wrap(str(i["address"]), white, mono);
    if (!i.value("cross", "").empty())
      wrap("X: " + i.value("cross", ""), white, mono);
    I::Separator();
    wrap(str(i["notes"]));
    showMessages(i, true);
    I::Separator();
    wrap(tr("ELAPSED") + "   " + timerText(i) + "      /      " + tr("STATUS") +
             "   " + tr(str(i["state"])),
         muted);
  } else {
    wrap("P" + str(i["priority"]) + "     /     " + tr(str(i["state"])) +
             "     /     " + dispatchTime(i) + "     /     " + tr("ELAPSED") +
             "   " + timerText(i),
         mint);
    headline(i, bold);
    wrap(str(i["address"]), white, big);
    wrap(i.value("cross", "") + "   " + str(i["area"]), muted);
    I::Separator();
    wrap(tr("ASSIGNED") + "    " + join(i["units"]), mint, bold);
    wrap(str(i["notes"]));
    showMessages(i, true);
  }
}
void board(J *call) {
  I::BeginChild("institution", {0, 0}, ImGuiChildFlags_Borders);
  badge(call ? 96 : 144);
  line();
  I::BeginGroup();
  wrap("LOS SANTOS FIRE DEPARTMENT", white, big);
  std::set<S> sites;
  for (auto &[k, u] : st["units"].items())
    sites.insert(str(u["station"]));
  S shown = station.empty() && sites.size() == 1 ? *sites.begin() : station;
  wrap((shown.empty() ? tr("ALL STATIONS") : tr("FIRE STATION") + " " + shown) +
           "     /     " + stamp(now() + skew).substr(0, 10),
       muted);
  I::EndGroup();
  I::Separator();
  if (!call) {
    wrap(stamp(now() + skew).substr(11), white, display);
    wrap(tr(ready && online ? "SYSTEM ONLINE    /    NO ACTIVE INCIDENTS"
                            : "OFFLINE    /    STATUS UNKNOWN"),
         ready && online ? mint : red, big);
    if (ready && online) {
      label("AVAILABLE APPARATUS");
      S list;
      for (auto &[k, u] : st["units"].items())
        if (available(k) && (station.empty() || station == str(u["station"])))
          list += k + "    ";
      wrap(list.empty() ? tr("None") : list, white, big);
    }
  } else {
    auto &i = *call;
    float fade =
        std::clamp(1.f - float(highlight - now() - 9780) / 220.f, .74f, 1.f);
    I::PushStyleVar(ImGuiStyleVar_Alpha, fade);
    headline(i, width() > 700 ? display : big);
    I::PopStyleVar();
    wrap(str(i["address"]), white, display);
    wrap(i.value("cross", "") + "   " + str(i["area"]), muted);
    I::Separator();
    I::Columns(2, "clock", false);
    label("UNITS DISPATCHED");
    wrap(join(i["units"]), mint, big);
    I::NextColumn();
    label(tr("DISPATCH") + "  " + dispatchTime(i) + "   /   " + tr("ELAPSED"));
    wrap(timerText(i), amber, big);
    I::Columns(1);
    wrap(str(i["notes"]));
    showMessages(i, true);
  }
  I::EndChild();
}
void operations() {
  bool term = layout == MDT, wall = layout == BOARD;
  if (!ready || !online)
    wrap(tr("OFFLINE   /   Cached data may be outdated"), red);
  if (!err.empty())
    wrap(localizedError(err), red);
  if (term) {
    I::PushFont(mono);
    I::PushStyleVar(ImGuiStyleVar_ChildRounding, 0);
    I::PushStyleVar(ImGuiStyleVar_FrameRounding, 0);
    I::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
    I::PushStyleColor(ImGuiCol_ChildBg, black);
  }
  std::vector<S> nav = term   ? std::vector<S>{"INCIDENT", "MESSAGES", "MAP",
                                               "UNIT STATUS", "SETTINGS"}
                       : wall ? std::vector<S>{"Board", "Map", "Settings"}
                              : std::vector<S>{"Overview", "Active Incidents",
                                               "Map",      "Apparatus Status",
                                               "Messages", "Settings"};
  if (std::find(nav.begin(), nav.end(), section) == nav.end())
    section = nav.front();
  bool rail = !term && !wall && width() > 760;
  if (rail)
    I::BeginChild("rail", {185, 0});
  for (auto &k : nav) {
    if (!rail && I::GetCursorPosX() > 20 &&
        width() < I::CalcTextSize(tr(k).c_str()).x + 30)
      I::NewLine();
    if (term) {
      C tint = k == "INCIDENT"   ? C(1, .36, .19, 1)
               : k == "MESSAGES" ? C(.56, .84, .34, 1)
               : k == "SETTINGS" ? C(.78, .81, .86, 1)
                                 : C(1, .81, .27, 1);
      I::PushStyleColor(ImGuiCol_Text, black);
      I::PushStyleColor(ImGuiCol_ButtonHovered, C(1, .96, .72, 1));
      I::PushStyleColor(ImGuiCol_ButtonActive, C(.74, .85, .98, 1));
      I::PushStyleVar(ImGuiStyleVar_FramePadding, {14, 11});
      if (btn(k, section == k ? white : tint))
        section = k;
      I::PopStyleVar();
      I::PopStyleColor(3);
    } else if (btn(k, k == section ? blue : slate, rail ? -1 : 0))
      section = k;
    if (!rail)
      line();
  }
  if (rail) {
    I::EndChild();
    line();
  } else
    I::NewLine();
  I::PushID(section.c_str());
  I::BeginChild("workspace", {0, 0}, ImGuiChildFlags_Borders,
                section == "Settings" || section == "SETTINGS"
                    ? ImGuiWindowFlags_HorizontalScrollbar
                    : 0);
  if (section == "Settings" || section == "SETTINGS")
    settings();
  else if (st.contains("units")) {
    std::vector<S> ids;
    for (auto &[k, i] : st["calls"].items())
      if (!i.contains("end") && (!wall || stationMatch(i)))
        ids.push_back(k);
    std::reverse(ids.begin(), ids.end());
    auto it = std::find(ids.begin(), ids.end(), detail);
    int index = it == ids.end() ? 0 : int(it - ids.begin()),
        count = int(ids.size());
    if (count) {
      if (btn("< Previous"))
        index = (index + count - 1) % count;
      line();
      text(std::to_string(index + 1) + " / " + std::to_string(count), muted);
      line();
      if (btn("Next >"))
        index = (index + 1) % count;
      line();
      detail = ids[index];
      auto &i = st["calls"][detail];
      if (width() < I::CalcTextSize(tr("Copy information").c_str()).x + 30)
        I::NewLine();
      if (btn("Copy information")) {
        S s = numberOf(detail) + " / " + tr(str(i["type"])) + " / " + dispatchTime(i) +
              " / " + str(i["address"]) + " " + i.value("cross", "") + " / " +
              join(i["units"]) + " / " + str(i["notes"]);
        for (auto &m : i["messages"])
          s += "\n" + str(m["text"]);
        copy(s);
      }
      line();
      if (btn("Enviar a radio", blue)) {
        J names = J::array();
        for (auto &id : i["units"])
          if (st["units"].contains(str(id)))
            names.push_back(st["units"][str(id)]["name"]);
        S body = str(st["templates"]["initial"]);
        for (auto [key, value] : std::map<S, S>{
                 {"{units}", join(names)},
                 {"{additional_units}", join(names)},
                 {"{address}", str(i["address"])},
                 {"{incident_type_es}", str(st["types"][str(i["type"])]["es"])}}) {
          size_t at = 0;
          while ((at = body.find(key, at)) != S::npos) {
            body.replace(at, key.size(), value);
            at += value.size();
          }
        }
        S command = st["types"][str(i["type"])]["cat"] == "EMS" ? "/r2 " : "/r ";
        flash(sendSampChat(command + body) ? "Enviado al chat de SA-MP"
                                           : "No se pudo enviar: chat ocupado o SA-MP no disponible");
      }
      if (i["point"].is_array() && section != "MAP" && section != "Map") {
        line();
        if (width() < I::CalcTextSize(tr("Center map").c_str()).x + 30)
          I::NewLine();
        if (btn("Center map##nav")) {
          centerPoint(i["point"]);
          section = term ? "MAP" : "Map";
        }
      }
    }
    J *call = count ? &st["calls"][detail] : nullptr;
    if (section == "Map" || section == "MAP")
      mapView(std::max(200.f, I::GetContentRegionAvail().y - 48));
    else if (section == "UNIT STATUS" || section == "Apparatus Status") {
      unitBoard(false);
      label("PERSONNEL");
      for (auto &x : st["people"])
        wrap(str(x["unit"]) + "   " + tr(str(x["rank"])) + "   " +
             str(x["name"]));
    } else if (wall) {
      if (count && width() > 145)
        line();
      if (btn(maximized ? "Floating" : "Maximize"))
        maximized = !maximized;
      board(call);
    } else if (section == "Messages" || section == "MESSAGES") {
      if (call) {
        showMessages(*call, false);
        if (!term)
          for (auto &k : ids)
            if (k != detail) {
              label(numberOf(k) + " / " + str(st["calls"][k]["address"]));
              showMessages(st["calls"][k], false);
            }
      } else
        text("No active messages", muted);
    } else if (term) {
      I::Separator();
      if (call)
        summary(*call, true);
      else
        wrap(tr(ready ? "NO ACTIVE INCIDENTS" : "WAITING FOR SERVER"), amber,
             big);
      I::Separator();
      text(ready && online ? "COM OK     /     LSFD" : "COM LOST",
           ready && online ? mint : red);
      if (I::GetScrollMaxY() > 0) {
        if (btn("Scroll up"))
          I::SetScrollY(I::GetScrollY() - 150);
        line();
        if (btn("Scroll down"))
          I::SetScrollY(I::GetScrollY() + 150);
      }
    } else {
      if (section == "Overview") {
        int n = 0;
        for (auto &[k, u] : st["units"].items())
          n += available(k);
        wrap(tr("ACTIVE INCIDENTS") + " (" + std::to_string(count) +
                 ")      /      " + tr("AVAILABLE") + " (" + std::to_string(n) +
                 ")",
             white, bold);
      } else {
        static S kind, priority;
        auto types = keys(st["types"]);
        types.push_back("");
        combo("Type", kind, types);
        combo("Priority", priority, J::array({"", "1", "2", "3"}));
        for (auto &k : ids) {
          auto &i = st["calls"][k];
          if ((kind.empty() || kind == str(i["type"])) &&
              (priority.empty() || priority == str(i["priority"]))) {
            if (headline(i, bold, true)) {
              detail = k;
              call = &i;
            }
            wrap("P" + str(i["priority"]) + "   " + str(i["address"]) +
                     "    /    " + join(i["units"]) + "    /    " +
                     timerText(i),
                 muted);
            I::Separator();
          }
        }
      }
      I::Separator();
      if (call) {
        I::PushStyleColor(ImGuiCol_ChildBg, navy);
        I::BeginChild("incident card", {0, 0},
                      ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders);
        summary(*call, false);
        I::EndChild();
        I::PopStyleColor();
      } else
        text("No active incidents", muted);
      if (section == "Overview") {
        label("APPARATUS   /   STATUS");
        unitBoard(true);
      }
    }
  } else
    text("Waiting for dispatch server");
  I::EndChild();
  I::PopID();
  if (term) {
    I::PopStyleColor();
    I::PopStyleVar(3);
    I::PopFont();
  }
}
#ifdef CAD_GALLERY
#include "../tests/gallery.h"
#endif
