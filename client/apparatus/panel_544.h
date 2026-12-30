#pragma once
// Included inside apparatusCad.
namespace tiller {
inline constexpr int grid = 25, gridRadius = (grid-1)/2, gridCenter = (grid*grid)/2;
enum Kind { latch, toggle, selector, joystick, detent, dial, momentary, page, fixed };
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
    {"hydraulic", "Emergency Hydraulic Power", "Clic o arrastre vertical: ON arriba, OFF abajo.", detent, 9},
    {"pattern", "Nozzle Control / Patron", "Clic o arrastre vertical: STREAM arriba, FOG abajo.", detent, 17},
    {"monitorTurn", "Nozzle Control / Giro", "Clic o arrastre vertical: RIGHT arriba, LEFT abajo.", detent, 17},
    {"monitorLift", "Nozzle Control / Elevacion", "Clic o arrastre vertical: LOWER arriba, RAISE abajo.", detent, 17},
    {"extend", "Joystick / Extension", "Arrastra en cualquier direccion. Doble clic para retornar.", joystick, grid*grid},
    {"turn", "Joystick / Giro", "Arrastra en cualquier direccion. Doble clic para retornar.", joystick, grid*grid},
    {"lift", "Joystick / Elevacion", "Arrastra en cualquier direccion. Doble clic para retornar. Alinea primero la plataforma.", joystick, grid*grid},
    {"page1", "Pantalla / Extension", "Muestra la longitud y extension de la escala.", page, 7},
    {"page2", "Pantalla / Giro", "Muestra el angulo de giro de la plataforma.", page, 7},
    {"page3", "Pantalla / Elevacion", "Muestra el angulo de elevacion de la escala.", page, 7},
    {"page4", "Pantalla / Sistema", "Muestra velocidad, luces, parada y respaldo.", page, 7},
    {"page5", "Pantalla / Nozzle", "Muestra la posicion de los interruptores del monitor.", page, 7},
    {"volume", "Volume", "Mantener y arrastrar para ajustar el volumen local.", dial, 25},
    {"talk", "Talk", "Mantener pulsado para activar el indicador local de voz.", momentary, 7},
    {"speaker", "Altavoz", "Salida del intercomunicador de la consola.", fixed, 0},
};
inline bool heldOnly(Kind kind) {
  return kind == momentary || kind == page;
}
inline constexpr int speed = 2, firstStick = 8, firstPage = 11, volume = 16, talk = 17;
inline constexpr const char *speedNames[] = {"SLOW", "NORMAL", "FAST"};
inline constexpr char assetFolder[] = "Resources/Apparatus/Blender544/";
using Rect = std::array<float, 4>;
struct StickFrame {
  Rect rect{};
  std::array<float, 2> grip{};
};
struct CachedFrame {
  std::unique_ptr<PanelImage> image;
  unsigned frame = 0;
  ULONGLONG used = 0;
};
struct Sprite {
  Rect hit{}, rect{};
  std::vector<PanelImage> frames;
  std::vector<StickFrame> samples;
  std::array<float, 2> pivot{};
  std::array<CachedFrame, 12> cache;
  unsigned lastFrame = gridCenter;
};
struct Assets {
  PanelImage base;
  std::array<Sprite, std::size(controls)> sprites;
  std::array<std::array<float, 2>, 4> lcd{};
};
inline std::unique_ptr<Assets> assets;
inline ULONGLONG retry = 0, cacheClock = 0;

struct Imaging {
  HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory *factory = nullptr;
  Imaging() {
    if (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE)
      CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                       IID_IWICImagingFactory, reinterpret_cast<void **>(&factory));
  }
  ~Imaging() {
    if (factory)
      factory->Release();
    if (SUCCEEDED(apartment))
      CoUninitialize();
  }
};

inline bool loadImage(PanelImage &image, IWICImagingFactory &factory, const S &name) {
  const std::array<apparatusLabels::Atlas, 2> atlases{};
  return image.load(S(assetFolder) + name + ".png", factory, atlases);
}

inline bool matchingSize(const PanelImage &image, Rect rect) {
  return image.width == rect[2] - rect[0] && image.height == rect[3] - rect[1];
}

inline bool loadStickImage(CachedFrame &slot, const Sprite &sprite, const Control &control,
                           unsigned frame, IWICImagingFactory &factory) {
  auto image = std::make_unique<PanelImage>();
  if (!loadImage(*image, factory, S(control.key) + "-" + std::to_string(frame)) ||
      !matchingSize(*image, sprite.samples[frame].rect))
    return false;
  slot = {std::move(image), frame, ++cacheClock};
  return true;
}

inline const CachedFrame &stickImage(Sprite &sprite, const Control &control, unsigned frame) {
  auto oldest = sprite.cache.begin();
  for (auto it = sprite.cache.begin(); it != sprite.cache.end(); ++it) {
    if (it->image && it->frame == frame) {
      it->used = ++cacheClock;
      sprite.lastFrame = frame;
      return *it;
    }
    if (it->used < oldest->used)
      oldest = it;
  }
  const Imaging imaging;
  if (imaging.factory && loadStickImage(*oldest, sprite, control, frame, *imaging.factory)) {
    sprite.lastFrame = frame;
    return *oldest;
  }
  return *std::find_if(sprite.cache.begin(), sprite.cache.end(), [&](const CachedFrame &entry) {
    return entry.image && entry.frame == sprite.lastFrame;
  });
}

inline bool load() {
  if (assets)
    return true;
  const auto now = GetTickCount64();
  if (now < retry || !panelMedium || !panelSemiBold || !device)
    return false;
  retry = now + 5000;
  const S folder = root + assetFolder;
  std::ifstream file(folder + "tiller-544.json");
  if (!file)
    return false;
  const Imaging imaging;
  if (imaging.factory) {
    try {
      auto panel = std::make_unique<Assets>();
      const auto config = J::parse(file);
      const auto image = [&](PanelImage &texture, const S &name) {
        if (!loadImage(texture, *imaging.factory, name))
          throw std::runtime_error("Tiller panel image unavailable");
      };
      image(panel->base, "base");
      const auto width = panel->base.width, height = panel->base.height;
      const auto valid = [&](Rect box) {
        return box[0] >= 0 && box[1] >= 0 && box[0] < box[2] && box[1] < box[3] &&
               box[2] <= width && box[3] <= height;
      };
      if (config.at("schema") != 3 || config.at("width") != width || config.at("height") != height)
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
        if (control.kind == joystick) {
          const auto &samples = entry.at("frames");
          if (entry.at("grid") != grid || !samples.is_array() || samples.size() != control.frames)
            throw std::runtime_error("Tiller joystick grid");
          sprite.pivot = entry.at("pivot").get<decltype(sprite.pivot)>();
          sprite.samples.reserve(control.frames);
          for (unsigned frame = 0; frame < control.frames; ++frame) {
            StickFrame sample{samples[frame].at("rect").get<Rect>(),
                              samples[frame].at("grip").get<std::array<float, 2>>()};
            if (!valid(sample.rect) || !(sample.grip[0] >= sample.rect[0] && sample.grip[0] <= sample.rect[2] &&
                sample.grip[1] >= sample.rect[1] && sample.grip[1] <= sample.rect[3]) ||
                !std::filesystem::is_regular_file(folder + control.key + "-" + std::to_string(frame) + ".png"))
              throw std::runtime_error("Tiller joystick frame");
            sprite.samples.push_back(sample);
          }
          if (!(sprite.pivot[0] >= sprite.rect[0] && sprite.pivot[0] <= sprite.rect[2] &&
                sprite.pivot[1] >= sprite.rect[1] && sprite.pivot[1] <= sprite.rect[3]) ||
              !loadStickImage(sprite.cache[0], sprite, control, gridCenter, *imaging.factory))
            throw std::runtime_error("Tiller joystick neutral frame");
          continue;
        }
        sprite.frames.reserve(control.frames);
        for (unsigned frame = 0; frame < control.frames; ++frame) {
          sprite.frames.emplace_back();
          image(sprite.frames.back(), S(control.key) + "-" + std::to_string(frame));
          const auto &texture = sprite.frames.back();
          if (!matchingSize(texture, sprite.rect))
            throw std::runtime_error("Tiller frame dimensions");
        }
      }
      assets = std::move(panel);
    } catch (const std::exception &) {
      // A partially installed profile cannot capture input.
    }
  }
  return assets != nullptr;
}

#include "interaction_544.h"
#include "sync_544.h"

// Retained positions are separate from commands armed by an active drag.
struct Positions {
  std::array<float, std::size(controls)> target{};
  std::array<ImVec2, 3> axes{};
  int speedIndex = 1;
  Positions() { target[speed] = target[volume] = .5f; }
};

struct Session : Positions {
  ULONGLONG interlockUntil = 0;
  std::array<float, std::size(controls)> pose{};
  std::array<ImVec2, 3> stickPose{};
  float zoom = 1, zoomGoal = 1, x = 0, y = 0, goalX = 0, goalY = 0, fade = 0, fit = 0;
  ImVec2 start{}, startAxes{};
  float startValue = 0, dragTravel = 1;
  bool panning = false, dragged = false, returnPress = false;
  int held = -1, pageIndex = 0;
  aerial544::Return automatic;
  explicit Session(const Positions &positions = {})
      : Positions(positions), pose(target), stickPose(axes) {}
};
inline Session ui;
struct VehiclePositions {
  BYTE *root = nullptr;
  BYTE *clump = nullptr;
  BYTE generation = 0;
  Positions positions;
};
inline std::map<void *, VehiclePositions> retained;
enum class PanelState { Closed, Open, Minimized };
inline PanelState panelState = PanelState::Closed;
inline void *opened = nullptr, *hold = nullptr;
inline void *openedClump = nullptr, *holdClump = nullptr;
inline ULONGLONG holdAt = 0;
inline bool waitForKeyUp = false;

inline void restorePositions(void *car, const Vehicle &vehicle) {
  auto &entry = retained[car];
  if (entry.root != vehicle.root || entry.clump != vehicle.clump || entry.generation != vehicle.generation)
    entry = {vehicle.root, vehicle.clump, vehicle.generation, {}};
  ui = Session(entry.positions);
}

inline void stopCommands() {
  ui.automatic = {};
  ui.held = -1;
  ui.panning = false;
  ui.returnPress = false;
  for (unsigned i = 0; i < std::size(controls); ++i)
    if (heldOnly(controls[i].kind))
      ui.target[i] = 0;
}

inline void close() {
  if (panelState == PanelState::Open && apparatusOwns)
    releaseCAD();
  stopCommands();
  panelState = PanelState::Closed;
  if (opened)
    retained.at(opened).positions = ui;
  opened = nullptr;
  hold = nullptr;
}

inline ImVec2 circular(ImVec2 axes) {
  const float magnitude = std::hypot(axes.x, axes.y);
  return magnitude > 1 ? ImVec2(axes.x/magnitude, axes.y/magnitude) : axes;
}

inline ImVec2 samplePoint(ImVec2 axes) {
  return {(axes.x+1)*gridRadius, (axes.y+1)*gridRadius};
}

inline unsigned sampleIndex(ImVec2 axes) {
  const auto point = samplePoint(axes);
  return unsigned(std::lround(point.y))*grid + unsigned(std::lround(point.x));
}

inline ImVec2 projectedGrip(const Sprite &sprite, ImVec2 axes) {
  const auto q = samplePoint(axes);
  const int left = std::min(grid-2,int(q.x)), bottom = std::min(grid-2,int(q.y));
  const auto xy = [&](int x, int y) { return sprite.samples[y*grid+x].grip; };
  const auto a = xy(left,bottom), b = xy(left+1,bottom), c = xy(left,bottom+1), d = xy(left+1,bottom+1);
  const auto mix = [](float start, float end, float t) { return start + (end-start)*t; };
  return {mix(mix(a[0],b[0],q.x-left),mix(c[0],d[0],q.x-left),q.y-bottom),
          mix(mix(a[1],b[1],q.x-left),mix(c[1],d[1],q.x-left),q.y-bottom)};
}

template<class Point>
inline void display(ImDrawList &draw, Point point, const Vehicle *vehicle) {
  const auto &q = assets->lcd;
  const auto a = point({q[0][0], q[0][1]}), b = point({q[1][0], q[1][1]});
  const auto c = point({q[2][0], q[2][1]}), d = point({q[3][0], q[3][1]});
  draw.AddQuadFilled(a, b, c, d, panelColor(14, 24, 29, ui.fade));
  const auto first = draw.VtxBuffer.Size;
  const auto text = [&](float x, float y, float size, const S &label, bool heading = false) {
    panelText(draw, heading ? panelSemiBold : panelMedium, size, {x, y},
              heading ? panelColor(158,221,232,ui.fade) : panelColor(236,243,244,ui.fade), label);
  };
  const auto status = [](float value) { return value > .5f ? "ON" : "OFF"; };
  const auto pair = [&](float value, const char *lower, const char *upper) {
    return value > .5f ? upper : lower;
  };
  static constexpr const char *pages[] = {"EXTENSION", "GIRO", "ELEVACION", "SISTEMA", "NOZZLE"};
  static constexpr const char *tabs[] = {"EXT", "GIRO", "ELEV", "SIS", "NOZ"};
  text(16, 12, 21, pages[ui.pageIndex], true);
  text(243, 13, 17, "PIERCE AERIAL", true);
  draw.AddLine({16,39},{424,39},panelColor(97,156,168,ui.fade),2);
  if (ui.pageIndex < 3) {
    if (vehicle && vehicle->poweredAerial) {
      const auto &motion = vehicle->motion;
      char values[60];
      if (ui.pageIndex == 0)
        std::snprintf(values,sizeof(values),"%.2f m    %.0f%%",motion.length(),motion.extension*100);
      else if (ui.pageIndex == 1)
        std::snprintf(values,sizeof(values),"%+.1f deg",motion.rotation);
      else
        std::snprintf(values,sizeof(values),"%.1f deg",motion.elevation+aerial544::stowedElevation);
      text(16, 47, 25, values);
      constexpr const char *direction[3][2] = {{"RETRACT","EXTEND"},{"LEFT","RIGHT"},{"LOWER","RAISE"}};
      const int moving = motion.movement[ui.pageIndex];
      text(16, 83, 20, moving ? direction[ui.pageIndex][moving > 0] : "HOLD");
      if (ui.pageIndex == 0) {
        draw.AddRectFilled({16,115},{424,126},panelColor(42,64,70,ui.fade));
        if (motion.extension > 0)
          draw.AddRectFilled({16,115},{16+408*motion.extension,126},panelColor(158,221,232,ui.fade));
      }
    } else {
      text(16, 49, 22, "AEROESCALA NO DISPONIBLE");
    }
    text(16, 137, 16, S(speedNames[ui.speedIndex]) + "   |   EMERG STOP " + status(ui.target[0]));
  } else if (ui.pageIndex == 3) {
    text(16, 49, 22, S("AERIAL SPEED   ") + speedNames[ui.speedIndex]);
    text(16, 79, 18, S("EMERG STOP   ") + status(ui.target[0]));
    text(233, 79, 18, S("HYD POWER   ") + status(ui.target[4]));
    text(16, 109, 18, S("DC LIGHTS   ") + status(ui.target[1]));
    text(233, 109, 18, S("LADDER ILUM  ") + status(ui.target[3]));
  } else {
    text(16, 48, 22, S("PATRON      ") + pair(ui.target[5],"FOG","STREAM"));
    text(16, 76, 22, S("GIRO           ") + pair(ui.target[6],"LEFT","RIGHT"));
    text(16, 104, 22, S("ELEVACION  ") + pair(ui.target[7],"RAISE","LOWER"));
    text(16, 135, 17, "VOL " + std::to_string(int(ui.target[volume]*100+.5f)) +
         "%       TALK " + status(ui.target[talk]));
  }
  draw.AddLine({16,159},{424,159},panelColor(97,156,168,ui.fade),2);
  for (int i = 0; i < 5; ++i)
    text(20.f + 85.f*i, 167, 17, tabs[i], i == ui.pageIndex);
  // Fit text and indicators to the LCD's original orthographic quad.
  for (int i = first; i < draw.VtxBuffer.Size; ++i) {
    auto &p = draw.VtxBuffer[i].pos;
    const float x = p.x / 440, y = p.y / 190;
    p = {a.x + (b.x-a.x)*x + (d.x-a.x)*y, a.y + (b.y-a.y)*x + (d.y-a.y)*y};
  }
}

inline void draw(bool live, Vehicle *vehicle = nullptr) {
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
  const Rect minimize{screen.x-46*settingsScale,12*settingsScale,
                      screen.x-12*settingsScale,46*settingsScale};
  if (live && inside(minimize) && I::IsMouseClicked(0)) {
    stopCommands();
    vehicle->motion.movement = {};
    panelState = PanelState::Minimized;
    waitForKeyUp = true;
    releaseCAD();
    return;
  }
  const bool overSettings = inside(minimize) || inside(background) || (!panelBackground && inside(opacity));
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
  float nearest = std::numeric_limits<float>::infinity();
  if (live && !io.AppFocusLost && !ui.panning && !overSettings)
    for (unsigned i = 0; i < std::size(controls); ++i) {
      const auto &sprite = assets->sprites[i];
      const bool stick = controls[i].kind == joystick;
      const auto grip = stick ? projectedGrip(sprite, ui.stickPose[i-firstStick]) : ImVec2{};
      const auto &hit = stick ? sprite.samples[sampleIndex(ui.stickPose[i-firstStick])].rect :
                        controls[i].kind == detent ? sprite.rect : sprite.hit;
      const float padding = stick ? 12.f : 0.f;
      if (local.x >= hit[0]-padding && local.x <= hit[2]+padding &&
          local.y >= hit[1]-padding && local.y <= hit[3]+padding) {
        const float distance = stick ? std::hypot(local.x-grip.x,local.y-grip.y) : 0.f;
        if (distance < nearest) {
          hovered = int(i);
          nearest = distance;
        }
      }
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
    if (left && (kind == joystick || kind == detent || heldOnly(kind) ||
                 kind == dial || kind == toggle || kind == selector)) {
      ui.returnPress = kind == joystick && I::IsMouseDoubleClicked(0);
      if (kind == toggle)
        ui.target[hovered] = 1 - ui.target[hovered];
      if (kind == joystick) {
        auto &axes = ui.axes[hovered-firstStick];
        if (ui.returnPress) {
          axes = {};
          ui.automatic.requested[hovered-firstStick] = ui.target[0] <= .5f;
        }
        ui.startAxes = axes;
      }
      ui.held = hovered;
      ui.dragged = false;
      ui.start = mouse;
      ui.startValue = ui.target[hovered];
      // Use the press-time scale throughout the gesture, even while zoom settles.
      ui.dragTravel = (kind == joystick ? 92.f : 102.f)*scale;
      if (kind == page)
        ui.pageIndex = hovered - firstPage;
    }
  }
  if (ui.held >= 0) {
    const auto kind = controls[ui.held].kind;
    const bool active = live && !io.AppFocusLost && I::IsMousePosValid(&mouse);
    const bool down = active && I::IsMouseDown(0), released = active && I::IsMouseReleased(0);
    const float travel = ui.dragTravel, delta = ui.start.y-mouse.y;
    auto &target = ui.target[ui.held];
    if (kind == joystick && (down || released) &&
        (!ui.returnPress || std::hypot(mouse.x-ui.start.x,delta) >= io.MouseDragThreshold) &&
        (mouse.x != ui.start.x || mouse.y != ui.start.y)) {
      ui.returnPress = false;
      const ImVec2 moved{ui.startAxes.x+(mouse.x-ui.start.x)/travel,ui.startAxes.y+delta/travel};
      auto &axes = ui.axes[ui.held-firstStick];
      axes = circular(moved);
      ui.automatic.requested[ui.held-firstStick] = false;
      ui.dragged = true;
      ui.start = mouse;
      ui.startAxes = axes;
      if (std::hypot(axes.x,axes.y) < .025f)
        axes = {};
    }
    if (kind == detent && (down || released)) {
      if (std::abs(delta) > std::max(3.f,travel*.09f)) {
        target = delta > 0 ? 1.f : 0.f;
        ui.dragged = true;
      } else if (released && !ui.dragged && std::abs(mouse.x-ui.start.x) <= std::max(3.f,travel*.09f)) {
        target = 1.f-ui.startValue;
      }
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
    if (!down) {
      ui.held = -1;
      ui.returnPress = false;
    }
  }
  const char *syncBlocked = nullptr;
  if (live && vehicle && vehicle->poweredAerial) {
    syncBlocked = sync::control(*vehicle,!io.AppFocusLost);
    auto *link = sync::get(*vehicle);
    if (syncBlocked || (link && link->controlsPending))
      stopCommands();
    if (link && link->latest.is_object() && (syncBlocked || link->controlsPending)) {
      ui.target[0] = link->latest.value("stop",false) ? 1.f : 0.f;
      ui.speedIndex = link->latest.value("speed",1);
      ui.target[speed] = ui.speedIndex*.5f;
      link->controlsPending = false;
    }
    std::array<float,3> command{};
    int manualAxis = -1;
    if (ui.held >= firstStick && ui.held < firstStick+3 && ui.dragged) {
      manualAxis = ui.held-firstStick;
      const unsigned axis = manualAxis;
      const auto &grip = ui.axes[axis];
      command[axis] = axis == 1 ? grip.x : grip.y;
    }
    auto &motion = vehicle->motion;
    if (io.AppFocusLost)
      stopCommands();
    motion.movement = {};
    const bool hasRig = vehicle->frames.outriggerBase ||
        std::any_of(vehicle->frames.outriggers.begin(), vehicle->frames.outriggers.end(),
                    [](const BYTE *frame) { return frame != nullptr; });
    const bool stabilized = !hasRig || (vehicle->poweredOutriggers && vehicle->outriggers.deployed());
    if (!stabilized) {
      if (manualAxis >= 0 ||
          std::any_of(ui.automatic.requested.begin(),ui.automatic.requested.end(),
                      [](bool pending) { return pending; }))
        ui.interlockUntil = GetTickCount64() + 1600;
      ui.automatic.requested = {};
    }
    if (!io.AppFocusLost && stabilized && !syncBlocked) {
      ui.interlockUntil = 0;
      ui.automatic.step(motion,command,manualAxis,io.DeltaTime,ui.speedIndex,ui.target[0] > .5f);
    }
    const bool moved = motion.movement[0] || motion.movement[1] || motion.movement[2];
    if (moved)
      applyAerial(*vehicle);
    if (link && !syncBlocked) {
      link->stop = ui.target[0] > .5f;
      link->speed = ui.speedIndex;
      link->moving = moved;
      for (unsigned i = 0; i < ui.automatic.requested.size(); ++i)
        if (ui.automatic.requested[i]) link->returning |= 1 << i;
    }
  }
  auto &list = *I::GetForegroundDrawList();
  list.AddRectFilled({0,0},screen,panelBackground ? panelColor(0,0,0,ui.fade) :
                      panelColor(7,10,13,panelDimming*.01f*ui.fade));
  const auto image = [&](const PanelImage &sprite, Rect rect) {
    list.AddImage((ImTextureID)(intptr_t)sprite.texture,point({rect[0],rect[1]}),point({rect[2],rect[3]}),
                  {0,0},{1,1},panelColor(255,255,255,ui.fade));
  };
  image(assets->base,{0,0,width,height});
  display(list, point, vehicle);
  for (unsigned i = 0; i < std::size(controls); ++i) {
    auto &sprite = assets->sprites[i];
    const auto kind = controls[i].kind;
    if (kind == joystick) {
      auto &axes = ui.stickPose[i-firstStick];
      const auto goal = ui.axes[i-firstStick];
      const float blend = 1-std::exp(-32*dt);
      axes = circular({axes.x+(goal.x-axes.x)*blend,axes.y+(goal.y-axes.y)*blend});
      if (std::hypot(axes.x-goal.x,axes.y-goal.y) < .0005f)
        axes = goal;
      const auto frame = sampleIndex(axes);
      const auto &cached = stickImage(sprite,controls[i],frame);
      const auto &sample = sprite.samples[cached.frame];
      const auto grip = cached.frame == frame ? projectedGrip(sprite,axes) :
                        ImVec2(sample.grip[0],sample.grip[1]);
      const auto &rect = sample.rect;
      const auto texture = (ImTextureID)(intptr_t)cached.image->texture;
      const auto tint = panelColor(255,255,255,ui.fade);
      // Reproject the single sprite between baked poses. The mounting ring
      // remains anchored while the grip follows the interpolated projection.
      const auto row = [&](float fraction, float x) {
        const float y = rect[1]+(rect[3]-rect[1])*fraction;
        const float weight = std::clamp((sprite.pivot[1]-y) /
                                       std::max(1.f,sprite.pivot[1]-sample.grip[1]),0.f,1.f);
        return point({x+(grip.x-sample.grip[0])*weight,y+(grip.y-sample.grip[1])*weight});
      };
      constexpr int strips = 12;
      for (int strip = 0; strip < strips; ++strip) {
        const float a = float(strip)/strips, b = float(strip+1)/strips;
        list.AddImageQuad(texture,row(a,rect[0]),row(a,rect[2]),row(b,rect[2]),row(b,rect[0]),
                          {0,a},{1,a},{1,b},{0,b},tint);
      }
    } else if (!sprite.frames.empty()) {
      ui.pose[i] = pumpPanel::approach(ui.pose[i],ui.target[i],dt,kind == detent ? 28.f : 22.f);
      const auto frame = std::lround(ui.pose[i] * (sprite.frames.size()-1));
      image(sprite.frames[frame],sprite.rect);
    }
  }
  const auto setting = [&](Rect box, const S &label, float fill) {
    const ImVec2 a{box[0],box[1]}, b{box[2],box[3]};
    list.AddRectFilled(a,b,panelColor(14,22,29,.86f*ui.fade),5);
    if (fill > 0)
      list.AddRectFilled({a.x,b.y-3},{a.x+(b.x-a.x)*fill,b.y},panelColor(164,217,234,ui.fade));
    panelText(list,panelMedium,14*settingsScale,{a.x+9*settingsScale,a.y+8*settingsScale},
              panelColor(236,243,244,ui.fade),label);
  };
  setting(minimize,"",0);
  const float buttonY = (minimize[1]+minimize[3])*.5f;
  list.AddLine({minimize[0]+10*settingsScale,buttonY},
               {minimize[2]-10*settingsScale,buttonY},
               panelColor(236,243,244,ui.fade),2*settingsScale);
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
  if (syncBlocked)
    drawPrompt(true,0,true,"CONTROL DEL TILLER",syncBlocked,'!');
  else if (live && GetTickCount64() < ui.interlockUntil)
    drawPrompt(true,0,true,"AEROESCALA BLOQUEADA","Despliega los estabilizadores.",'!');
}

inline outrigger544::Hold outriggerHold;

inline void outriggerDiagnostics(const Vehicle *vehicle, float distance, bool down,
                                 const char *blocked) {
  I::SetNextWindowPos({14,250},ImGuiCond_Always);
  constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
  if (I::Begin("LSFD CAD / Estabilizadores 544",nullptr,flags)) {
    I::Text("Vehiculo: %d  |  R fisica: %s  |  R capturada: %s",
            vehicle ? vehicle->model : 0, down ? "si" : "no", outriggerHeld ? "si" : "no");
    I::TextUnformatted(blocked ? blocked : "Operacion disponible");
    if (vehicle) {
      if (distance >= 0)
        I::Text("Distancia: %.2f m",distance);
      I::Text("%s: %s",outrigger544::baseName,vehicle->frames.outriggerBase ? "presente" : "ausente");
      const auto &rig = vehicle->outriggers;
      for (unsigned i = 0; i < outrigger544::frameNames.size(); ++i) {
        const auto frame = vehicle->frames.outriggers[i];
        if (frame) {
          const auto position = at<Matrix>(frame,16).position;
          I::Text("%s: (%.3f, %.3f, %.3f)  |  %.3f m",
                  outrigger544::frameNames[i],position.x,position.y,position.z,
                  i < 2 ? rig.slide() : rig.jack());
        } else {
          I::Text("%s: ausente",outrigger544::frameNames[i]);
        }
      }
      I::Text("Pose: %.1f %%  |  Operacion: %.1f %%",
              100.f*rig.distance/outrigger544::totalTravel,
              100.f*(outriggerHold.completed ? 1.f : rig.progress()));
    }
  }
  I::End();
}

inline bool tickOutriggers(const Vec *player, bool debug, const char *unavailable = nullptr) {
  Vehicle *selected = nullptr;
  const Vehicle *nearest = nullptr;
  float best = 100.f, nearestDistance = 19.f*19.f, distance = -1.f;
  const char *nearestReason = "Firetruck LA 544 no detectado";
  if (player) {
    for (auto &[car,vehicle] : vehicles) {
      if (vehicle.model != outrigger544::firela)
        continue;
      const Vec offset = *player - vehicle.world.position;
      const float rootDistance = dot(offset,offset);
      if (rootDistance < nearestDistance) {
        nearest = &vehicle;
        nearestDistance = rootDistance;
        distance = -1.f;
        nearestReason = "Fuera de la zona lateral";
        if (!vehicle.poweredOutriggers) {
          const auto &frames = vehicle.frames;
          nearestReason = (!frames.outriggerBase ||
                           std::find(frames.outriggers.begin(),frames.outriggers.end(),nullptr) != frames.outriggers.end())
              ? "Frames ausentes: comprueba el firela.dff activo"
              : "Los cuatro dummies no tienen los padres requeridos";
        }
      }
      if (!vehicle.poweredOutriggers)
        continue;
      // RenderWare's current LTM includes the chassis and kingpin transforms.
      const auto &base = *reinterpret_cast<Matrix *(__cdecl *)(void *)>(0x7F0990)(vehicle.frames.outriggerBase);
      const Vec local = localOffset(base,*player);
      for (unsigned side = 0; side < 2; ++side) {
        const Vec delta = local - vehicle.outriggerRest[side].position;
        const float outward = side ? delta.x : -delta.x;
        const float squared = dot(delta,delta);
        if (&vehicle == nearest && (distance < 0 || squared < distance*distance))
          distance = std::sqrt(squared);
        if (outward >= .12f && outward <= 1.65f && std::abs(delta.y) <= .68f &&
            std::abs(delta.z) <= 1.25f && squared < best) {
          selected = &vehicle;
          best = squared;
        }
      }
    }
  }

  const bool down = (GetAsyncKeyState('R') & 0x8000) != 0;
  const char *blocked = unavailable;
  SampFocus focus;
  if (!blocked) {
    if (!selected)
      blocked = nearestReason;
    else if (!panelSemiBold || !panelMedium)
      blocked = "Fuentes Inter del HUD ausentes";
    else if (safe)
      blocked = "Otro panel controla la entrada";
    else if (!focus.sample())
      blocked = "No se pudo leer el estado de SA-MP";
    else if (focus.busy || focus.mode != 0)
      blocked = "Chat, dialogo o cursor de SA-MP activo";
  }
  const bool inputFree = !blocked;
  if (selected && inputFree) {
    const auto &ladder = selected->motion;
    if (!selected->outriggers.retract() && selected->moving)
      blocked = "Detén el vehículo para desplegar.";
    else if (selected->outriggers.retract() &&
             (ladder.rotation != 0 || ladder.elevation != 0 || ladder.extension != 0))
      blocked = "Devuelve la aeroescala a reposo.";
  }
  const char *authority = !blocked ? sync::control(*selected,down) : nullptr;
  const bool offline = selected && syncProfile(*selected) && (!online || !sync::enabled || !sync::joined);
  outriggerAvailable = !blocked && !offline;
  const bool canMove = outriggerHold.update(down, blocked || offline ? nullptr : selected->clump,
                                           selected ? selected->generation : 0);
  if (canMove && !authority && selected->outriggers.step(I::GetIO().DeltaTime)) {
    applyOutriggers(*selected);
    outriggerHold.completed = !selected->outriggers.partial();
    if (auto *link = sync::get(*selected)) {
      link->moving = !outriggerHold.completed;
      link->stationary = !selected->moving;
    }
  }
  if (!blocked)
    blocked = authority;
  if (debug)
    outriggerDiagnostics(selected ? selected : nearest,selected ? std::sqrt(best) : distance,down,
                         !blocked && down && outriggerHold.waiting ? "Suelta R antes de continuar" : blocked);
  if (!inputFree)
    return false;
  const auto &rig = selected->outriggers;
  const bool retract = rig.retract();
  const char *action = rig.partial()
      ? (retract ? "CONTINUAR RETRACCIÓN" : "CONTINUAR DESPLIEGUE")
      : (retract ? "RETRAER ESTABILIZADORES" : "DESPLEGAR ESTABILIZADORES");
  drawPrompt(true,outriggerHold.completed ? 1.f : rig.progress(),true,action,
             blocked ? blocked : down && outriggerHold.waiting ? "Suelta R antes de continuar." :
             "Mantén pulsado R para mover.",'R');
  return true;
}

inline bool tick(BYTE *ped, ULONGLONG now, bool debug, bool outriggerDebug) {
  const auto matrix = ped ? at<Matrix *>(ped,0x14) : nullptr;
  const bool onFoot = matrix && at<float>(ped,0x540) > 0;
  const Vec player = onFoot ? matrix->position : Vec{};
  const bool key = (GetAsyncKeyState('E') & 0x8000) != 0;
  if (!key)
    waitForKeyUp = false;
  if (panelState != PanelState::Closed) {
    tickOutriggers(onFoot ? &player : nullptr,outriggerDebug,"Panel de aeroescala abierto o minimizado");
    const auto it = vehicles.find(opened);
    const auto identity = retained.find(opened);
    const bool valid = onFoot && it != vehicles.end() && identity != retained.end() &&
                       it->second.clump == openedClump && it->second.root == identity->second.root &&
                       it->second.generation == identity->second.generation && !it->second.reason &&
                       (!operatorZone(it->second.platform,player,it->second.profile.foot).blocked ||
                        (it->second.poweredAerial &&
                         !operatorZone(it->second.deckWorld,player,it->second.openedFoot).blocked));
    if (debug)
      diagnostics(it == vehicles.end() ? nullptr : &it->second,player,
                  valid ? (panelState == PanelState::Open ? "Panel abierto" : "Panel minimizado") : "Fuera de la zona o vehiculo no disponible");
    if (panelState == PanelState::Minimized) {
      const bool restore = key && !waitForKeyUp;
      if (key)
        waitForKeyUp = true;
      if (!valid || (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        ui.fade = 0;
        close();
        return true;
      }
      SampFocus focus;
      if (!safe && focus.sample() && !focus.busy && focus.mode == 0) {
        if (restore && claimInput()) {
          apparatusOwns = true;
          panelState = PanelState::Open;
        } else {
          auto &list = *I::GetForegroundDrawList();
          const auto screen = I::GetIO().DisplaySize;
          const ImVec2 a{screen.x*.5f-106,screen.y*.82f};
          list.AddRectFilled(a,{a.x+212,a.y+32},panelColor(14,22,29,.86f),5);
          panelText(list,panelSemiBold,14,{a.x+14,a.y+8},panelColor(236,243,244,1),
                    "E \xE2\x80\x94 RESTAURAR PANEL");
        }
      }
      return true;
    }
    if (!safe || !apparatusOwns || !valid) {
      close();
      resetHold();
    }
    draw(opened != nullptr, opened ? &it->second : nullptr);
    return true;
  }
  if (ui.fade >= .01f)
    draw(false);
  if (!onFoot) {
    tickOutriggers(nullptr,outriggerDebug,"Jugador no disponible a pie");
    hold = nullptr;
    return false;
  }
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
    return tickOutriggers(&player,outriggerDebug);
  }
  tickOutriggers(&player,outriggerDebug,"Zona del puesto de la aeroescala");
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
    panelState = PanelState::Open;
    opened = candidate;
    openedClump = clump;
    auto &vehicle = vehicles.at(candidate);
    vehicle.openedFoot = localOffset(vehicle.deckWorld,vehicle.platform.transform(vehicle.profile.foot));
    restorePositions(candidate,vehicle);
    resetHold();
  }
  return true;
}
} // namespace tiller
