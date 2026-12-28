#pragma once
// Included inside apparatusCad. The Tiller state is local to this panel.
namespace tiller {
enum Kind { latch, selector, stickY, stickX, dial, momentary, page, fixed };
struct Control {
  const char *key, *name, *help;
  Kind kind;
  unsigned frames;
};
inline constexpr Control controls[] = {
    {"stop", "Emergency Stop", "Clic para pulsar o liberar la parada local.", latch, 7},
    {"dc", "DC Lights", "Enciende o apaga las luces DC en el panel.", latch, 9},
    {"speed", "Aerial Speed", "Clic para avanzar. Clic derecho para retroceder.", selector, 17},
    {"ladder", "Ladder Illumination", "Enciende o apaga la iluminacion de la escala.", latch, 9},
    {"hydraulic", "Emergency Hydraulic Power", "Activa o desactiva el indicador local de respaldo.", latch, 9},
    {"pattern", "Nozzle Control / Patron", "Mantener y arrastrar: niebla / chorro recto.", stickY, 17},
    {"monitorTurn", "Nozzle Control / Giro", "Mantener y arrastrar: izquierda / derecha.", stickY, 17},
    {"monitorLift", "Nozzle Control / Elevacion", "Mantener y arrastrar: subir / bajar.", stickY, 17},
    {"extend", "Joystick / Extension", "Mantener y arrastrar: extender / retraer.", stickY, 25},
    {"turn", "Joystick / Giro", "Mantener y arrastrar: izquierda / derecha.", stickX, 25},
    {"lift", "Joystick / Elevacion", "Mantener y arrastrar: subir / bajar.", stickY, 25},
    {"page1", "Pantalla / Posicion", "Abre la pagina de posicion.", page, 7},
    {"page2", "Pantalla / Escala", "Abre la pagina de mandos de la escala.", page, 7},
    {"page3", "Pantalla / Monitor", "Abre la pagina de mandos del monitor.", page, 7},
    {"page4", "Pantalla / Intercom", "Abre la pagina de comunicaciones.", page, 7},
    {"page5", "Pantalla / Sistema", "Abre la pagina de indicadores.", page, 7},
    {"volume", "Volume", "Mantener y arrastrar para ajustar el volumen local.", dial, 25},
    {"talk", "Talk", "Mantener pulsado para activar el indicador local de voz.", momentary, 7},
    {"speaker", "Altavoz", "Salida del intercomunicador de la consola.", fixed, 0},
};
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
      if (config.at("width") != width || config.at("height") != height)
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

struct Vehicle {
  BYTE *root = nullptr, *turntable = nullptr, *console = nullptr;
  void *clump = nullptr;
  Matrix platform{};
  ULONGLONG seen = 0;
  bool stationary = false;
};
inline std::map<void *, Vehicle> vehicles;
inline BYTE *__cdecl findFrames(BYTE *frame, void *context) {
  auto &vehicle = *static_cast<Vehicle *>(context);
  const auto name = reinterpret_cast<char *(__cdecl *)(void *)>(0x72FB30)(frame);
  if (name && !strcmp(name, "cad_turn"))
    vehicle.turntable = frame;
  if (name && !strcmp(name, "cad_console"))
    vehicle.console = frame;
  reinterpret_cast<void *(__cdecl *)(void *, Callback, void *)>(0x7F0DC0)(frame, findFrames, context);
  return frame;
}
inline Matrix compose(const Matrix &parent, const Matrix &child) {
  return {parent.direction(child.right), 0, parent.direction(child.forward), 0,
          parent.direction(child.up), 0, parent.transform(child.position), 0};
}
inline void observe(void *car, void *clump, BYTE *rootFrame, Matrix world, ULONGLONG now) {
  auto &vehicle = vehicles[car];
  if (vehicle.root != rootFrame || vehicle.clump != clump || now - vehicle.seen > 1000) {
    vehicle = {};
    vehicle.root = rootFrame;
    vehicle.clump = clump;
    findFrames(rootFrame, &vehicle);
  }
  vehicle.seen = now;
  vehicle.stationary = false;
  if (!vehicle.console || !vehicle.turntable || at<BYTE *>(vehicle.console, 4) != vehicle.turntable)
    return;
  // RwFrame parent links carry the existing hitch and rear-base transforms.
  std::array<Matrix, 8> chain{};
  unsigned depth = 0;
  auto frame = vehicle.turntable;
  while (frame && frame != rootFrame && depth < chain.size()) {
    chain[depth++] = at<Matrix>(frame, 16);
    frame = at<BYTE *>(frame, 4);
  }
  if (frame != rootFrame)
    return;
  while (depth)
    world = compose(world, chain[--depth]);
  vehicle.platform = world;
  const Vec speed = at<Vec>(car, 0x44);
  vehicle.stationary = dot(speed, speed) < .0001f;
}
inline float distanceToConsole(const Vehicle &vehicle, BYTE *ped, ULONGLONG now) {
  const auto matrix = ped ? at<Matrix *>(ped, 0x14) : nullptr;
  if (!matrix || !(at<float>(ped, 0x540) > 0) || !vehicle.stationary || now - vehicle.seen > 450)
    return -1;
  // ray cast on cad_base facing cad_console, in cad_turn local space.
  constexpr Vec deck{-1.16f, -.15f, .116025f};
  const auto delta = matrix->position - vehicle.platform.transform(deck);
  const float x = dot(delta, vehicle.platform.right), y = dot(delta, vehicle.platform.forward);
  const float z = dot(delta, vehicle.platform.up);
  const float range = x*x + y*y;
  // The existing firela collision roof is 0.347 m below the visible deck.
  // Include the standing ped origin at both surfaces, inside the deck footprint.
  return range <= .27f*.27f && z >= .48f && z <= 1.22f ? range : -1.f;
}

struct Session {
  std::array<float, std::size(controls)> target{}, pose{};
  float zoom = 1, zoomGoal = 1, x = 0, y = 0, goalX = 0, goalY = 0, fade = 0, fit = 0;
  ImVec2 start{};
  float startValue = 0;
  bool panning = false;
  int held = -1, pageIndex = 0, speedIndex = 1;
  Session() {
    for (unsigned i = 0; i < std::size(controls); ++i)
      if (controls[i].kind == stickY || controls[i].kind == stickX)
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
    if (controls[i].kind == stickX || controls[i].kind == stickY)
      ui.target[i] = .5f;
    if (controls[i].kind == momentary || controls[i].kind == page)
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
                  S("ELEVACION   ") + axis(ui.target[10],"BAJAR","SUBIR")}; break;
  case 2: rows = {S("PATRON        ") + axis(ui.target[5],"CHORRO","NIEBLA"),
                  S("GIRO             ") + axis(ui.target[6],"DERECHA","IZQUIERDA"),
                  S("ELEVACION   ") + axis(ui.target[7],"BAJAR","SUBIR")}; break;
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
  int hovered = -1;
  if (live && !ui.panning)
    for (unsigned i = 0; i < std::size(controls); ++i) {
      const auto &hit = assets->sprites[i].hit;
      if (local.x >= hit[0] && local.x <= hit[2] && local.y >= hit[1] && local.y <= hit[3])
        hovered = int(i);
    }
  if (hovered >= 0 && ui.held < 0) {
    const auto kind = controls[hovered].kind;
    const bool left = I::IsMouseClicked(0);
    if (left && kind == latch)
      ui.target[hovered] = 1 - ui.target[hovered];
    if (kind == selector && (left || I::IsMouseClicked(1))) {
      ui.speedIndex = (ui.speedIndex + (left ? 1 : 2)) % 3;
      ui.target[speed] = ui.speedIndex * .5f;
    }
    if (left && (kind == stickX || kind == stickY || kind == dial || kind == momentary || kind == page)) {
      ui.held = hovered;
      ui.start = mouse;
      ui.startValue = ui.target[hovered];
      if (kind == page)
        ui.pageIndex = hovered - firstPage;
    }
  }
  if (ui.held >= 0) {
    const auto kind = controls[ui.held].kind;
    const bool down = live && I::IsMouseDown(0);
    const float travel = std::max(30.f, 102.f * scale);
    auto &target = ui.target[ui.held];
    if (kind == stickX || kind == stickY)
      target = down ? std::clamp(.5f + (kind == stickX ? mouse.x-ui.start.x : ui.start.y-mouse.y) / travel,0.f,1.f) : .5f;
    if (kind == dial && down)
      target = std::clamp(ui.startValue+(ui.start.y-mouse.y)/(travel*2),0.f,1.f);
    if (kind == momentary || kind == page)
      target = down ? 1.f : 0.f;
    if (!down)
      ui.held = -1;
  }
  auto &list = *I::GetForegroundDrawList();
  list.AddRectFilled({0,0},screen,panelColor(0,0,0,ui.fade));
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

inline bool tick(BYTE *ped, ULONGLONG now) {
  if (opened) {
    const auto it = vehicles.find(opened);
    if (!safe || !apparatusOwns || it == vehicles.end() || it->second.clump != openedClump ||
        distanceToConsole(it->second,ped,now) < 0) {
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
  float best = 1.f;
  if (ped && !safe)
    for (const auto &[car, vehicle] : vehicles) {
      const float distance = distanceToConsole(vehicle,ped,now);
      if (distance >= 0 && distance < best) {
        candidate = car;
        best = distance;
      }
    }
  SampFocus focus;
  if (!candidate || !focus.sample() || focus.busy || focus.mode != 0 || !load()) {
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
