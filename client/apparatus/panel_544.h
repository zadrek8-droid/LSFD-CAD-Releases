#pragma once
// Included inside apparatusCad. The Tiller state is local to this panel.
namespace tiller {
enum Kind { latch, toggle, selector, stickY, stickX, springToggle, springLever, dial, momentary, page, fixed };
struct Control {
  const char *key, *name, *help;
  Kind kind;
  unsigned frames;
};
inline constexpr Control controls[] = {
    {"stop", "Emergency Stop", "Clic para pulsar o liberar la parada local.", latch, 7},
    {"dc", "DC Lights", "Clic o arrastre hacia ON / OFF.", toggle, 9},
    {"speed", "Aerial Speed", "Clic para avanzar. Clic derecho para retroceder.", selector, 17},
    {"ladder", "Ladder Illumination", "Clic o arrastre hacia ON / OFF.", toggle, 9},
    {"hydraulic", "Emergency Hydraulic Power", "Mantener pulsado para activar el respaldo local.", springToggle, 9},
    {"pattern", "Nozzle Control / Patron", "Mantener y arrastrar: chorro recto arriba, niebla abajo.", springLever, 17},
    {"monitorTurn", "Nozzle Control / Giro", "Mantener y arrastrar: derecha arriba, izquierda abajo.", springLever, 17},
    {"monitorLift", "Nozzle Control / Elevacion", "Mantener y arrastrar: bajar arriba, subir abajo.", springLever, 17},
    {"extend", "Joystick / Extension", "Mantener y arrastrar: extender / retraer.", stickY, 65},
    {"turn", "Joystick / Giro", "Mantener y arrastrar: izquierda / derecha.", stickX, 65},
    {"lift", "Joystick / Elevacion", "Mantener y arrastrar: bajar arriba, subir abajo.", stickY, 65},
    {"page1", "Pantalla / Posicion", "Abre la pagina de posicion.", page, 7},
    {"page2", "Pantalla / Escala", "Abre la pagina de mandos de la escala.", page, 7},
    {"page3", "Pantalla / Monitor", "Abre la pagina de mandos del monitor.", page, 7},
    {"page4", "Pantalla / Intercom", "Abre la pagina de comunicaciones.", page, 7},
    {"page5", "Pantalla / Sistema", "Abre la pagina de indicadores.", page, 7},
    {"volume", "Volume", "Mantener y arrastrar para ajustar el volumen local.", dial, 25},
    {"talk", "Talk", "Mantener pulsado para activar el indicador local de voz.", momentary, 7},
    {"speaker", "Altavoz", "Salida del intercomunicador de la consola.", fixed, 0},
};
inline bool centered(Kind kind) {
  return kind == stickX || kind == stickY || kind == springLever;
}
inline bool heldOnly(Kind kind) {
  return kind == springToggle || kind == momentary || kind == page;
}
inline constexpr int speed = 2, firstPage = 11, volume = 16, talk = 17;
inline constexpr const char *speedNames[] = {"SLOW", "NORMAL", "FAST"};
using Rect = std::array<float, 4>;
struct Sprite {
  Rect hit{}, rect{};
  std::vector<PanelImage> frames;
};
struct Assets {
  PanelImage base;
  std::array<Sprite, std::size(controls)> sprites;
  std::array<std::array<float, 2>, 4> lcd{};
};
inline std::unique_ptr<Assets> assets;
inline ULONGLONG retry = 0;

inline bool load() {
  if (assets)
    return true;
  const auto now = GetTickCount64();
  if (now < retry || !panelMedium || !panelSemiBold || !device)
    return false;
  retry = now + 5000;
  const S folder = "Resources/Apparatus/Blender544/";
  std::ifstream file(root + folder + "tiller-544.json");
  if (!file)
    return false;
  const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory *factory = nullptr;
  if (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE)
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                     IID_IWICImagingFactory, reinterpret_cast<void **>(&factory));
  if (factory) {
    try {
      auto panel = std::make_unique<Assets>();
      const auto config = J::parse(file);
      const std::array<apparatusLabels::Atlas, 2> atlases{};
      const auto image = [&](PanelImage &texture, const S &name) {
        if (!texture.load(folder + name + ".png", *factory, atlases))
          throw std::runtime_error("Tiller panel image unavailable");
      };
      image(panel->base, "base");
      const auto width = panel->base.width, height = panel->base.height;
      const auto valid = [&](Rect box) {
        return box[0] >= 0 && box[1] >= 0 && box[0] < box[2] && box[1] < box[3] &&
               box[2] <= width && box[3] <= height;
      };
      if (config.at("schema") != 2 || config.at("width") != width || config.at("height") != height)
        throw std::runtime_error("Tiller panel dimensions");
      panel->lcd = config.at("lcd").get<decltype(panel->lcd)>();
      for (auto point : panel->lcd)
        if (!(point[0] >= 0 && point[0] <= width && point[1] >= 0 && point[1] <= height))
          throw std::runtime_error("Tiller LCD position");
      for (unsigned i = 0; i < std::size(controls); ++i) {
        const auto &control = controls[i];
        const auto &entry = config.at("controls").at(control.key);
        auto &sprite = panel->sprites[i];
        sprite.hit = entry.at("hit").get<Rect>();
        if (!valid(sprite.hit) || entry.at("count") != control.frames)
          throw std::runtime_error("Tiller control profile");
        if (!control.frames)
          continue;
        sprite.rect = entry.at("rect").get<Rect>();
        if (!valid(sprite.rect))
          throw std::runtime_error("Tiller frame bounds");
        sprite.frames.reserve(control.frames);
        for (unsigned frame = 0; frame < control.frames; ++frame) {
          sprite.frames.emplace_back();
          image(sprite.frames.back(), S(control.key) + "-" + std::to_string(frame));
          const auto &texture = sprite.frames.back();
          if (texture.width != sprite.rect[2] - sprite.rect[0] ||
              texture.height != sprite.rect[3] - sprite.rect[1])
            throw std::runtime_error("Tiller frame dimensions");
        }
      }
      assets = std::move(panel);
    } catch (const std::exception &) {
      // A partially installed profile cannot capture input.
    }
    factory->Release();
  }
  if (SUCCEEDED(apartment))
    CoUninitialize();
  return assets != nullptr;
}

#include "interaction_544.h"

struct Session {
  std::array<float, std::size(controls)> target{}, pose{};
  float zoom = 1, zoomGoal = 1, x = 0, y = 0, goalX = 0, goalY = 0, fade = 0, fit = 0;
  ImVec2 start{};
  float startValue = 0, dragTravel = 1;
  bool panning = false;
  int held = -1, pageIndex = 0, speedIndex = 1;
  Session() {
    for (unsigned i = 0; i < std::size(controls); ++i)
      if (centered(controls[i].kind))
        target[i] = .5f;
    target[speed] = target[volume] = .5f;
    pose = target;
  }
};
inline Session ui;
inline void *opened = nullptr, *hold = nullptr;
inline void *openedClump = nullptr, *holdClump = nullptr;
inline ULONGLONG holdAt = 0;
inline bool waitForKeyUp = false;

inline void close() {
  if (opened && apparatusOwns)
    releaseCAD();
  opened = nullptr;
  hold = nullptr;
  ui.held = -1;
  ui.panning = false;
  for (unsigned i = 0; i < std::size(controls); ++i) {
    if (centered(controls[i].kind))
      ui.target[i] = .5f;
    if (heldOnly(controls[i].kind))
      ui.target[i] = 0;
  }
}

template<class Point>
inline void display(ImDrawList &draw, Point point) {
  const auto &q = assets->lcd;
  const auto a = point({q[0][0], q[0][1]}), b = point({q[1][0], q[1][1]});
  const auto c = point({q[2][0], q[2][1]}), d = point({q[3][0], q[3][1]});
  draw.AddQuadFilled(a, b, c, d, panelColor(14, 24, 29, ui.fade));
  const auto first = draw.VtxBuffer.Size;
  const auto text = [&](float x, float y, float size, const S &label, bool heading = false) {
    panelText(draw, heading ? panelSemiBold : panelMedium, size, {x, y},
              heading ? panelColor(158,221,232,ui.fade) : panelColor(236,243,244,ui.fade), label);
  };
  const auto status = [](float value) { return value > .5f ? "ACTIVO" : "INACTIVO"; };
  const auto axis = [](float value, const char *negative, const char *positive) {
    return value < .43f ? negative : value > .57f ? positive : "NEUTRAL";
  };
  static constexpr const char *pages[] = {"POSICION", "ESCALA", "MONITOR", "INTERCOM", "SISTEMA"};
  text(16, 12, 19, "SIMULACION", true);
  text(296, 12, 19, pages[ui.pageIndex], true);
  draw.AddLine({16,42},{424,42},panelColor(97,156,168,ui.fade),2);
  std::array<S,3> rows;
  switch (ui.pageIndex) {
  case 0: rows = {"ELEVACION       --", "EXTENSION       --", "ROTACION         --"}; break;
  case 1: rows = {S("EXTENSION   ") + axis(ui.target[8],"RETRAER","EXTENDER"),
                  S("GIRO             ") + axis(ui.target[9],"IZQUIERDA","DERECHA"),
                  S("ELEVACION   ") + axis(ui.target[10],"SUBIR","BAJAR")}; break;
  case 2: rows = {S("PATRON        ") + axis(ui.target[5],"NIEBLA","CHORRO"),
                  S("GIRO             ") + axis(ui.target[6],"IZQUIERDA","DERECHA"),
                  S("ELEVACION   ") + axis(ui.target[7],"SUBIR","BAJAR")}; break;
  case 3: rows = {"VOLUMEN " + std::to_string(int(ui.target[volume] * 100 + .5f)) + "%",
                  S("TALK   ") + status(ui.target[talk]), "INTERCOM LOCAL"}; break;
  default: rows = {S("PARADA      ") + status(ui.target[0]), S("LUCES DC  ") + status(ui.target[1]),
                   S("LUZ ESCALA   ") + status(ui.target[3])}; break;
  }
  for (unsigned i = 0; i < rows.size(); ++i)
    text(16, 54.f + i*31, 23, rows[i]);
  text(16, 158, 18, S("VELOCIDAD  ") + speedNames[ui.speedIndex], true);
  text(231, 158, 18, ui.target[4] > .5f ? "RESPALDO ACTIVO" : "MODO LOCAL", true);
  // Fit text and indicators to the LCD's original orthographic quad.
  for (int i = first; i < draw.VtxBuffer.Size; ++i) {
    auto &p = draw.VtxBuffer[i].pos;
    const float x = p.x / 440, y = p.y / 190;
    p = {a.x + (b.x-a.x)*x + (d.x-a.x)*y, a.y + (b.y-a.y)*x + (d.y-a.y)*y};
  }
}

inline void draw(bool live) {
  if (!assets || (!live && ui.fade < .01f))
    return;
  const auto &io = I::GetIO();
  const auto screen = io.DisplaySize, mouse = io.MousePos;
  const auto width = float(assets->base.width), height = float(assets->base.height);
  const float dt = frameSeconds(), fit = pumpPanel::fit(screen.x,screen.y,width,height);
  ui.fade = pumpPanel::approach(ui.fade, live ? 1.f : 0.f, dt, live ? 23.f : 17.f);
  if (ui.fit > 0 && fit != ui.fit) {
    const float ratio = fit / ui.fit;
    ui.x *= ratio; ui.y *= ratio; ui.goalX *= ratio; ui.goalY *= ratio;
  }
  ui.fit = fit;
  if (live && ui.held < 0 && io.MouseWheel != 0)
    zoomPanelAt(io.MouseWheel,mouse,screen,ui.zoomGoal,ui.goalX,ui.goalY);
  if (live && ui.held < 0 && I::IsMouseClicked(ImGuiMouseButton_Middle))
    ui.panning = true;
  ui.panning = live && ui.panning && I::IsMouseDown(ImGuiMouseButton_Middle);
  if (ui.panning) {
    ui.goalX += io.MouseDelta.x;
    ui.goalY += io.MouseDelta.y;
  }
  easePanelView(width,height,fit,screen,dt,ui.panning,ui.zoomGoal,ui.goalX,ui.goalY,ui.zoom,ui.x,ui.y);
  const float scale = fit * ui.zoom;
  if (!(scale > 0))
    return;
  const ImVec2 offset{(screen.x-width*scale)*.5f+ui.x,
                      (screen.y-height*scale)*.5f+ui.y+(1-ui.fade)*12};
  const auto point = [&](ImVec2 p) { return ImVec2(offset.x+p.x*scale,offset.y+p.y*scale); };
  const ImVec2 local{(mouse.x-offset.x)/scale,(mouse.y-offset.y)/scale};
  const float settingsScale = std::clamp(screen.y/900.f,.75f,1.4f);
  const auto settingRect = [&](float left, float right) {
    return Rect{left*settingsScale, 12*settingsScale, right*settingsScale, 46*settingsScale};
  };
  const auto background = settingRect(12,150);
  const auto opacity = settingRect(156,310);
  const auto inside = [&](Rect box) {
    return mouse.x >= box[0] && mouse.x <= box[2] && mouse.y >= box[1] && mouse.y <= box[3];
  };
  const bool overSettings = inside(background) || (!panelBackground && inside(opacity));
  if (live && ui.held < 0 && !ui.panning && I::IsMouseClicked(0)) {
    if (inside(background)) {
      panelBackground = !panelBackground;
      savePanelSetting("Background",panelBackground);
    } else if (!panelBackground && inside(opacity)) {
      panelDimming = std::lround(100*(mouse.x-opacity[0])/(opacity[2]-opacity[0]));
      savePanelSetting("Dimming",panelDimming);
    }
  }
  int hovered = -1;
  if (live && !ui.panning && !overSettings)
    for (unsigned i = 0; i < std::size(controls); ++i) {
      const auto &sprite = assets->sprites[i];
      const auto &hit = centered(controls[i].kind) && controls[i].kind != springLever ? sprite.rect : sprite.hit;
      if (local.x >= hit[0] && local.x <= hit[2] && local.y >= hit[1] && local.y <= hit[3])
        hovered = int(i);
    }
  if (hovered >= 0 && ui.held < 0) {
    const auto kind = controls[hovered].kind;
    const bool left = I::IsMouseClicked(0);
    if (left && kind == latch)
      ui.target[hovered] = 1 - ui.target[hovered];
    if (kind == selector && (left || I::IsMouseClicked(1))) {
      ui.speedIndex = std::clamp(ui.speedIndex + (left ? 1 : -1),0,2);
      ui.target[speed] = ui.speedIndex * .5f;
    }
    if (left && (centered(kind) || heldOnly(kind) || kind == dial || kind == toggle || kind == selector)) {
      if (kind == toggle)
        ui.target[hovered] = 1 - ui.target[hovered];
      ui.held = hovered;
      ui.start = mouse;
      ui.startValue = ui.target[hovered];
      // Capture the scale at press time so eased zoom and pan cannot move a held control.
      ui.dragTravel = (kind == springLever ? 32.f : 102.f) * scale;
      if (kind == page)
        ui.pageIndex = hovered - firstPage;
    }
  }
  if (ui.held >= 0) {
    const auto kind = controls[ui.held].kind;
    const bool down = live && I::IsMouseDown(0);
    const float travel = ui.dragTravel;
    const float delta = kind == stickX ? mouse.x-ui.start.x : ui.start.y-mouse.y;
    auto &target = ui.target[ui.held];
    if (centered(kind)) {
      const float position = std::clamp(.5f + delta / travel,0.f,1.f);
      target = !down ? .5f : kind == springLever ? std::round(position*2)*.5f : position;
    }
    if (kind == dial && down)
      target = std::clamp(ui.startValue+delta/(travel*2),0.f,1.f);
    if (kind == toggle && down && std::abs(delta) > travel*.13f)
      target = delta > 0 ? 1.f : 0.f;
    if (kind == selector && down && std::abs(delta) > travel*.13f) {
      ui.speedIndex = std::clamp(int(std::lround(ui.startValue*2 + delta/(travel*.28f))),0,2);
      target = ui.speedIndex*.5f;
    }
    if (heldOnly(kind))
      target = down ? 1.f : 0.f;
    if (!down)
      ui.held = -1;
  }
  auto &list = *I::GetForegroundDrawList();
  list.AddRectFilled({0,0},screen,panelBackground ? panelColor(0,0,0,ui.fade) :
                      panelColor(7,10,13,panelDimming*.01f*ui.fade));
  const auto image = [&](const PanelImage &sprite, Rect rect) {
    list.AddImage((ImTextureID)(intptr_t)sprite.texture,point({rect[0],rect[1]}),point({rect[2],rect[3]}),
                  {0,0},{1,1},panelColor(255,255,255,ui.fade));
  };
  image(assets->base,{0,0,width,height});
  display(list, point);
  for (unsigned i = 0; i < std::size(controls); ++i) {
    const auto &sprite = assets->sprites[i];
    if (sprite.frames.empty())
      continue;
    ui.pose[i] = pumpPanel::approach(ui.pose[i],ui.target[i],dt,22);
    const auto frame = std::lround(ui.pose[i] * (sprite.frames.size()-1));
    image(sprite.frames[frame],sprite.rect);
  }
  const auto setting = [&](Rect box, const S &label, float fill) {
    const ImVec2 a{box[0],box[1]}, b{box[2],box[3]};
    list.AddRectFilled(a,b,panelColor(14,22,29,.86f*ui.fade),5);
    if (fill > 0)
      list.AddRectFilled({a.x,b.y-3},{a.x+(b.x-a.x)*fill,b.y},panelColor(164,217,234,ui.fade));
    panelText(list,panelMedium,14*settingsScale,{a.x+9*settingsScale,a.y+8*settingsScale},
              panelColor(236,243,244,ui.fade),label);
  };
  setting(background,panelBackground ? "Fondo negro" : "Fondo del juego",0);
  if (!panelBackground)
    setting(opacity,"Opacidad " + std::to_string(panelDimming) + "%",panelDimming*.01f);
  const int focus = ui.held >= 0 ? ui.held : hovered;
  if (focus >= 0) {
    const auto &hit = assets->sprites[focus].hit;
    if (apparatusHighlight)
      list.AddRect(point({hit[0],hit[1]}),point({hit[2],hit[3]}),panelColor(164,217,234,.55f*ui.fade),4);
    const float fontScale = std::clamp(screen.y/900.f,.75f,1.4f);
    const float w = std::min(365*fontScale,screen.x-10), h = 62*fontScale;
    const ImVec2 a{std::clamp(mouse.x+16*fontScale,5.f,std::max(5.f,screen.x-w-5)),
                   std::clamp(mouse.y+17*fontScale,5.f,std::max(5.f,screen.y-h-5))};
    list.AddRectFilled(a,{a.x+w,a.y+h},panelColor(14,22,29,.98f*ui.fade),8*fontScale);
    panelText(list,panelSemiBold,14*fontScale,{a.x+12*fontScale,a.y+9*fontScale},
              panelColor(245,249,252,ui.fade),controls[focus].name);
    list.AddText(panelMedium,12*fontScale,{a.x+12*fontScale,a.y+32*fontScale},
                 panelColor(205,217,226,ui.fade),controls[focus].help,nullptr,w-24*fontScale);
  }
}

inline bool tick(BYTE *ped, ULONGLONG now, bool debug) {
  const auto matrix = ped ? at<Matrix *>(ped,0x14) : nullptr;
  const bool onFoot = matrix && at<float>(ped,0x540) > 0;
  const Vec player = onFoot ? matrix->position : Vec{};
  if (onFoot)
    scanNearby(player);
  else
    vehicles.clear();
  if (opened) {
    const auto it = vehicles.find(opened);
    const bool valid = it != vehicles.end() && it->second.clump == openedClump &&
                       !it->second.reason && !operatorZone(it->second.platform,player,it->second.profile.foot).blocked;
    if (debug)
      diagnostics(it == vehicles.end() ? nullptr : &it->second,player,
                  valid ? "Panel abierto" : "Fuera de la zona o vehiculo no disponible");
    if (!safe || !apparatusOwns || !valid) {
      close();
      resetHold();
    }
    draw(opened != nullptr);
    return true;
  }
  if (ui.fade >= .01f)
    draw(false);
  const bool key = (GetAsyncKeyState('E') & 0x8000) != 0;
  if (!key)
    waitForKeyUp = false;
  void *candidate = nullptr;
  const Vehicle *nearest = nullptr;
  float best = 100.f, nearestDistance = 100.f;
  const char *blocked = onFoot ? "Sin vehiculos cercanos" : "Jugador no disponible a pie";
  for (const auto &[car,vehicle] : vehicles) {
    const auto zone = operatorZone(vehicle.platform,player,vehicle.profile.foot);
    const float distance = vehicle.profile.name ? zone.distance :
                           std::sqrt(dot(player-vehicle.world.position,player-vehicle.world.position));
    if ((!nearest || (vehicle.profile.name && !nearest->profile.name) ||
         (bool(vehicle.profile.name) == bool(nearest->profile.name) && distance < nearestDistance))) {
      nearest = &vehicle;
      nearestDistance = distance;
      blocked = vehicle.reason ? vehicle.reason : zone.blocked;
    }
    if (!vehicle.reason && !zone.blocked && distance < best) {
      candidate = car;
      best = distance;
    }
  }
  SampFocus focus;
  if (candidate) {
    nearest = &vehicles.at(candidate);
    if (safe || !focus.sample() || focus.busy || focus.mode != 0)
      blocked = "Entrada ocupada o SA-MP no disponible";
    else if (!load())
      blocked = "Perfil visual Blender544 ausente, invalido o no cargado";
    else
      blocked = nullptr;
  }
  if (debug)
    diagnostics(nearest,player,blocked);
  if (!candidate || blocked) {
    hold = nullptr;
    return false;
  }
  const auto clump = vehicles.at(candidate).clump;
  const bool pressed = key && !waitForKeyUp;
  if (!pressed || hold != candidate || holdClump != clump) {
    hold = pressed ? candidate : nullptr;
    holdClump = clump;
    holdAt = now;
  }
  const float progress = pressed ? std::min(1.f,float(now-holdAt)/duration) : 0.f;
  drawPrompt(true,progress,true);
  if (progress >= 1) {
    waitForKeyUp = true;
    if (!claimInput())
      return true;
    apparatusOwns = true;
    opened = candidate;
    openedClump = clump;
    ui = Session{};
    resetHold();
  }
  return true;
}
} // namespace tiller
