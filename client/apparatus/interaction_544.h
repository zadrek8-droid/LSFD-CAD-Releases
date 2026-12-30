#pragma once
// Included inside apparatusCad::tiller.
inline constexpr Vec deck{-1.16f,-.15f,.116025f};
inline constexpr Vec firelaDeck{-1.032806f,-.134402f,.102970f};

struct Frames {
  BYTE *turntable = nullptr, *base = nullptr, *console = nullptr, *stick = nullptr;
  BYTE *donorTurn = nullptr, *donorBase = nullptr, *donorConsole = nullptr;
  BYTE *donorBoom = nullptr, *donorLadder = nullptr, *kingpin = nullptr;
  std::array<BYTE *,4> aerial{}, outriggers{};
  std::array<BYTE *,2> rearWheels{};
  BYTE *outriggerBase = nullptr;
  BYTE *middleMesh = nullptr, *tipMesh = nullptr;
};
struct Profile {
  const char *name = nullptr;
  BYTE *anchor = nullptr;
  Vec foot{};
};
struct Vehicle {
  BYTE *root = nullptr, *clump = nullptr;
  Frames frames;
  Matrix world{}, platform{}, deckWorld{}, hitchRest{};
  bool seen = false, syncNearby = false;
  short model = 0;
  BYTE generation = 0;
  Profile profile;
  aerial544::Motion motion;
  std::array<Matrix,4> rest{};
  Vec openedFoot{};
  outrigger544::Motion outriggers;
  std::array<Matrix,4> outriggerRest{};
  std::array<Matrix,2> wheelRest{};
  std::array<Vec,2> wheelCenters{};
  std::array<float,2> wheelSpin{};
  articulation544::Motion drive;
  articulation544::Hitch lastWheelHitch{};
  double shownAngle = 0;
  bool driveCapable = false, driveInitialized = false, wheelSample = false;
  bool poweredOutriggers = false, moving = false;
  bool poweredAerial = false;
  const char *reason = nullptr;
};
inline std::map<void *, Vehicle> vehicles;

inline BYTE *__cdecl findFrames(BYTE *frame, void *context) {
  auto &frames = *static_cast<Frames *>(context);
  const auto name = reinterpret_cast<char *(__cdecl *)(void *)>(0x72FB30)(frame);
  if (name) {
    if (!strcmp(name,outrigger544::baseName)) frames.outriggerBase = frame;
    for (unsigned i = 0; i < outrigger544::frameNames.size(); ++i)
      if (!strcmp(name,outrigger544::frameNames[i])) frames.outriggers[i] = frame;
    if (!strcmp(name,"cad_turn")) frames.turntable = frame;
    if (!strcmp(name,"cad_base")) frames.base = frame;
    if (!strcmp(name,"cad_console")) frames.console = frame;
    if (!strcmp(name,"cad_stick0")) frames.stick = frame;
    if (!strcmp(name,"turntable")) frames.donorTurn = frame;
    if (!strcmp(name,"ladder_base")) frames.donorBase = frame;
    if (!strcmp(name,"ladder_control")) frames.donorConsole = frame;
    if (!strcmp(name,"ladder_aereal")) frames.donorBoom = frame;
    if (!strcmp(name,"ladder")) frames.donorLadder = frame;
    if (!strcmp(name,"ladder_rotation")) frames.aerial[0] = frame;
    if (!strcmp(name,"ladder_elevation")) frames.aerial[1] = frame;
    if (!strcmp(name,"ladder_slide_02")) frames.aerial[2] = frame;
    if (!strcmp(name,"frame_2")) frames.aerial[3] = frame;
    if (!strcmp(name,"ladder_section_02")) frames.middleMesh = frame;
    if (!strcmp(name,"forks")) frames.tipMesh = frame;
    if (!strcmp(name,"tiller_kingpin")) frames.kingpin = frame;
    if (!strcmp(name,"x_wheel_lr")) frames.rearWheels[0] = frame;
    if (!strcmp(name,"x_wheel_rr")) frames.rearWheels[1] = frame;
  }
  reinterpret_cast<void *(__cdecl *)(void *, Callback, void *)>(0x7F0DC0)(frame,findFrames,context);
  return frame;
}

inline bool matchesAerial(const Frames &frames) {
  const auto childOf = [](BYTE *child, BYTE *parent) {
    return child && parent && at<BYTE *>(child,4) == parent;
  };
  const auto &f = frames.aerial;
  return childOf(f[1],f[0]) && childOf(f[2],f[1]) && childOf(f[3],f[2]) &&
         childOf(frames.middleMesh,f[2]) && childOf(frames.tipMesh,f[3]) &&
         childOf(frames.donorBoom,f[1]) && childOf(frames.donorBase,f[0]) &&
         childOf(frames.donorTurn,f[0]) && childOf(frames.donorConsole,f[0]);
}

inline Profile matchProfile(const Frames &frames, BYTE *root) {
  if (matchesAerial(frames))
    return {"Apparatus base / aeroescala",frames.aerial[0],firelaDeck};
  if (frames.donorBase && frames.donorTurn && frames.donorConsole && frames.donorBoom &&
      frames.donorLadder && frames.kingpin &&
      at<BYTE *>(frames.donorBase,4) == frames.donorBoom &&
      at<BYTE *>(frames.donorTurn,4) == frames.donorBoom &&
      at<BYTE *>(frames.donorBoom,4) == frames.donorLadder &&
      at<BYTE *>(frames.donorConsole,4) == frames.donorLadder)
    return {"Apparatus base / firela",frames.donorBase,firelaDeck};
  if (!frames.turntable || !frames.base || !frames.console || !frames.stick ||
      at<BYTE *>(frames.base,4) != frames.turntable ||
      at<BYTE *>(frames.console,4) != frames.turntable ||
      at<BYTE *>(frames.stick,4) != frames.console)
    return {};
  return {at<BYTE *>(frames.turntable,4) == root ? "Truck 11 / remolque" : "Truck 11 / integrado",
          frames.turntable,deck};
}

inline Matrix compose(const Matrix &parent, const Matrix &child) {
  return {parent.direction(child.right),0,parent.direction(child.forward),0,
          parent.direction(child.up),0,parent.transform(child.position),0};
}

inline bool platformWorld(BYTE *frame, BYTE *root, Matrix &world) {
  std::array<Matrix,8> chain{};
  unsigned depth = 0;
  while (frame && frame != root && depth < chain.size()) {
    chain[depth++] = at<Matrix>(frame,16);
    frame = at<BYTE *>(frame,4);
  }
  if (frame != root)
    return false;
  while (depth)
    world = compose(world,chain[--depth]);
  return true;
}

inline bool descendsFrom(BYTE *frame, BYTE *parent) {
  for (unsigned depth = 0; frame && depth < 8; ++depth, frame = at<BYTE *>(frame,4))
    if (frame == parent) return true;
  return false;
}

inline Vec localOffset(const Matrix &matrix, Vec point) {
  const Vec delta = point - matrix.position;
  return {dot(delta,matrix.right),dot(delta,matrix.forward),dot(delta,matrix.up)};
}

struct Zone {
  Vec delta{};
  float distance = 0;
  const char *blocked = nullptr;
};
inline Zone operatorZone(const Matrix &platform, Vec player, Vec foot) {
  const auto delta = localOffset(platform,player) - foot;
  const auto distance = std::sqrt(dot(delta,delta));
  const char *blocked = nullptr;
  if (!(std::abs(delta.x) <= .46f && std::abs(delta.y) <= .48f))
    blocked = "Fuera de la zona horizontal del operador";
  else if (!(delta.z >= .42f && delta.z <= 1.38f))
    blocked = "Altura fuera de la zona de la plataforma";
  return {delta,distance,blocked};
}

struct VehiclePool {
  BYTE *objects, *slots;
  int count;
};
static_assert(sizeof(VehiclePool) == 12);
inline void scanNearby(Vec pedestrian) {
  // GTA SA 1.0 US: CPools::ms_pVehiclePool, CPool<CVehicle, CHeli>.
  VehiclePool *address = nullptr;
  VehiclePool pool{};
  if (!SampFocus::read(reinterpret_cast<BYTE *>(0xB74494),address) ||
      !address || !SampFocus::read(reinterpret_cast<BYTE *>(address),pool) ||
      !pool.objects || !pool.slots || pool.count <= 0 || pool.count > 10000) {
    vehicles.clear();
    return;
  }
  for (auto &entry : vehicles)
    entry.second.seen = false;
  constexpr size_t slotSize = 0xA18;
  for (int i = 0; i < pool.count; ++i) {
    const BYTE slot = pool.slots[i];
    if (slot & 0x80)
      continue;
    auto car = pool.objects + size_t(i)*slotSize;
    const auto cached = vehicles.find(car);
    auto world = at<Matrix *>(car,0x14);
    if (!world)
      continue;
    const auto delta = world->position - pedestrian;
    const bool nearby = dot(delta,delta) <= 19.f*19.f;
    const bool observed = at<short>(car,0x22) == outrigger544::firela && dot(delta,delta) <= 160.f*160.f;
    if (!nearby && !observed && cached == vehicles.end())
      continue;
    auto clump = at<BYTE *>(car,0x18);
    if (!clump)
      continue;
    // rwID_CLUMP. Some distant vehicle entries temporarily carry atomics.
    if (at<BYTE>(clump,0) != 2)
      continue;
    auto root = at<BYTE *>(clump,4);
    if (!root)
      continue;
    if (!nearby && !observed && (cached->second.generation != slot || cached->second.clump != clump ||
                    cached->second.root != root))
      continue;
    auto &vehicle = vehicles[car];
    if (vehicle.clump != clump || vehicle.root != root || vehicle.generation != slot) {
      vehicle = {};
      vehicle.clump = clump;
      vehicle.root = root;
      vehicle.generation = slot;
      findFrames(root,&vehicle.frames);
      vehicle.profile = matchProfile(vehicle.frames,root);
      const auto &f = vehicle.frames.outriggers;
      auto base = vehicle.frames.outriggerBase;
      vehicle.poweredOutriggers = base && f[0] && f[1] && f[2] && f[3] &&
          at<BYTE *>(f[0],4) == base && at<BYTE *>(f[1],4) == base &&
          at<BYTE *>(f[2],4) == f[0] && at<BYTE *>(f[3],4) == f[1];
      if (vehicle.poweredOutriggers)
        for (unsigned i = 0; i < f.size(); ++i)
          vehicle.outriggerRest[i] = at<Matrix>(f[i],16);
      vehicle.poweredAerial = matchesAerial(vehicle.frames);
      if (vehicle.poweredAerial)
        for (unsigned axis = 0; axis < vehicle.rest.size(); ++axis)
          vehicle.rest[axis] = at<Matrix>(vehicle.frames.aerial[axis],16);
      const auto pivot = vehicle.frames.kingpin;
      const auto &wheels = vehicle.frames.rearWheels;
      vehicle.driveCapable = vehicle.poweredAerial && vehicle.poweredOutriggers && pivot &&
          at<BYTE *>(vehicle.frames.aerial[0],4) == pivot && descendsFrom(base,pivot) &&
          descendsFrom(wheels[0],pivot) && descendsFrom(wheels[1],pivot);
      if (vehicle.driveCapable) {
        vehicle.hitchRest = at<Matrix>(pivot,16);
        for (unsigned i = 0; i < wheels.size(); ++i) {
          Matrix neutral{{1,0,0},0,{0,1,0},0,{0,0,1},0,{},0};
          platformWorld(wheels[i],pivot,neutral);
          vehicle.wheelCenters[i] = neutral.position;
          vehicle.wheelRest[i] = at<Matrix>(wheels[i],16);
        }
      } else if (at<short>(car,0x22) == outrigger544::firela) {
        static bool reported = false;
        if (!reported)
          diagnostic("Firetruck LA: articulation frame hierarchy missing or incompatible");
        reported = true;
      }
    }
    vehicle.seen = true;
    vehicle.syncNearby = observed;
    vehicle.model = at<short>(car,0x22);
    vehicle.world = vehicle.platform = vehicle.deckWorld = *world;
    if (vehicle.driveCapable)
      platformWorld(vehicle.frames.kingpin,root,vehicle.deckWorld);
    const auto speed = at<Vec>(car,0x44);
    vehicle.moving = outrigger544::moving(speed);
    if (!nearby)
      vehicle.reason = "Vehiculo fuera de alcance";
    else if (!vehicle.profile.name)
      vehicle.reason = "Jerarquia del Tiller ausente";
    else if (!platformWorld(vehicle.profile.anchor,root,vehicle.platform))
      vehicle.reason = "Cadena de matrices de cad_turn invalida";
    else if (!(at<float>(car,0x4C0) > 0))
      vehicle.reason = "Vehiculo sin salud";
    else
      vehicle.reason = dot(speed,speed) <= .0025f ? nullptr : "Vehiculo en movimiento";
  }
  for (auto it = vehicles.begin(); it != vehicles.end();) {
    if (!it->second.seen)
      it = vehicles.erase(it);
    else
      ++it;
  }
}

inline void diagnostics(const Vehicle *vehicle, Vec player, const char *blocked) {
  I::SetNextWindowPos({14,110},ImGuiCond_Always);
  constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
  if (I::Begin("LSFD CAD / Diagnostico Tiller",nullptr,flags)) {
    I::TextUnformatted(blocked ? blocked : "Zona disponible");
    if (vehicle) {
      I::Text("Modelo GTA: %d  |  Perfil: %s",vehicle->model,vehicle->profile.name ? vehicle->profile.name : "sin reconocer");
      const auto local = localOffset(vehicle->world,player);
      I::Text("Jugador local al vehiculo: %.2f  %.2f  %.2f",local.x,local.y,local.z);
      if (vehicle->profile.name) {
        const auto point = vehicle->platform.transform(vehicle->profile.foot);
        const auto zone = operatorZone(vehicle->platform,player,vehicle->profile.foot);
        I::Text("Punto en mundo: %.2f  %.2f  %.2f",point.x,point.y,point.z);
        I::Text("Distancia 3D: %.2f m  |  Altura del origen del ped: %+.2f m",zone.distance,zone.delta.z);
      }
    }
  }
  I::End();
}
