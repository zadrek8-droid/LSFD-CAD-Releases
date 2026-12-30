#pragma once
#include "picking.h"
#include "aerial_544.h"
#include "outrigger_544.h"
#include "articulation_544.h"
namespace apparatusCad {
using namespace mdt;
struct Component {
  bool truck;
  const char *frame;
  S type, key;
  Vec pivot, lo, hi;
};
inline const Component parts[] = {
#include "frames.inc"
};
struct Instance {
  int id = 0;
  bool stationary = false;
  void *clump = nullptr;
  Matrix world{};
  ULONGLONG seen = 0, refresh = 0, checkAt = 0;
  S unit, gen, lease, claim;
  J state = J::object();
  ULONGLONG claimedAt = 0;
  int claimSide = -1;
  std::array<Material *,10> tankMaterials{};
  std::array<float,10> tankGlow{};
  ULONGLONG lampsAt = 0;
  long long seq = 0, command = 0;
};
inline std::map<void *, Instance> fleet;
inline std::map<void *, std::pair<void *, ULONGLONG>> ignored;
inline void *active = nullptr, *holding = nullptr;
inline bool enabled = false, supported = false;

inline int side = -1, holdSide = -1, hudHeight = 70;
inline ULONGLONG renewed = 0, confirmed = 0, started = 0, lastInput = 0;

inline int mechanical = 40, sensitivity = 100, knobSensitivity = 100, valveSensitivity = 100;
inline bool apparatusHighlight = true;
inline int interaction = 'E', duration = 800;
inline float val(const J &o, const S &key) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_number())
    return 0;
  float x = o.at(key).get<float>();
  return std::isfinite(x) ? x : 0;
}
inline bool tankLed(const J &state, unsigned index, ULONGLONG now) {
  const bool foam = index >= 5;
  const char *amount = foam ? "foam" : "water";
  if (!state.contains(amount))
    return false;
  const float capacity = foam ? (state.contains("foamCapacity") ? val(state,"foamCapacity") : 50.f)
                              : val(state,"capacity");
  return pumpPanel::tankLamp(val(state,amount),capacity,index%5,(now/400)%2==0);
}
inline S send(Instance &a, S op, J data = J::object()) {
  data["op"] = op;
  data["unit"] = a.unit;
  data["v"] = 1;
  data["vehicle"] = a.id;
  data["kind"] = "pump";
  if (!a.gen.empty())
    data["generation"] = a.gen;
  if (!a.lease.empty()) {
    data["lease"] = a.lease;
    data["seq"] = ++a.command;
  }
  return sendOp("apparatus", data);
}
inline void finish();
#include "panel_407.h"
inline void finish() {
  if (!active)
    return;
  auto it = fleet.find(active);
  if (it != fleet.end()) {
    auto &a = it->second;
    if (online && practice)
      send(a,"practiceEnd");
    if (online && !a.lease.empty())
      send(a, "release");
    a.lease.clear();
  }
  active = nullptr;
  guideOpen = guideSearch = false;
  guideFade = 0;
  practiceRequest.clear();
  drag = pressed = pending = nullptr;
  if (saveZoomAt) savePanelSetting("Zoom",savedZoom);
  saveZoomAt = 0;
  practice = panning = false;
  practiceState = {};
  if (apparatusOwns)
    releaseCAD();
}
inline Vec rotate(Vec p, Vec axis, float angle) {
  return p * std::cos(angle) + cross(axis, p) * std::sin(angle) +
         axis * (dot(axis, p) * (1 - std::cos(angle)));
}
using Callback = BYTE *(__cdecl *)(BYTE *, void *);
inline BYTE *__cdecl scan(BYTE *frame, void *data) {
  auto &found = *static_cast<std::set<S> *>(data);
  const auto name = reinterpret_cast<char *(__cdecl *)(void *)>(0x72FB30)(frame);
  if (name)
    found.emplace(name);
  reinterpret_cast<void *(__cdecl *)(void *, Callback, void *)>(0x7F0DC0)(
      frame, scan, data);
  return frame;
}
#include "panel_544.h"
struct Hitch {
  BYTE *root = nullptr;
  BYTE *frame = nullptr;
  Matrix base{};
  Vec forward{}, position{};
  ULONGLONG seen = 0;
  float yaw = 0;
};
inline std::map<void *, Hitch> hitches;
inline BYTE *__cdecl findHitch(BYTE *frame, void *data) {
  auto &hitch = *static_cast<Hitch *>(data);
  if (hitch.frame)
    return frame;
  auto name = reinterpret_cast<char *(__cdecl *)(void *)>(0x72FB30)(frame);
  if (name && !strcmp(name, "cad_hitch"))
    hitch.frame = frame;
  reinterpret_cast<void *(__cdecl *)(void *, Callback, void *)>(0x7F0DC0)(
      frame, findHitch, data);
  return frame;
}
inline bool articulate(void *car, BYTE *root, const Matrix &vehicle,
                       ULONGLONG now) {
  auto &hitch = hitches[car];
  if (hitch.root != root || now - hitch.seen > 1000) {
    hitch = {};
    hitch.root = root;
    findHitch(root, &hitch);
    if (hitch.frame) {
      const auto current = at<Matrix>(hitch.frame, 16);
      hitch.base = current;
      hitch.base.right = {1, 0, 0};
      hitch.base.forward = {0, 1, 0};
      hitch.base.up = {0, 0, 1};
      hitch.yaw = std::atan2(current.right.y, current.right.x);
    }
    hitch.position = vehicle.position;
    hitch.forward = vehicle.forward;
  }
  hitch.seen = now;
  if (!hitch.frame)
    return false;
  const auto movement = vehicle.position - hitch.position;
  const float distance = std::sqrt(dot(movement, movement));
  const float turn = std::atan2(cross(hitch.forward, vehicle.forward).z,
                                dot(hitch.forward, vehicle.forward));
  hitch.yaw = hitchYaw(hitch.yaw, turn, distance);
  hitch.position = vehicle.position;
  hitch.forward = vehicle.forward;
  Matrix joint = hitch.base;
  joint.right = rotate(joint.right, {0, 0, 1}, hitch.yaw);
  joint.forward = rotate(joint.forward, {0, 0, 1}, hitch.yaw);
  joint.flags = 0;
  at<Matrix>(hitch.frame, 16) = joint;
  reinterpret_cast<void *(__cdecl *)(void *)>(0x7F0910)(hitch.frame);
  return true;
}
inline int identity(void *car) {
  SampFocus s;
  BYTE *net = nullptr;
  if (!s.identify() || !SampFocus::read(s.base + 0x2aca24, net) || !net)
    return 0;
  auto pool =
      reinterpret_cast<void *(__thiscall *)(void *)>(s.base + 0x1180)(net);
  if (!pool)
    return 0;
  auto id = reinterpret_cast<unsigned short(__thiscall *)(void *, void *)>(
      s.base + 0x1E650)(pool, car);
  return id < 2000 ? id : 0;
}
inline void discard(void *car) {
  if (car == active)
    finish();
  auto &a = fleet.at(car);
  if (online && !a.gen.empty())
    send(a, "unbind");
  fleet.erase(car);
}
inline void observe(void *car) {
  if (!car || !hookReady)
    return;
  auto object = at<BYTE *>(car, 0x18);
  auto matrix = at<Matrix *>(car, 0x14);
  if (!object || !matrix || at<float>(car, 0x4C0) <= 0)
    return;
  auto now = GetTickCount64();
  auto rootFrame = at<BYTE *>(object, 4);
  if (!rootFrame)
    return;
  const short model = at<short>(car, 0x22);
  if (model == 544)
    articulate(car, rootFrame, *matrix, now);
  if (model != 407)
    return;
  if (!enabled || !supported || !online)
    return;
  if (ignored.count(car) && ignored[car].first == object &&
      ignored[car].second > now)
    return;
  if (fleet.count(car) &&
      (fleet.at(car).clump != object || ((now - fleet.at(car).seen > 1800) &&
                                         identity(car) != fleet.at(car).id)))
    discard(car);
  if (!fleet.count(car)) {
    Instance a;
    std::set<S> frames;
    scan(rootFrame, &frames);
    for (const auto &p : parts)
      if (!p.truck && !frames.count(p.frame)) {
        ignored[car] = {object, now + 5000};
        return;
      }
    a.id = identity(car);
    if (!a.id)
      return;
    a.clump = object;
    a.unit = "dl:" + std::to_string(a.id);
    fleet.emplace(car, std::move(a));
  }
  auto &a = fleet.at(car);
  a.world = *matrix;
  a.seen = now;
  const Vec speed = at<Vec>(car, 0x44);
  a.stationary = dot(speed, speed) < .0001f;
}

inline void drawTankLights(void *car, void (__thiscall *draw)(void *)) {
  const auto it = fleet.find(car);
  if (it == fleet.end() || !enabled || !supported || !online) {
    draw(car);
    return;
  }
  auto &vehicle = it->second;
  const auto now = GetTickCount64();
  if (!vehicle.lampsAt) {
    const char *names[]{"cad_wlev0","cad_wlev1","cad_wlev2","cad_wlev3","cad_wlev4",
                       "cad_flev0","cad_flev1","cad_flev2","cad_flev3","cad_flev4"};
    for (unsigned i = 0; i < vehicle.tankMaterials.size(); ++i)
      vehicle.tankMaterials[i] = screenMaterial(vehicle.clump,names[i]);
  }
  const float dt = std::min(.1f,(now-vehicle.lampsAt)*.001f);
  vehicle.lampsAt = now;
  std::array<Material,10> original{};
  for (unsigned i = 0; i < vehicle.tankMaterials.size(); ++i) {
    auto *material = vehicle.tankMaterials[i];
    if (!material)
      continue;
    auto &glow = vehicle.tankGlow[i];
    glow = pumpPanel::approach(glow,tankLed(vehicle.state,i,now) ? 1.f : 0.f,dt,22.f);
    original[i] = *material;
    const unsigned row = i%5;
    const std::array<int,3> lit = row==4 ? std::array<int,3>{226,60,35} :
      row==0 ? std::array<int,3>{72,207,99} : std::array<int,3>{232,143,60};
    auto channel = [glow](int off, int on) { return BYTE(off+(on-off)*glow); };
    material->red = channel(material->red,lit[0]);
    material->green = channel(material->green,lit[1]);
    material->blue = channel(material->blue,lit[2]);
    material->ambient = std::max(material->ambient,.45f+.55f*glow);
  }
  draw(car);
  for (unsigned i = 0; i < vehicle.tankMaterials.size(); ++i)
    if (vehicle.tankMaterials[i])
      *vehicle.tankMaterials[i] = original[i];
}

inline BYTE *player() {
  if (!sampConnected() ||
      reinterpret_cast<void *(__cdecl *)(int, bool)>(0x56E0D0)(0, false))
    return nullptr;
  return reinterpret_cast<BYTE *(__cdecl *)(int)>(0x56E210)(0);
}
inline void sound() {
  float motor = 0, rpm = 0;
  static ULONGLONG warning = 0;
  const auto now = GetTickCount64();
  const int i = at<BYTE>(camera, 0x59);
  const auto cam = camera + 0x174 + (i < 3 ? i : 0) * 0x238;
  const auto ear = at<Vec>(cam, 0x19C);
  for (const auto &[car, a] : fleet) {
    if (!online || !enabled || !supported || now - a.seen > 420 ||
        !a.state.contains("controls"))
      continue;
    const auto delta = a.world.position - ear;
    const float level = std::clamp(1.f - std::sqrt(dot(delta, delta)) / 30.f, 0.f, 1.f);
    const float speed = val(a.state, "rpm") / 2400;
    if (speed * level > motor) {
      rpm = speed;
      motor = speed * level;
    }
    if (mechanical > 0 && val(a.state["controls"],"alarmMute") < .5f && level > .75f && now >= warning &&
        (a.state.value("hot", false) || a.state.value("dry", false) ||
         a.state.value("low", false) || a.state.value("high", false))) {
      portable::apparatusWarning = true;
      warning = now + 15000;
    }
  }
  if (practice && practiceState.contains("controls")) {
    rpm = val(practiceState,"rpm")/2400;
    motor = rpm;
    const auto &controls = practiceState.at("controls");
    if (mechanical > 0 && now>=warning && val(controls,"alarmMute")<.5f &&
        (practiceState.value("hot",false) || practiceState.value("low",false) ||
         practiceState.value("dry",false) || practiceState.value("high",false))) {
      portable::apparatusWarning = true;
      warning = now+15000;
    }
  }
  portable::pumpGain = motor * mechanical * .01f;
  portable::pumpSpeed = rpm;
}
inline void tick() {
  portable::apparatusVolume = mechanical;
  sound();
  const auto now = GetTickCount64();
  for (auto it = hitches.begin(); it != hitches.end();) {
    if (now - it->second.seen > 1000)
      it = hitches.erase(it);
    else
      ++it;
  }
  static bool tillerEnabled = false, tillerDiagnostics = false, outriggerDebug = false;
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    tillerEnabled = flag("Apparatus", "Enabled");
    tillerDiagnostics = GetPrivateProfileIntA("Apparatus","TillerDiagnostics",0,
                                             (root+"config.ini").c_str()) == 1;
    outriggerDebug = GetPrivateProfileIntA("Apparatus","OutriggerDiagnostics",0,
                                          (root+"config.ini").c_str()) == 1;
    enabled = tillerEnabled && hookReady;
    auto key = cfg("Apparatus", "Key", "E");
    if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z')
      interaction = key[0];
    auto setting = [](const char *k, int &x, int lo, int hi) {
      x = std::clamp(
          atoi(cfg("Apparatus", k, std::to_string(x).c_str()).c_str()), lo, hi);
    };
    setting("Mechanical", mechanical, 0, 100);
    setting("Background",panelBackground,0,1);
    setting("Dimming",panelDimming,0,100);
    setting("Lighting",panelLighting,0,2);
    setting("Zoom",savedZoom,100,600);
    setting("Mode",panelMode,0,2);
    setting("TrainingModule",tutorialStep,0,12);
    completedModules = GetPrivateProfileIntA("Apparatus","TrainingComplete",0,(root+"config.ini").c_str()) & 8191u;
    if (panelMode==2 && !loadPumpGuide()) panelMode=1;
    setting("Sensitivity", sensitivity, 20, 200);
    setting("KnobSensitivity", knobSensitivity, 20, 200);
    setting("ValveSensitivity", valveSensitivity, 20, 200);
    apparatusHighlight = flag("Apparatus", "Highlight");
    setting("HudHeight", hudHeight, 55, 88);
    duration =
        std::clamp(atoi(cfg("Apparatus", "HoldMs", "800").c_str()), 300, 4000);
  }
  const bool connected = sampConnected();
  if (tillerEnabled && connected) {
    auto observer = reinterpret_cast<BYTE *(__cdecl *)(int)>(0x56E210)(0);
    auto position = observer ? at<Matrix *>(observer,0x14) : nullptr;
    if (position)
      tiller::scanNearby(position->position);
    else
      for (auto &[car,vehicle] : tiller::vehicles) vehicle.seen = false;
    tiller::sync::begin(now,position != nullptr,observer);
  } else {
    tiller::sync::begin(now,false);
  }
  // The local panel does not rely on the Engine lease or render hook.
  if (tillerEnabled && !active && foreground() && connected) {
    if (tiller::tick(player(),now,tillerDiagnostics,outriggerDebug)) {
      tiller::sync::end(now);
      holding = nullptr;
      return;
    }
  } else {
    outriggerAvailable = false;
    outriggerHeld = false;
    tiller::outriggerHold = {};
    tiller::close();
    if (!sampConnected())
      tiller::vehicles.clear();
    tiller::ui.fade = 0;
  }
  tiller::sync::end(now);
  if (!enabled || !supported || !online || !foreground() || !hookReady) {
    finish();
    holding = nullptr;
    resetHold();
    panelFade = 0;
    return;
  }
  if (!sampConnected()) {
    finish();
    holding = nullptr;
    while (!fleet.empty())
      discard(fleet.begin()->first);
    return;
  }
  auto ped = player();
  if (ignored.size() > 1024)
    ignored.clear();
  for (auto it = fleet.begin(); it != fleet.end();) {
    auto car = it->first;
    auto &a = it++->second;
    if (now >= a.checkAt) {
      a.checkAt = now + (active == car ? 100 : 500);
      BYTE *vehiclePtr = static_cast<BYTE *>(car);
      void *current = nullptr;
      float health = 0;
      if (identity(car) != a.id ||
          !SampFocus::read(vehiclePtr + 0x18, current) || current != a.clump ||
          !SampFocus::read(vehiclePtr + 0x4C0, health) || !(health > 0)) {
        discard(car);
        continue;
      }
      // Keep an active session valid if the renderer temporarily culls the truck.
      if (active == car && now - a.seen > 80) {
        BYTE *matrix = nullptr;
        Matrix vehicleWorld{};
        Vec speed{};
        if (SampFocus::read(vehiclePtr + 0x14, matrix) && matrix &&
            SampFocus::read(matrix, vehicleWorld) &&
            SampFocus::read(vehiclePtr + 0x44, speed)) {
          a.world = vehicleWorld;
          a.stationary = dot(speed, speed) < .0001f;
          a.seen = now;
        }
      }
    }
    if (now >= a.refresh) {
      send(a, "bind");
      a.refresh = now + 5000;
    }
  }
  if (active) {
    auto &a = fleet.at(active);
    if (!apparatusOwns || !safe || panelSide(a, ped) != side || now - confirmed > 3500) {
      finish();
      drawPanelPreviewFade();
      return;
    }
    drawPanel(a, side);
    if (!a.lease.empty() && now - renewed > 1350) {
      send(a, "renew");
      renewed = now;
    }
    return;
  }
  if (panelFade > 0)
    drawPanelPreviewFade();
  SampFocus s;
  if (!ped || safe || !s.sample() || s.busy || s.mode != 0 || !loadPanels()) {
    holding = nullptr;
    resetHold();
    return;
  }
  void *candidate = nullptr;
  int nextSide = -1;
  float best = 100.f;
  for (auto &[car, a] : fleet) {
    if (a.gen.empty())
      continue;
    float distance = 0;
    const int next = panelSide(a, ped, &distance);
    if (next >= 0 && distance < best) {
      best = distance;
      candidate = car;
      nextSide = next;
    }
  }
  if (!candidate) {
    holding = nullptr;
    drawPrompt(false, 0.f);
    return;
  }
  const bool pressed = (GetAsyncKeyState(interaction) & 0x8000) != 0;
  if (!pressed || holding != candidate || holdSide != nextSide) {
    holding = pressed ? candidate : nullptr;
    holdSide = nextSide;
    started = now;
  }
  const float progress = pressed ? std::min(1.f, float(now - started) / duration) : 0.f;
  drawPrompt(true, progress);
  auto &a = fleet.at(candidate);
  if (pressed && progress >= 1.f && (a.claim.empty() || now - a.claimedAt > 2500)) {
    a.claim = send(a, panelMode==2?"practice":"claim");
    a.claimedAt = now;
    a.claimSide = nextSide;
    started = now;
  }
}

inline void receiveEvent(const S &op, const J &msg) {
  if (op == "lost" || op == "connected") {
    supported = false;
    finish();
    fleet.clear();
    holding = nullptr;
    return;
  }
  auto &p = msg.at("payload");
  if (op == "session") {
    supported = p.value("apparatusVersion", 0) == 1;
    return;
  }
  if (op.rfind("apparatus.", 0) != 0 || !p.is_object())
    return;
  for (auto &[car, a] : fleet) {
    if (a.unit != p.value("unit", S{}))
      continue;
    S generation = p.value("generation", S{});
    if (op == "apparatus.snapshot") {
      if (p.value("kind", S{}) != "pump" ||
          !p.contains("state") || !p["state"].is_object() ||
          !p["state"].contains("controls") ||
          !p["state"]["controls"].is_object())
        continue;
      if (p.value("vehicle", 0) != a.id || generation.empty())
        continue;
      if (generation != a.gen) {
        if (active == car)
          finish();
      }
      a.gen = generation;
      a.seq = p.at("seq");
      a.state = p.at("state");
      continue;
    }
    if (generation != a.gen || generation.empty())
      continue;
    if (op == "apparatus.practice") {
      if (!p.contains("state") || !p.at("state").is_object() ||
          !p.at("state").contains("controls") || !p.at("state").at("controls").is_object())
        continue;
      if (!active && !a.claim.empty() && msg.value("requestId",S{})==a.claim) {
        a.claim.clear();
        if (GetTickCount64()-a.claimedAt>2200 || !enabled || a.claimSide<0 ||
            panelMode!=2 || panelSide(a,player())!=a.claimSide || safe || !foreground() || !claimInput()) {
          send(a,"practiceEnd");
          continue;
        }
        closingVisual.clear();
        beginPanel();
        viewSide = -1;
        side = a.claimSide;
        active = car;
        apparatusOwns = true;
        practice = true;
        lessonPart = 0;
        lessonSkipped = false;
        resetLessonStep();
        holding = nullptr;
        resetHold();
      }
      if (car==active && practice) {
        if (!practiceRequest.empty()) {
          if (msg.value("requestId",S{})!=practiceRequest) continue;
          practiceRequest.clear();
        }
        if (practiceState.empty()) practiceInitial = p.at("state");
        practiceState = p.at("state");
        if (p.contains("action") && !lessonAction.empty() && msg.value("requestId",S{})==lessonAction) {
          lessonAction.clear();
          lessonObserved = true;
        }
        confirmed = GetTickCount64();
      }
    } else if (op == "apparatus.removed") {
      if (active == car)
        finish();
      a.gen.clear();
      a.state = J::object();
      a.refresh = 0;
    } else if (op == "apparatus.delta") {
      long long seq = p.at("seq");
      if (seq <= a.seq)
        continue;
      if (seq != a.seq + 1) {
        send(a, "watch");
        continue;
      }
      a.seq = seq;
      if (!p.at("delta").is_object())
        continue;
      a.state.update(p.at("delta"));
    } else if (op == "apparatus.renewed" && car == active)
      confirmed = GetTickCount64();
    else if (op == "apparatus.granted" &&
             msg.value("requestId", S{}) == a.claim) {
      a.claim.clear();
      a.lease = p.at("lease");
      a.command = 0;
      if (active==car && apparatusOwns && !practice && safe &&
          a.claimSide==side && panelSide(a,player())==side) {
        renewed = confirmed = GetTickCount64();
        continue;
      }
      if (active || GetTickCount64() - a.claimedAt > 2200 || !enabled ||
          a.claimSide < 0 || panelSide(a, player()) != a.claimSide ||
          safe || !foreground() || !claimInput()) {
        send(a, "release");
        a.lease.clear();
        continue;
      }
      closingVisual.clear();
      beginPanel();
      viewSide = -1;
      side = a.claimSide;
      apparatusOwns = true;
      active = car;
      holding = nullptr;
      resetHold();
      renewed = confirmed = GetTickCount64();
    }
  }
}
} // namespace apparatusCad
inline void apparatusReceive(const S &op, const J &message) {
  if (!qa) {
    apparatusCad::tiller::sync::receive(op,message);
    apparatusCad::receiveEvent(op, message);
  }
}
inline void apparatusSettings() {
  using namespace apparatusCad;
  if (!I::CollapsingHeader("Interactive Apparatus Systems"))
    return;
  auto write = [](const char *k, S v) {
    WritePrivateProfileStringA("Apparatus", k, v.c_str(),
                               (root + "config.ini").c_str());
  };
  if (I::Checkbox("Enable apparatus", &enabled))
    write("Enabled", enabled ? "true" : "false");
  tiller::sync::drivingSetting();
  char key[2] = {char(interaction), 0};
  if (I::InputText("Interaction key", key, 2,
                   ImGuiInputTextFlags_CharsUppercase) &&
      key[0] >= 'A' && key[0] <= 'Z') {
    interaction = key[0];
    write("Key", key);
  }
  auto slider = [&](const char *k, int &x, int l, int h) {
    if (I::SliderInt(k, &x, l, h))
      write(k, std::to_string(x));
  };
  slider("HoldMs", apparatusCad::duration, 300, 4000);
  slider("HudHeight", hudHeight, 55, 88);
  slider("Sensitivity", sensitivity, 20, 200);
  slider("KnobSensitivity", knobSensitivity, 20, 200);
  slider("ValveSensitivity", valveSensitivity, 20, 200);
  if (I::Checkbox("Highlight pump controls", &apparatusHighlight))
    write("Highlight", apparatusHighlight ? "true" : "false");
  slider("Mechanical", mechanical, 0, 100);
}
