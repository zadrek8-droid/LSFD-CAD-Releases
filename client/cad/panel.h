#include "../network/network.h"
#include "dispatch_radio.h"
#include <misc/cpp/imgui_stdlib.h>
#include <set>
using P = ImVec2;
using C = ImVec4;
C navy(.044, .083, .133, 1), slate(.079, .137, .204, 1), blue(.13, .39, .66, 1),
    muted(.57, .69, .8, 1), mint(.33, .87, .71, 1), red(1, .48, .45, 1),
    white(.92, .96, 1, 1);
J st, audit, form, selected = J::array();
S numberOf(S id){
 if(st.contains("calls") && st["calls"].contains(id))return st["calls"][id].value("display",id.rfind("LS-",0)==0?"INC#"+id.substr(3):id);
 return id;
}
S role = "Normal", identity = "Observer", toast, detail, page = "Overview",
  mode, ini, pin, person, unit = "E11", msg, lastMsg, err, manual,
  templateId = "initial", card = "Structure Fire", search;
long long expires, skew;
int editRev;
bool ready, auth, rememberSize;
ImFont *bold, *big;
ImFont *mono, *display;
bool previewing = false, maximized = false;
int durationSec = 6, scalePct = 100;
S layout, section = "Overview", station;
long long highlight = 0;
bool stationMatch(J &call);
void readAsset(std::vector<unsigned char> &, S, int);
extern std::vector<unsigned char> packed, overviewData;
void loadBrand();
S str(const J &v) {
  return v.is_string() ? v.get<S>() : v.is_null() ? "" : v.dump();
}
S &ref(J &v) {
  if (!v.is_string())
    v = "";
  return v.get_ref<S &>();
}
float width() { return I::GetContentRegionAvail().x; }
void line() { I::SameLine(); }
#include "local.h"
void rawText(const S &s, C c = white) { I::TextColored(c, "%s", s.c_str()); }
void text(S s, C c = white) { rawText(tr(s), c); }
void title(S s) {
  I::PushFont(bold);
  text(s);
  I::PopFont();
}
void label(S s) {
  I::Spacing();
  text(s, muted);
}
bool btn(S s, C c = slate, float w = 0) {
  I::PushStyleColor(ImGuiCol_Button, c);
  bool b = I::Button(widget(s).c_str(), {w, 0});
  I::PopStyleColor();
  return b;
}
void flash(S s) {
  toast = s;
  expires = now() + durationSec * 1000;
}
bool admin() { return ready && online && role == "Dispatcher"; }
void input(S name, S &v, int flags = 0) {
  I::SetNextItemWidth(std::max(90.f, width() - 188));
  I::InputText(widget(name).c_str(), &v, flags);
}
void copy(S s) {
  I::SetClipboardText(s.c_str());
  flash(tr("Copied to clipboard"));
}
S stamp(long long t) {
  if (!t)
    return "—";
  time_t ts = t / 1000;
  char b[32];
  strftime(b, 32, "%Y-%m-%d %H:%M:%S", localtime(&ts));
  return b;
}
S elapsed(long long a, long long b) {
  if (!a || !b || b < a)
    return "—";
  int n = (b - a) / 1000;
  char buf[48];
  snprintf(buf, 48, "%02d:%02d:%02d", n / 3600, n / 60 % 60, n % 60);
  return buf;
}
S join(const J &arr) {
  S s;
  for (auto &k : arr) {
    if (!s.empty())
      s += ", ";
    s += str(k);
  }
  return s;
}
bool contains(const J &a, S k) {
  return std::find(a.begin(), a.end(), J(k)) != a.end();
}
J keys(const J &o) {
  J a = J::array();
  for (auto &[k, v] : o.items())
    a.push_back(k);
  return a;
}
bool combo(S name, S &v, const J &list) {
  if (name == "Incident Type" || name == "Filter type" || name == "Type")
    return typeCombo(name, v, list);
  auto show = [&](S k) {
    return k.empty()                                        ? tr("None")
           : (name == "Street list" || name == "Area list") ? k
                                                            : tr(k);
  };
  bool changed = false;
  I::SetNextItemWidth(std::max(95.f, width() - 165));
  if (I::BeginCombo(widget(name).c_str(), show(v).c_str())) {
    for (auto &x : list) {
      S k = str(x);
      if (I::Selectable((show(k) + "###" + k).c_str(), k == v)) {
        v = k;
        changed = true;
      }
    }
    I::EndCombo();
  }
  return changed;
}
namespace portable {
void prepare();
}
void prepare() {
  rememberSize = flag("Interface", "RememberWindowSize");
  ini = root + "layout.ini";
  languages();
  cadlog::event(cadlog::Level::Info,"CAD","Language and interface preferences initialized");
  try {
    initNet();
    cadlog::event(cadlog::Level::Info,"MFC","WebSocket and health-check workers started");
  } catch (const std::exception &) {
    cadlog::event(cadlog::Level::Error,"MFC","Network initialization failed; local CAD startup continues");
  }
  manual = nick;
  layout = cfg("Interface", "Layout", "Modern Viewer");
  station = cfg("Notifications", "Station");
  scalePct =
      std::clamp(atoi(cfg("Interface", "Scale", "100").c_str()), 75, 135);
  durationSec =
      std::clamp(atoi(cfg("Notifications", "Duration", "6").c_str()), 2, 30);
  readAsset(packed, "radar.dxt", 144 * 131072);
  readAsset(overviewData, "overview.raw", 4194304);
  loadBrand();
  cadlog::event(packed.empty() || overviewData.empty() ? cadlog::Level::Warning : cadlog::Level::Info,
      "GPS",S("Radar and overview ")+(packed.empty() || overviewData.empty() ? "incomplete" : "loaded"));
  portable::prepare();
  cadlog::event(cadlog::Level::Info,"Radio","Portable radio initialization returned");
  cadlog::event(cadlog::Level::Info,"IRI",iriEnabled ? "Integration enabled" : "Integration disabled");
  cadlog::event(cadlog::Level::Info,"Apparatus","Local apparatus render setup deferred until the first game frame");
}
void setup() {
  auto &io = I::GetIO();
  io.IniFilename = qa || !rememberWindow ? nullptr : ini.c_str();
  static const ImWchar ranges[] = {0x20, 0xff, 0x2000, 0x2027, 0};
  auto font = [&](const char *file, float size) {
    auto f = io.Fonts->AddFontFromFileTTF(file, size, nullptr, ranges);
    return f ? f : io.Fonts->AddFontDefault();
  };
  font("C:/Windows/Fonts/segoeui.ttf", 17);
  bold = font("C:/Windows/Fonts/segoeuib.ttf", 18);
  big = font("C:/Windows/Fonts/segoeuib.ttf", 26);
  mono = font("C:/Windows/Fonts/consolab.ttf", 22);
  display = font("C:/Windows/Fonts/segoeuib.ttf", 40);
  auto &s = I::GetStyle();
  s.WindowRounding = 9;
  s.WindowPadding = {14, 12};
  s.ChildRounding = 6;
  s.FrameRounding = 4;
  s.FramePadding = {10, 6};
  s.ItemSpacing = {8, 7};
  s.CellPadding = {7, 6};
  s.ScrollbarSize = 10;
  auto *c = s.Colors;
  c[ImGuiCol_WindowBg] = navy;
  c[ImGuiCol_ChildBg] = slate;
  c[ImGuiCol_PopupBg] = slate;
  c[ImGuiCol_Text] = white;
  c[ImGuiCol_Border] = {.21, .32, .44, .66};
  c[ImGuiCol_FrameBg] = {.12, .2, .29, 1};
  c[ImGuiCol_Button] = blue;
  c[ImGuiCol_ButtonHovered] = C(.16, .43, .72, 1);
  c[ImGuiCol_ButtonActive] = C(.08, .26, .46, 1);
  s.DisabledAlpha = .45f;
  c[ImGuiCol_Header] = blue;
  c[ImGuiCol_HeaderHovered] = {.14, .3, .45, 1};
  c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = {.07, .17, .29, 1};
  c[ImGuiCol_TableHeaderBg] = slate;
  c[ImGuiCol_TableRowBgAlt] = {.17, .28, .39, .23};
}
J sarpStatus;
void waterfxReceive(const S&,const J&);
void apparatusReceive(const S&,const J&);
void mdtReceive(const S &op, const J &message);
void mdtDispatch(const J &call, bool hasCadAlert);
S serverVersion;
bool serverSarpDiagnostics;
void receive() {
  std::deque<J> q;
  {
    std::lock_guard lock(gate);
    q.swap(incoming);
  }
  for (auto &m : q) {
    S op = m.at("event");
    auto &p = m["payload"];
    waterfxReceive(op,m);
    if(op.rfind("waterfx.",0)==0) continue;
    apparatusReceive(op,m);
    if(op.rfind("apparatus.",0)==0) continue;
    mdtReceive(op, m);
    if (op == "lost" || op == "connected") {
      sarpStatus = nullptr;
      telemetrySupported = false;
      serverVersion.clear();
      serverSarpDiagnostics = false;
      ready = false;
      role = "Normal";
      previewing = false;
      mode.clear();
      audit.clear();
      auth = false;
      pin.clear();
      if (alerts)
        flash(tr(op == "lost" ? "Connection Lost" : "Connection Restored"));
      continue;
    }
    int r = m.at("revision");
    skew = m.at("timestamp").get<long long>() - now();
    if (op == "snapshot") {
      st = std::move(p);
      revision = r;
      ready = true;
      mode.clear();
      err.clear();
      if (qa)
        printf("snapshot %d units=%u\n", r, (unsigned)st.at("units").size());
    } else if (op == "session") {
      role = p.at("role");
      serverVersion = p.value("version", S{});
      telemetrySupported = p.value("clientTelemetry", false);
      serverSarpDiagnostics = p.value("sarpDiagnostics", false);
      if (role != "Dispatcher") sarpStatus = nullptr;
      identity = p.at("name");
      if (role == "Dispatcher") {
        auth = false;
        previewing = false;
        err.clear();
      } else {
        mode.clear();
        audit.clear();
      }
    } else if (op == "sarpStatus" && role == "Dispatcher") {
      sarpStatus = p;
    } else if (op == "error") {
      err = p.at("message");
      flash(localizedError(err));
    } else if (op == "audit")
      audit = p;
    else if (op == "delta" && r > revision) {
      if (r != revision + 1) {
        recordDiagnostic(Diagnostic::Sync);
        ready = false;
        sendOp("resync");
        continue;
      }
      bool newMessage = false;
      for (auto &d : p.at("changes")) {
        if (d.at(0) == "calls" && d.at(2).contains("messages") &&
            st["calls"].contains(str(d.at(1))))
          newMessage = d.at(2)["messages"].size() >
                       st["calls"][str(d.at(1))]["messages"].size();
        S t = d.at(0);
        if (d.at(1).is_null())
          st[t] = d.at(2);
        else
          st[t][str(d.at(1))] = d.at(2);
      }
      revision = r;
      auto &n = p.at("notice");
      S id = n.at("call"), s = n.at("event");
      if (st["calls"].contains(id)) {
        auto &i = st["calls"][id];
        if (newMessage && s == "Incident Updated" && !i["messages"].empty() &&
            i["messages"].back()["kind"] == "update")
          s = tr("ADDITIONAL INFORMATION") + "\n" +
              str(i["messages"].back()["text"]);
        if (s == "New Incident" || s == "Apparatus Assigned" ||
            s == "Additional Resources Requested")
          mdtDispatch(i, stationMatch(i) && sound && (opened || closedSound) &&
                      st["types"][str(i["type"])].value("alert",false) &&
                      ((s == "New Incident" && i.contains("dispatch")) || s == "Apparatus Assigned"));
        if (!stationMatch(i))
          continue;
        if (s == "New Incident" || s == "Apparatus Assigned") {
          highlight = now() + 10000;
          if (layout == "Station Alerting" && (!admin() || previewing)) {
            detail = id;
            section = "Board";
          }
        }
        s = numberOf(id)+"  "+tr(s) + "\n" + tr(str(i["type"])) + "   /   P" +
            str(i["priority"]) + "\n" + str(i["address"]) + "\n" +
            join(i["units"]);
        if (!st["types"][str(i["type"])]["alert"].get<bool>())
          continue;
      }
      if (sound && (opened || closedSound) && !id.empty()) {
        S e = n.at("event");
        std::lock_guard lock(gate);
        if ((e == "New Incident" && st["calls"].contains(id) &&
             st["calls"][id].contains("dispatch")) ||
            e == "Apparatus Assigned") {
          if (sounds.size() < 32)
            sounds.insert(std::find_if(sounds.begin(), sounds.end(),
                                      [](const S &effect) { return effect != "dispatch"; }), "dispatch");
          else
            recordDiagnostic(Diagnostic::AudioQueue);
        } else if ((e == "Additional Resources Requested" ||
                    (e == "Incident Updated" && newMessage)) &&
                   sounds.empty())
          sounds.push_back(e == "Additional Resources Requested"
                               ? "additional_resources"
                               : "message");
      }
      if (alerts) {
        flash(tr(s));
        if (qa && !opened)
          printf("closed notification revision=%d\n", revision.load());
      }
    } else if (op == "clock" && r != revision)
      sendOp("resync");
  }
}
C color(S code) {
  auto h = str(st["statuses"][code][1]);
  auto n = strtoul(h.c_str(), 0, 16);
  return {float(n >> 16) / 255, float(n >> 8 & 255) / 255, float(n & 255) / 255,
          1};
}
bool available(S k) {
  auto &u = st["units"][k];
  return u["incident"] == "" && (u["status"] == "QTR" || u["status"] == "AVI");
}
void view(S k) {
  detail = k;
  mode.clear();
  page = st["calls"][k].contains("end") ? "History" : "Incidents";
}
#include "../rendering/radar.h"
bool table(S id, std::initializer_list<const char *> headers) {
  if (!I::BeginTable(id.c_str(), headers.size(),
                     ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                         ImGuiTableFlags_SizingStretchSame))
    return false;
  for (auto k : headers)
    I::TableSetupColumn(tr(k).c_str());
  I::TableHeadersRow();
  return true;
}
void cell(S s, C c = white) {
  I::TableNextColumn();
  text(s, c);
  if (I::IsItemHovered())
    I::SetTooltip("%s", s.c_str());
}
void begin(S key, J data = J::object()) {
  mode = key;
  form = data;
  editRev = revision;
  err.clear();
  selected = J::array();
  lastMsg = "";
}
void commit(S op, J p) {
  sendOp(op, p, editRev);
  mode.clear();
}
void unitBoard(bool small) {
  if (small) {
    if (!table("fleet", {"UNIT", "STATUS", "CALL", "CREW"}))
      return;
  } else if (!table("fleet", {"UNIT", "TYPE", "STATION", "STATUS", "CREW",
                              "INCIDENT", "UPDATED"}))
    return;
  for (auto &[k, u] : st["units"].items()) {
    int count = 0;
    for (auto &x : st["people"])
      if (x["unit"] == k)
        count++;
    S crew = std::to_string(count) + " / " + str(u["capacity"]),
      status = u["status"];
    I::TableNextColumn();
    if (I::Selectable(k.c_str(), k == unit && !small,
                      ImGuiSelectableFlags_SpanAllColumns)) {
      unit = k;
      page = "Apparatus";
      mode.clear();
    }
    if (!small) {
      cell(str(u["type"]));
      cell(str(u["station"]));
    }
    I::TableNextColumn();
    I::PushID(k.c_str());
    S statusLabel = tr(str(st["statuses"][status][0]));
    if (admin() && !previewing) {
      if (I::SmallButton((status + "###status").c_str()))
        I::OpenPopup("unit_status");
    } else
      text(status, color(status));
    if (I::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_NoSharedDelay))
      I::SetTooltip("%s", statusLabel.c_str());
    if (I::BeginPopup("unit_status")) {
      if (admin() && !previewing)
        for (auto &[code, entry] : st["statuses"].items())
          if (I::Selectable((tr(str(entry[0])) + "###" + code).c_str(), code == status) &&
              code != status)
            sendOp("status", {{"id", k}, {"status", code}});
      I::EndPopup();
    }
    I::PopID();
    if (!small)
      cell(crew);
    cell(numberOf(str(u["incident"])));
    if (small)
      cell(crew);
    else
      cell(stamp(u["time"]).substr(u["time"] == 0 ? 0 : 11));
  }
  I::EndTable();
}
#include "marker.h"
void overview() {
  int active = 0, free = 0, assigned = 0, out = 0;
  for (auto &i : st["calls"])
    if (!i.contains("end"))
      active++;
  for (auto &[k, u] : st["units"].items()) {
    free += available(k);
    assigned += u["incident"] != "";
    out += u["status"] == "OOS";
  }
  float w = (width() - 24) / 4;
  auto stat = [&](S s, int n, C c) {
    I::BeginChild(s.c_str(), {w, 76}, ImGuiChildFlags_AlwaysUseWindowPadding);
    text(s, muted);
    I::PushFont(big);
    text(std::to_string(n), c);
    I::PopFont();
    I::EndChild();
  };
  stat("ACTIVE CALLS", active, white);
  line();
  stat("AVAILABLE", free, mint);
  line();
  stat("ASSIGNED", assigned, {.39, .72, 1, 1});
  line();
  stat("OUT OF SERVICE", out, red);
  float half = (width() - 14) * .51f;
  I::BeginGroup();
  I::BeginChild("map", {half, 325}, ImGuiChildFlags_Borders);
  title("Los Santos   /   Incident map");
  mapView(185);
  if (admin() && chosen.is_array() &&
      btn(tr("+ Incident here") + "   " + str(chosen), blue)) {
    page = "Incidents";
    detail.clear();
    selected = J::array();
    begin("create", {{"type", "Structure Fire"},
                     {"priority", st["types"]["Structure Fire"]["priority"]},
                     {"point", chosen},
                     {"notes", ""},
                     {"area", "Los Santos"},
                     {"address", ""}});
  }
  I::EndChild();
  I::EndGroup();
  line();
  I::BeginChild("units", {0, 325}, ImGuiChildFlags_Borders);
  title("Fire Station 11");
  unitBoard(true);
  I::EndChild();
  label("RECENT ACTIVITY");
  int n = 0;
  auto &calls = st["calls"];
  for (auto it = calls.rbegin(); it != calls.rend() && n < 6; ++it, ++n) {
    auto &i = it.value();
    if (!i.contains("end")) {
      if (headline(i, bold, true))
        view(it.key());
      rawText(str(i["address"]), muted);
      continue;
    }
    if (I::Selectable((numberOf(it.key()) + "    " + tr(str(i["type"])) + "   /   " +
                       str(i["address"]) + "   " +
                       tr(str(i["timeline"].back()["action"])))
                          .c_str()))
      view(it.key());
  }
  if (!n)
    text("No incidents recorded", muted);
}
void selectUnits() {
  for (auto &[k, g] : st["groups"].items()) {
    bool ok = true;
    S desc;
    for (auto &x : g) {
      S id = x;
      if (!available(id))
        ok = false;
      desc += id + " " + str(st["units"][id]["status"]) + "    ";
    }
    if (btn("+ " + k)) {
      for (auto &x : g)
        if (available(str(x)) && !contains(selected, str(x)))
          selected.push_back(x);
    }
    line();
    text(desc + (ok ? "" : tr("Incomplete")), ok ? mint : red);
  }
  int n = 0;
  for (auto &[k, u] : st["units"].items()) {
    if (n++ % 4)
      line();
    bool on = contains(selected, k);
    I::BeginDisabled(!available(k));
    if (btn(k + "  " + str(u["status"]), on ? blue : slate, 114)) {
      if (on)
        selected.erase(std::find(selected.begin(), selected.end(), J(k)));
      else
        selected.push_back(k);
    }
    I::EndDisabled();
  }
}
S preview(S kind, J &i) {
  J a = selected, names = J::array();
  if (st["grouped"] == true)
    for (S k : {"TF11", "LF11"}) {
      auto &g = st["groups"][k];
      bool all = true;
      for (auto &x : g)
        all &= contains(a, str(x));
      if (all) {
        names.push_back(k == "TF11" ? "Task Force 11" : "Light Force 11");
        for (auto &x : g)
          a.erase(std::find(a.begin(), a.end(), x));
      }
    }
  for (auto &x : a)
    names.push_back(st["units"][str(x)]["name"]);
  S s = st["templates"][kind];
  for (auto [key, value] : std::map<S, S>{
           {"{units}", join(names)},
           {"{additional_units}", join(names)},
           {"{address}", str(i["address"]) + (str(i["area"]).empty() ? "" : ", " + str(i["area"]))},
           {"{incident_type_es}", str(st["types"][str(i["type"])]["es"])}}) {
    size_t at = 0;
    while ((at = s.find(key, at)) != S::npos) {
      s.replace(at, key.size(), value);
      at += value.size();
    }
  }
  return s;
}
void message(S s, const S &type = "", bool sendable = false, const S &compact = "") {
  if (sendable)
    s = dispatch_radio::oneLine(s);
  static S selectedChannel, previousContext, dispatchDraft;
  static dispatch_radio::SendWindow sendWindow;
  S fire = dispatch_radio::command(cfg("DispatchRadio", "FireCommand", "r"));
  S ems = dispatch_radio::command(cfg("DispatchRadio", "EMSCommand", "r2"));
  S category = sendable ? str(st["types"][type]["cat"]) : "";
  S configured = type.empty() ? "" : cfg("DispatchIncidentTypes", type.c_str());
  S defaults = dispatch_radio::classify(category, configured, fire, ems);
  S context = detail + "|" + type + "|" + s;
  if (sendable && context != previousContext) {
    previousContext = context;
    selectedChannel = defaults;
    dispatchDraft = s;
    char encoded[128];
    if (!compact.empty() && !encodeSampChat(defaults + " " + s, encoded))
      dispatchDraft = dispatch_radio::oneLine(compact);
  }
  if (!sendable && lastMsg != s)
    msg = lastMsg = s;
  S &draft = sendable ? dispatchDraft : msg;
  I::PushID((sendable ? context : s).c_str());
  I::SetNextItemWidth(std::max(160.f, width() - 132));
  if (sendable)
    I::InputText("##message", &draft);
  else
    I::InputTextMultiline("##message", &draft, {std::max(160.f, width() - 132), 64});
  line();
  I::BeginGroup();
  if (btn("Copy", blue, 112))
    copy(draft);
  if (btn("Reset", slate, 112))
    draft = s;
  I::EndGroup();
  if (sendable && admin() && !previewing) {
    if (I::BeginCombo(widget("Radio channel").c_str(),
                      (selectedChannel.empty() ? tr("Select channel") : selectedChannel).c_str())) {
      for (const auto &command : std::set<S>{fire, ems})
        if (!command.empty() && I::Selectable(command.c_str(), command == selectedChannel))
          selectedChannel = command;
      I::EndCombo();
    }
    const auto line = dispatch_radio::oneLine(draft);
    S outgoing = selectedChannel + " " + line;
    char encoded[128];
    const bool fits = encodeSampChat(outgoing, encoded);
    if (!fits)
      text(tr("Dispatch unavailable or message exceeds chat limit"), red);
    bool blocked = selectedChannel.empty() || line.empty() || !fits ||
                   !sendWindow.permits(outgoing, now());
    I::BeginDisabled(blocked);
    if (btn("Send", blue) && admin()) {
      if (sendSampChat(outgoing)) {
        sendWindow.sent(outgoing, now());
        flash(tr("Dispatch submitted"));
      } else
        flash(tr("Dispatch unavailable or message exceeds chat limit"));
    }
    I::EndDisabled();
  }
  I::PopID();
}
void locationInput(const char *name, S &value, const J &catalog) {
  I::PushID(name);
  input(name, value);
  if (I::BeginCombo("##catalog", tr("Select").c_str())) {
    S query = value;
    for (char &ch : query)
      if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    for (const auto &entry : catalog) {
      S candidate = str(entry), lower = candidate;
      for (char &ch : lower)
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
      if ((query.empty() || value == "Los Santos" || lower.find(query) != S::npos) &&
          I::Selectable(candidate.c_str(), value == candidate))
        value = candidate;
    }
    I::EndCombo();
  }
  I::PopID();
}
void incidentEditor() {
  bool fresh = mode == "create";
  title(fresh ? "New Incident" : "Edit Incident");
  if (combo("Incident Type", ref(form["type"]), keys(st["types"])))
    form["priority"] = st["types"][str(form["type"])]["priority"];
  if (fresh)
    I::InputText(widget("Address number (optional)").c_str(), &ref(form["streetNumber"]),
                 ImGuiInputTextFlags_CharsDecimal);
  locationInput(fresh ? "Street" : "Address", ref(form["address"]), st["locations"]["streets"]);
  locationInput("Area", ref(form["area"]), st["locations"]["areas"]);
  if (I::CollapsingHeader(widget("Additional Information").c_str())) {
    if (fresh)
      I::InputText(widget("INC# (blank = auto)").c_str(), &ref(form["number"]),
                   ImGuiInputTextFlags_CharsDecimal);
    int v = form["priority"];
    I::SliderInt(widget("Priority").c_str(), &v, 1, 3);
    form["priority"] = v;
    input("Cross street", ref(form["cross"]));
    input("Incident Remarks", ref(form["notes"]));
    if (I::TreeNode(widget("Map Location  /  click to place").c_str())) {
      mapView(235, true);
      text(str(form["point"]));
      if (btn("Clear point"))
        form["point"] = nullptr;
      I::TreePop();
    }
  }
  if (fresh) {
    auto &a = st["cards"][str(form["type"])];
    label("" + tr("SUGGESTED RESPONSE") + "    " + join(a));
    if (btn("Apply suggestion")) {
      selected = J::array();
      for (auto &x : a) {
        J arr = st["groups"].contains(str(x)) ? st["groups"][str(x)]
                                              : J::array({x});
        for (auto &k : arr)
          if (available(str(k)) && !contains(selected, str(k)))
            selected.push_back(k);
      }
    }
    line();
    if (btn("Clear units"))
      selected = J::array();
    selectUnits();
    J incident = form;
    S streetNumber = ref(incident["streetNumber"]);
    incident.erase("streetNumber");
    if (!streetNumber.empty())
      incident["address"] = streetNumber + " " + str(incident["address"]);
    if (!selected.empty())
      message(preview("initial", incident));
    const S number = ref(incident["number"]);
    I::BeginDisabled(dispatch_radio::oneLine(str(form["address"])).empty() ||
                     number.size() > 6 || number.find_first_not_of("0123456789") != S::npos);
    if (btn("Save as Pending")) {
      incident["units"] = J::array();
      commit("create", incident);
    }
    line();
    I::BeginDisabled(selected.empty());
    if (btn("Create & Dispatch", blue)) {
      incident["units"] = selected;
      commit("create", incident);
    }
    I::EndDisabled();I::EndDisabled();
  } else if (btn("Save changes", blue))
    commit("edit", form);
  line();
  if (btn("Cancel"))
    mode.clear();
}
void callView(J &i) {
  bool live = !i.contains("end");
  S id = i["id"];
  if (btn("<  Back")) {
    detail.clear();
    mode.clear();
    return;
  }
  line();
  headline(i, big);
  text("P" + str(i["priority"]) + "   " + tr(str(i["state"])) + "   •   " +
           str(i["address"]) + "   /   " + str(i["area"]),
       mint);
  text("" + tr("Dispatcher") + "   " + str(i["by"]) + "    |    " +
       stamp(i["created"]) + "    |    " + str(i["point"]));
  I::TextWrapped("%s", str(i["notes"]).c_str());
  if (i["point"].is_array() &&
      I::CollapsingHeader(widget("Incident map").c_str()))
    mapView(275);
  label("" + tr("ASSIGNED") + "    " + join(i["units"]));
  if (admin() && live) {
    if (mode.empty()) {
      if (btn(i.contains("dispatch") ? "Request Additional Resources"
                                     : "Dispatch",
              blue))
        begin("assign", {{"id", id}});
      line();
      if (btn("Edit"))
        begin("edit", {{"id", id},
                       {"type", i["type"]},
                       {"priority", i["priority"]},
                       {"address", i["address"]},
                       {"cross", i.value("cross", "")},
                       {"area", i["area"]},
                       {"point", i["point"]},
                       {"notes", i["notes"]}});
      line();
      if (btn("Add remark"))
        begin("remark", {{"id", id}});
      line();
      if (btn("Close Incident"))
        begin("close", {{"id", id}, {"release", J::object()}});
      line();
      if (btn("Cancel Incident"))
        begin("cancel", {{"id", id}});
    } else {
      if (mode == "assign") {
        selectUnits();
        form["units"] = selected;
        if (!selected.empty())
          message(preview("additional", i));
      }
      if (mode == "close") {
        label("RELEASE STATUS    /    None keeps the current status");
        for (auto &x : i["units"]) {
          S k = x, v = str(form["release"][k]);
          combo(k, v, J::array({"", "AVI", "QTR", "OOS"}));
          if (v.empty())
            form["release"].erase(k);
          else
            form["release"][k] = v;
        }
        message(preview("close", i));
      }
      if (mode == "cancel")
        text("Cancel response and release all assigned units?", red);
      input("Remarks", ref(form["notes"]));
      if (btn("Confirm " + mode, blue))
        commit(mode, form);
      line();
      if (btn("Discard"))
        mode.clear();
    }
  }
  label("DISPATCH MESSAGES");
  int n = 0;
  for (auto it = i["messages"].begin(); it != i["messages"].end(); ++it) {
    auto &m = it.value();
    I::PushID(n);
    if (m["kind"] == "update" || m["kind"] == "additional")
      bulletin(i, m);
    if (n + 1 == int(i["messages"].size())) {
      S compact;
      if (m["kind"] == "initial" || (m["kind"] == "additional" && m.contains("units")))
        compact = "Metro a " + join(m.value("units", i["units"])) + ", " +
                  str(st["types"][str(i["type"])]["es"]) + ", " +
                  str(i["address"]) + ", " + str(i["area"]);
      message(str(m["text"]), str(i["type"]), true, compact);
    } else {
      if (btn("Copy"))
        copy(str(m["text"]));
      line();
      if (m["kind"] != "update" && m["kind"] != "additional")
        I::TextWrapped("%s", str(m["text"]).c_str());
      else
        I::NewLine();
    }
    n++;
    I::PopID();
  }
  auto created = i["created"].get<long long>();
  label("" + tr("INCIDENT DURATION") + "   " +
        elapsed(created, i.value("end", now() + skew)) + "     " +
        tr("DISPATCH INTERVAL") + "   " +
        elapsed(created, i.value("dispatch", 0LL)));
  for (auto &r : i["runs"]) {
    text(str(r["unit"]) + "   /   " + tr("Turnout") + " " +
         elapsed(r.value("DSP", 0LL), r.value("RAD", 0LL)) + "    " +
         tr("Travel") + " " +
         elapsed(r.value("RAD", 0LL), r.value("ONS", 0LL)) + "    " +
         tr("Response") + " " + elapsed(created, r.value("ONS", 0LL)) + "    " +
         tr("Busy") + " " +
         elapsed(r.value("DSP", 0LL),
                 r.value("clear", r.value("held", now() + skew))));
  }
  if (i.contains("end"))
    text("" + tr("Closed") + "   " + stamp(i["end"]));
  label("TIMELINE");
  for (auto &t : i["timeline"])
    I::TextWrapped("%s", (stamp(t["time"]) + "    " + str(t["by"]) + "    " +
                          tr(str(t["action"])) + "   " + str(t["notes"]))
                             .c_str());
}

void incidents() {
  bool history = page == "History";
  if (mode == "create" || mode == "edit") {
    incidentEditor();
    return;
  }
  if (st["calls"].contains(detail)) {
    callView(st["calls"][detail]);
    return;
  }
  if (!history && admin() && btn("+  New Incident", blue))
    begin("create", {{"type", "Structure Fire"},
                     {"priority", st["types"]["Structure Fire"]["priority"]},
                     {"point", nullptr},
                     {"notes", ""},
                     {"area", "Los Santos"},
                     {"address", ""}});
  input("Number / address", search);
  static S date, type, apparatus;
  if (history) {
    input("Date YYYY-MM-DD", date);
    auto types = keys(st["types"]);
    types.push_back("");
    combo("Filter type", type, types);
    auto units = keys(st["units"]);
    units.push_back("");
    combo("Filter unit", apparatus, units);
  }
  label(history ? "ARCHIVED INCIDENTS" : "ACTIVE INCIDENTS");
  for (auto &[k, i] : st["calls"].items()) {
    if (history != i.contains("end") ||
        (numberOf(k) + " " + str(i["address"])).find(search) == S::npos)
      continue;
    if (history &&
        ((!type.empty() && i["type"] != type) ||
         stamp(i["created"]).find(date) == S::npos ||
         (!apparatus.empty() &&
          i["runs"].dump().find("\"" + apparatus + "\"") == S::npos)))
      continue;
    if (headline(i, bold, true))
      view(k);
    if (I::Selectable((tr(str(i["state"])) + "    P" + str(i["priority"]) +
                       "    " + str(i["address"]) + "###" + k)
                          .c_str()))
      view(k);
    text(stamp(i["created"]) + "    " + join(i["units"]), muted);
    I::Separator();
  }
}
void apparatus() {
  unitBoard(false);
  auto &u = st["units"][unit];
  title(str(u["name"]) + "    /    " + tr(str(u["type"])) + "    " +
        str(u["level"]));
  text(tr(str(st["statuses"][str(u["status"])][0])) + "    " + str(u["notes"]) +
           "   •   " + str(u["by"]),
       color(str(u["status"])));
  for (auto &x : st["people"])
    if (x["unit"] == unit)
      text(str(x["name"]) + "   " + tr(str(x["position"])));
  if (u["incident"] != "" && btn(tr("View") + " " + numberOf(str(u["incident"]))))
    view(str(u["incident"]));
  if (admin()) {
    for (auto &[k, v] : st["statuses"].items()) {
      S full = tr(str(v[0]));
      if (btn(full, k == str(u["status"]) ? blue : slate,
              I::CalcTextSize(full.c_str()).x + 24))
        sendOp("status", {{"id", unit}, {"status", k}});
      if (I::IsItemHovered())
        I::SetTooltip("%s", full.c_str());
      line();
    }
    I::NewLine();
    if (btn("Configure unit")) {
      begin("unit");
      for (S k :
           {"id", "name", "type", "station", "capacity", "level", "notes"})
        form[k] = u[k];
    }
    line();
    if (btn("Assign personnel")) {
      page = "Personnel";
      mode.clear();
    }
    if (mode == "unit") {
      for (S k : {"name", "type", "station", "level", "notes"})
        input(k, ref(form[k]));
      int n = form["capacity"];
      I::SliderInt(widget("Capacity").c_str(), &n, 1, 30);
      form["capacity"] = n;
      if (btn("Save apparatus", blue))
        commit("unit", form);
    }
  }
  if (I::CollapsingHeader(widget("Participation history").c_str()))
    for (auto &[id, i] : st["calls"].items())
      for (auto &r : i["runs"])
        if (r["unit"] == unit && btn(numberOf(id) + "   " + stamp(r["DSP"])))
          view(id);
}
void personnel() {
  if (admin() && btn("+  Add member", blue))
    begin("person", {{"id", ""}, {"rank", st["ranks"][0]}, {"unit", unit}});
  if (mode == "person" && admin()) {
    input("Character name", ref(form["name"]));
    combo("Rank", ref(form["rank"]), st["ranks"]);
    combo("Position", ref(form["position"]), st["positions"]);
    auto units = keys(st["units"]);
    units.push_back("");
    combo("Unit", ref(form["unit"]), units);
    input("Notes", ref(form["notes"]));
    if (btn("Save member", blue))
      commit("person", form);
    line();
    if (btn("Discard"))
      mode.clear();
  }
  for (auto &[id, x] : st["people"].items()) {
    I::PushID(id.c_str());
    if (admin()) {
      if (btn("Edit"))
        begin("person", x);
      line();
    }
    text(str(x["name"]) + "    /    " + tr(str(x["rank"])) + "    " +
         str(x["unit"]) + "    " + tr(str(x["position"])));
    rawText(str(x["notes"]), muted);
    I::PopID();
  }
}
void savePrefs();
void preferences();
void apiDiagnostics() {
  if (!I::CollapsingHeader("API Diagnostics"))
    return;
  auto render = [](const char *name, const char *base, const cadapi::Diagnostics &d) {
    label(name);
    text(base, muted);
    text("Last HTTP: " + (d.last.status ? std::to_string(d.last.status) : "-") +
         "   Latency: " + (d.lastId ? std::to_string(d.last.latencyMs) + " ms" : "-"));
    text("Pending: " + std::to_string(d.pending) +
         "   Errors: " + std::to_string(d.errors));
    text("Last request: " + (d.lastRequest ? stamp(d.lastRequest * 1000LL) : "-") +
         "   Last valid response: " + (d.lastValid ? stamp(d.lastValid * 1000LL) : "-"));
    if (!d.last.detail.empty())
      text(d.last.detail + cadapi::transportError(d.last.error), red);
  };
  if (apiManager) {
    auto health = apiManager->diagnostics("mfc");
    render("MFC API", cadapi::mfc, health);
    text(health.last.valid ? "Health reachable" : health.lastId ? "Health check failed" :
         "Health pending verification");
    if (btn("Check MFC health") && !health.pending)
      apiManager->submit("mfc", "health");
  } else {
    text("MFC initialization failed", red);
  }

  cadapi::Diagnostics websocket;
  S failureCategory;
  {
    std::lock_guard lock(wsMetricsLock);
    websocket = wsMetrics;
    failureCategory = wsFailureCategory;
  }
  render("CAD WebSocket", development ? "Development profile" : cadapi::mfcSocket().c_str(),
         websocket);
  text(online ? "Connected" : websocket.pending ? "Connecting" :
       retrying ? "Reconnecting" : "Disconnected");
  const auto credentials = credentialState.load();
  const auto http = websocket.last.status;
  const S authentication = online ? (publicObserverSession ? "Public Observer" : "Connected") :
      http == 401 || http == 403 ? "MFC refused the connection" :
      "Public Observer access available";
  text("Access   "+authentication);
  text(S("Credentials   ")+credentialLabel(credentials),muted);
  const auto log = cadlog::logger().snapshot();
  const S version = CAD_VERSION_LABEL " (" CAD_BUILD_COMMIT ")";
  const S file = log.file.empty() ? "Unavailable" : cadlog::utf8(log.file.wstring());
  const S failure = websocket.last.detail.empty() ? "-" :
      failureCategory + " / " + websocket.last.detail;
  const S winhttp = websocket.last.error ? std::to_string(websocket.last.error) : "-";
  text("Last error   "+failure,muted);
  text("WinHTTP   "+winhttp+"   Client   "+version,muted);
  I::TextWrapped("Log   %s",file.c_str());
  I::BeginDisabled(log.file.empty());
  if (btn("Open Logs Folder")) {
    const auto folder = log.file.parent_path();
    ShellExecuteW(nullptr,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
  }
  I::EndDisabled();
  if (btn("Copy Diagnostics")) {
    const S report = "LSFD CAD "+cadlog::sanitize(version)+"\nMFC "+cadlog::sanitize(log.state)+
        "\nAuthentication "+authentication+"\nCredentials "+credentialLabel(credentials)+
        "\nHTTP "+(http ? std::to_string(http) : "-")+"\nWinHTTP "+winhttp+
        "\nLast error "+cadlog::sanitize(failure)+"\nLog "+cadlog::sanitize(file);
    I::SetClipboardText(report.c_str());
  }

  if (!serverVersion.empty())
    text("MFC " + serverVersion + "   /   Protocol 1", muted);
  label("SARP API   /   MFC");
  if (role != "Dispatcher") {
    text("SARP checks are available to Dispatchers.", muted);
    return;
  }
  if (!serverSarpDiagnostics) {
    text("This MFC build does not advertise SARP diagnostics.", muted);
    return;
  }
  if (btn("Check SARP through MFC"))
    sendOp("sarpStatus");
  if (sarpStatus.is_object()) {
    text("Integration: " + sarpStatus.value("configuration", S("-")));
    text("Requests: " + std::to_string(sarpStatus.value("requests", 0ULL)) +
         "   Errors: " + std::to_string(sarpStatus.value("errors", 0ULL)));
    if (const auto last = sarpStatus.value("lastValidAt", 0LL))
      text("Last valid response: " + stamp(last));
    const auto next = sarpStatus.value("nextAllowedAt", 0LL);
    if (next > now())
      text("Rate limit / backoff until: " + stamp(next), muted);
    if (sarpStatus.contains("checks") && sarpStatus["checks"].is_array())
      for (const auto &check : sarpStatus["checks"]) {
        if (!check.is_object()) continue;
        const auto http = check.value("http", 0);
        text(check.value("name", S("-")) + "   " +
             (http ? std::to_string(http) : "-") + "   " +
             check.value("error", S{}) + (check.value("stale", true) ? "   Stale" : ""));
      }
  }
}
void apparatusSettings();
inline void (*waterStudio)()=nullptr;
void settings() {
  apparatusSettings();
  if(waterStudio)waterStudio();
  preferences();
  apiDiagnostics();
  if (I::CollapsingHeader("IRI 2.0 — Cloud Intelligence")) {
    bool enabled=iriEnabled;
    if (I::Checkbox("Enable IRI",&enabled)) {
      iriEnabled=enabled;
      WritePrivateProfileStringA("IRI","Enabled",enabled ? "true" : "false",
                                 (root+"config.ini").c_str());
    }
    static ULONGLONG next=0;
    const auto time=GetTickCount64();
    if (online && iriSupported && time>=next) {
      sendOp("iriStatus");
      next=time+5000;
    }
    J data, testResult;
    {
      std::lock_guard lock(gate);
      data=iriDiagnostic;
      testResult=iriTestResult;
    }
    I::TextUnformatted((online && iriSupported ? data.value("health",S{"AI OFFLINE"})
                                               : S{"AI OFFLINE"}).c_str());
    if (!iriEnabled || iriFallback || data.value("health",S{})!="AI ONLINE")
      I::TextUnformatted("FALLBACK ACTIVE");
    I::Text("%s | %s",data.value("provider",S{"Google Gemini"}).c_str(),
            data.value("model",S{"-"}).c_str());
    I::Text("Live cloud processing: %s", data.value("live",false) ? "Enabled" : "Disabled");
    I::Text("Queries %d | Daily estimate %d / %d | Input tokens %d",
            data.value("queries",0),data.value("dailyUsed",0),data.value("dailyLimit",0),
            data.value("tokens",0));
    I::Text("Mean %d ms | Cache hits %d | Errors %d",data.value("latencyMs",0),
            data.value("cacheHits",0),data.value("errors",0));
    I::Text("Decision 1 attempts %d | Local fallbacks %d",data.value("modelFallbacks",0),
            data.value("fallbacks",0));
    if (data.contains("last") && data["last"].is_object()) {
      const auto &last=data["last"];
      I::Text("%d ms",last.value("latencyMs",0));
      I::TextWrapped("%s",join(last.value("intents",J::array())).c_str());
    }
    static int sample=0;
    static ULONGLONG nextProbe=0;
    const char *examples[]={"Arrival and reinforcements","Negated arrival","Tactical ventilation"};
    I::Combo("Synthetic communication",&sample,examples,IM_ARRAYSIZE(examples));
    I::BeginDisabled(!online || !iriSupported || time<nextProbe);
    if (btn("Test classification")) {
      sendOp("iriTest",{{"sample",sample}});
      nextProbe=time+3000;
    }
    I::EndDisabled();
    if (testResult.contains("fallback")) {
      I::TextUnformatted(testResult.value("fallback",true) ? "Local recognizer required" : "Cloud classification");
      I::TextWrapped("%s",join(testResult.value("intents",J::array())).c_str());
    }
  }
  if (!online && btn("Connect"))
    connectCad();
  if (!admin() && !publicObserverSession) {
    input("Character name", manual);
    if (btn("Use name")) {
      {
        std::lock_guard lock(gate);
        nick = manual;
      }
      sendOp("hello", {{"name", manual}});
    }
  }

  if (admin() && !previewing) {
    label("STATION LOCATION   /   select a point then save");
    static S site = "11";
    J sites = J::array();
    for (auto &[k, u] : st["units"].items())
      if (!contains(sites, str(u["station"])))
        sites.push_back(str(u["station"]));
    combo("Fire station", site, sites);
    mapView(280);
    if (chosen.is_array() &&
        btn(tr("Save FS") + " " + site + " " + tr("at") + " " + str(chosen),
            blue)) {
      sendOp("station", {{"id", site}, {"point", chosen}});
      chosen = nullptr;
    }
    bool grouped = st["grouped"];
    if (I::Checkbox(widget("Use group names").c_str(), &grouped))
      sendOp("grouped", {{"value", grouped}});
    label("RUN CARDS");
    if (combo("Type", card, keys(st["types"])))
      mode.clear();
    text(join(st["cards"][card]));
    if (btn("Edit response"))
      begin("card", {{"id", card}, {"units", st["cards"][card]}});
    if (mode == "card") {
      auto options = keys(st["units"]);
      options.push_back("LF11");
      options.push_back("TF11");
      auto &a = form["units"];
      for (auto &o : options) {
        S k = o;
        bool on = contains(a, k);
        if (btn(k, on ? blue : slate)) {
          if (on)
            a.erase(std::find(a.begin(), a.end(), o));
          else
            a.push_back(o);
        }
        line();
      }
      I::NewLine();
      if (btn("Save response", blue))
        commit("card", form);
    }
    label("DISPATCH TEMPLATES");
    if (combo("Message", templateId, keys(st["templates"])))
      mode.clear();
    if (btn("Edit template"))
      begin("template",
            {{"id", templateId}, {"text", st["templates"][templateId]}});
    if (mode == "template") {
      input("Template", ref(form["text"]));
      if (btn("Save template", blue))
        commit("template", form);
    }
    if (btn("Refresh audit log"))
      sendOp("audit");
    for (auto &x : audit)
      text(stamp(x["time"]) + "   " + str(x["actor"]) + "    " +
           tr(str(x["operation"])) + "    " + numberOf(str(x["entity"])));
  }
}
#include "operations.h"
void panel() {
  visibleCAD = opened;
  receive();
  for (auto &t : tiles)
    if (t.ptr && mapFrame - t.used > 90)
      t.release();
  I::GetIO().FontGlobalScale = scalePct * .01f;
#ifdef CAD_GALLERY
  gallery();
#endif
  auto dim = I::GetIO().DisplaySize;
  if (!std::isfinite(dim.x) || !std::isfinite(dim.y) || dim.x <= 16 || dim.y <= 16)
    return;
  float leftMargin = 0;
  if (radioVisible && opened && (qa || radioActivation.automatic()) &&
      !(maximized && layout == "Station Alerting" &&
        (!admin() || previewing))) {
    auto b = portable::bounds();
    if (b.x >= 595)
      dim.x = b.x - 3;
    else if (dim.x - b.x - b.w > 610) {
      leftMargin = b.x + b.w + 4;
      dim.x -= leftMargin;
    }
  }
  if (opened) {
    if (firstOpen) {
      I::SetNextWindowCollapsed(false, ImGuiCond_Always);
      firstOpen = false;
    }
    I::SetNextWindowSize(
        {std::min(990.f, dim.x - 16), std::min(684.f, dim.y - 16)},
        rememberSize ? ImGuiCond_FirstUseEver : ImGuiCond_Once);
    I::SetNextWindowPos({leftMargin + dim.x / 2, dim.y / 2},
                        ImGuiCond_FirstUseEver, {.5, .5});
    I::SetNextWindowSizeConstraints(
        {std::min(595.f, dim.x), std::min(385.f, dim.y)}, dim);
    bool ops = !admin() || previewing;
    bool full = ops && maximized && layout == "Station Alerting";
    static bool wasFull = false;
    static P savedPos, savedSize;
    if (!full && wasFull) {
      I::SetNextWindowSize(savedSize);
      I::SetNextWindowPos(savedPos);
    }
    wasFull = full;
    if (full) {
      I::SetNextWindowSize(dim);
      I::SetNextWindowPos({0, 0});
    }
    S caption = "LSFD     /     " + tr("METROPOLITAN FIRE COMMUNICATIONS") +
                "      CAD " CAD_VERSION_LABEL "###LSFD_CAD";
    if (I::Begin(caption.c_str(), &opened,
                 ImGuiWindowFlags_HorizontalScrollbar |
                     (full ? ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoSavedSettings
                           : 0))) {
      if (!full) {
        savedPos = I::GetWindowPos();
        savedSize = I::GetWindowSize();
      }
      badge(48);
      line();
      I::AlignTextToFramePadding();
      text(linkState(), ready && online ? mint : red);
      line();
      text(identity == "Observer" ? tr(role) : identity + "   /   " + tr(role));
      line();
      text(stamp(now() + skew), muted);
      line();
      if (width() < 185)
        I::NewLine();
      if (admin()) {
        if (btn(previewing ? "Return to CAD" : "Preview"))
          previewing = !previewing;
        line();
        if (width() < 170)
          I::NewLine();
        if (btn("Dispatcher Logout"))
          sendOp("logout");
      } else if (!publicObserverSession && btn("Dispatcher Access", blue))
        auth = !auth;
      if (auth && !publicObserverSession) {
        input("Dispatcher PIN", pin,
              ImGuiInputTextFlags_Password | ImGuiInputTextFlags_CharsDecimal);
        if (btn("Verify", blue)) {
          sendOp("login", {{"pin", pin}});
          pin.clear();
        }
        line();
        if (btn("Dismiss")) {
          auth = false;
          pin.clear();
        }
      }
      I::Separator();
      if (qa && I::GetFrameCount() == 330) {
        if (auto v = getenv("LSFD_QA_CODE"))
          sendOp("login", {{"pin", v}});
      }
      if (!admin() || previewing) {
        operations();
      } else {
        for (S k : {"Overview", "Incidents", "Apparatus", "Personnel",
                    "History", "Settings"}) {
          if (width() < I::CalcTextSize(tr(k).c_str()).x + 24)
            I::NewLine();
          if (btn(k, page == k ? blue : slate)) {
            page = k;
            detail.clear();
            mode.clear();
            err.clear();
          }
          line();
        }
        I::NewLine();
        if (!err.empty()) {
          text(localizedError(err), red);
          line();
          if (btn("Dismiss##error"))
            err.clear();
        }
        if (qa && I::GetFrameCount() == 362 && admin()) {
          page = "Incidents";
          detail.clear();
          begin("create", {{"type", "ALS Medical Emergency"},
                           {"priority", 1},
                           {"point", nullptr},
                           {"notes", ""},
                           {"area", "Pershing Square"},
                           {"address", "Pershing Square"}});
          selected = J::array({"RA11", "FR11"});
        }
        if (qa && I::GetFrameCount() == 380)
          printf("native role=%s mode=%s\n", role.c_str(), mode.c_str());
        if (qa && I::GetFrameCount() == 100)
          printf("page=%s call=%s\n", page.c_str(), detail.c_str());
        if (!mode.empty() && editRev != revision) {
          text("State changed. Reload before editing.", red);
          if (btn("Reload"))
            mode.clear();
        }
        if (!st.is_null() && st.contains("units")) {
          if (page == "Overview")
            overview();
          else if (page == "Apparatus")
            apparatus();
          else if (page == "Personnel")
            personnel();
          else if (page == "Settings")
            settings();
          else
            incidents();
        } else if (page == "Settings")
          settings();
        else
          text("Waiting for dispatch server. See Settings for connection "
               "details.",
               muted);
      }
    }
    if (!full && !I::IsWindowCollapsed() && !I::IsMouseDown(0)) {
      P pos = I::GetWindowPos(), sz = I::GetWindowSize();
      I::SetWindowPos({std::clamp(pos.x, leftMargin,
                                  leftMargin + std::max(0.f, dim.x - sz.x)),
                       std::clamp(pos.y, 0.f, std::max(0.f, dim.y - sz.y))});
    }
    if (I::IsWindowCollapsed())
      opened = false;
    I::End();
  }
  dim = I::GetIO().DisplaySize;
  if (now() < expires && (!qa || !opened || I::GetFrameCount() > 340)) {
    I::SetNextWindowPos({dim.x - 16, 22}, ImGuiCond_Always, {1, 0});
    I::SetNextWindowSize({std::min(dim.x - 16, 365.f), 0});
    I::Begin("##alert", nullptr,
             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs);
    badge(36);
    line();
    text("LSFD    /    CAD", mint);
    I::TextWrapped("%s", toast.c_str());
    if (safe && I::IsWindowHovered() && I::IsMouseClicked(0))
      expires = 0;
    I::End();
  }
}
