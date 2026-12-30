#pragma once
// Included inside apparatusCad::tiller.

inline bool syncProfile(const Vehicle &v) {
  return v.model == outrigger544::firela && v.poweredAerial && v.poweredOutriggers;
}

inline void applyAerial(Vehicle &v) {
  const auto transforms = aerial544::pose(v.rest,v.motion);
  for (unsigned i = 0; i < transforms.size(); ++i) {
    auto &matrix = at<Matrix>(v.frames.aerial[i],16);
    matrix = transforms[i];
    matrix.flags &= ~0x20000u;
  }
  reinterpret_cast<void *(__cdecl *)(void *)>(0x7F0910)(v.frames.aerial[0]);
}

inline void applyOutriggers(Vehicle &v) {
  const auto matrices = outrigger544::pose(v.outriggerRest,v.outriggers);
  for (unsigned i = 0; i < matrices.size(); ++i)
    at<Matrix>(v.frames.outriggers[i],16) = matrices[i];
  reinterpret_cast<void *(__cdecl *)(void *)>(0x7F0910)(v.frames.outriggerBase);
}

namespace sync {
inline constexpr auto profile = "tiller-544-v131";
inline constexpr ULONGLONG responseTimeout = 1800, retryDelay = 1200;

inline const char *rejection(const S &code) {
  if (code == "busy") return "Otro jugador opera este Tiller.";
  if (code == "instance") return "Cambio la instancia del Tiller.";
  if (code == "identity") return "MFC no reconoce este aparato o ambito.";
  if (code == "unsupported") return "MFC no admite esta version de sincronizacion.";
  if (code == "observer") return "Este servidor MFC aun restringe las concesiones publicas.";
  if (code == "unverified") return "MFC espera confirmar la observacion del Tiller.";
  if (code == "capacity") return "MFC alcanzo el limite de aparatos observados.";
  if (code == "position") return "MFC rechazo la posicion del aparato.";
  if (code == "scope") return "MFC rechazo el ambito de SA-MP.";
  if (code == "lease") return "MFC rechazo la concesion vencida o ajena.";
  if (code == "range") return "MFC rechazo un estado fuera de los limites.";
  if (code == "interlock") return "MFC rechazo la maniobra por un seguro del aparato.";
  if (code == "sequence") return "MFC rechazo una secuencia de movimiento anterior.";
  if (code == "rate") return "MFC rechazo el exceso de solicitudes.";
  return "MFC rechazo la solicitud del aparato.";
}

struct Link {
  const void *root = nullptr, *clump = nullptr;
  BYTE generation = 0;
  Vehicle *vehicle = nullptr;
  S epoch, lease, watchRequest, acquireRequest, renewRequest, driveRequest;
  J latest, sent;
  const char *controlError = nullptr, *watchError = nullptr;
  ULONGLONG retryAt = 0;
  ULONGLONG watched = 0, requested = 0, renewed = 0, renewSent = 0, sentAt = 0;
  int revision = -1, seq = 0;
  int driveRevision = -1;
  double driveTarget = 0, driveSent = 2;
  ULONGLONG driveSentAt = 0;
  bool driveMode = false, remoteMode = false, sentMode = false, localDriver = false;
  bool busy = false, wanted = false, applied = false, controlsPending = false;
  bool stop = false, moving = false, stationary = false, wreck = false;
  int speed = 1, returning = 0;
};

inline bool enabled = false, joined = false;
inline bool drivingAvailable = false;
inline int driverId = -1;
inline S scope, joinRequest;
inline ULONGLONG joinSent = 0;
inline const char *joinError = nullptr;
inline std::map<int,Link> links;
inline std::map<Vehicle *,int> ids;

inline S send(const char *op, int id, const Link &link, J data = J::object()) {
  data.update(J{{"v",1},{"op",op},{"profile",profile},{"vehicle",id},{"epoch",link.epoch}});
  return sendOp("apparatus.sync",data);
}
inline void clear() {
  links.clear();
  ids.clear();
  scope.clear();
  joinRequest.clear();
  joined = false;
  driverId = -1;
  joinSent = 0;
  joinError = nullptr;
}
inline void receive(const S &op, const J &m) {
  if (op == "lost" || op == "connected") {
    enabled = false;
    drivingAvailable = false;
    clear();
    return;
  }
  const auto &p = m["payload"];
  if (op == "session") {
    enabled = p.value("apparatusSyncVersion",0) == 1;
    drivingAvailable = p.value("apparatusDriveVersion",0) == 1;
    return;
  }
  if (!enabled || op.rfind("apparatus.",0) != 0 || p.value("profile",S{}) != profile)
    return;
  const auto rid = m.value("requestId",S{});
  if (op == "apparatus.snapshot" && rid == joinRequest && !joinRequest.empty()) {
    joined = p.value("scope",S{}) == scope;
    joinRequest.clear();
    joinError = nullptr;
    return;
  }
  if (op == "apparatus.error" && !joinRequest.empty() && rid == joinRequest) {
    joinError = rejection(p.value("code",S{}));
    joinRequest.clear();
    return;
  }
  auto it = links.find(p.value("vehicle",-1));
  if (it == links.end())
    return;
  auto &link = it->second;
  if (op == "apparatus.renewed" && !link.renewRequest.empty() &&
      rid == link.renewRequest && p.value("epoch",S{}) == link.epoch) {
    link.renewed = GetTickCount64();
    link.renewRequest.clear();
    return;
  }
  if (op == "apparatus.error") {
    const auto code = p.value("code",S{});
    if (!link.driveRequest.empty() && rid == link.driveRequest) {
      link.driveSent = 2;
      return;
    }
    if (!link.watchRequest.empty() && rid == link.watchRequest)
      link.watchError = rejection(code);
    if (!link.acquireRequest.empty() && rid == link.acquireRequest) {
      link.acquireRequest.clear();
      link.controlError = rejection(code);
      link.retryAt = GetTickCount64()+retryDelay;
      link.busy = code == "busy";
    }
    if (!link.lease.empty() && (code == "range" || code == "sequence" ||
                               code == "rate" || code == "interlock")) {
      send("release",it->first,link,{{"lease",link.lease}});
      link.lease.clear();
      link.applied = false;
      link.requested = GetTickCount64();
    }
    if (code == "lease" || code == "instance") {
      link.lease.clear();
      link.applied = false;
      link.watched = 0;
    }
    return;
  }
  const auto receiveDrive = [&] {
    const auto drive = p.find("drive");
    if (drive == p.end()) return;
    const int revision = drive->value("revision",-1);
    if (revision <= link.driveRevision) return;
    link.driveRevision = revision;
    link.driveTarget = std::clamp(val(*drive,"angle"),-.55f,.55f);
    link.remoteMode = drive->value("mode",false);
    if (!link.localDriver)
      link.driveMode = link.remoteMode;
  };
  if (op == "apparatus.drive") {
    if (!link.epoch.empty() && p.value("epoch",S{}) == link.epoch)
      receiveDrive();
    return;
  }
  if (op != "apparatus.snapshot" && op != "apparatus.state" &&
      op != "apparatus.acquired" && op != "apparatus.reset")
    return;
  const auto epoch = p.value("epoch",S{});
  const int rev = p.value("rev",-1);
  if (op == "apparatus.snapshot") {
    if (rid != link.watchRequest || epoch.empty())
      return;
    if (epoch != link.epoch) {
      link.applied = false;
      link.lease.clear();
      link.revision = -1;
      link.driveRevision = -1;
      link.driveSent = 2;
      link.localDriver = false;
    }
    link.epoch = epoch;
    link.watchError = nullptr;
  }
  if (op == "apparatus.reset") {
    if (link.epoch.empty())
      return;
    link.epoch.clear();
    link.lease.clear();
    link.acquireRequest.clear();
    link.revision = -1;
    link.driveRevision = -1;
    link.driveMode = false;
    link.remoteMode = false;
    link.driveTarget = 0;
    link.driveSent = 2;
    link.localDriver = false;
    link.watched = 0;
    link.applied = false;
    link.latest = p.at("state");
    return;
  }
  if (epoch != link.epoch || rev < link.revision)
    return;
  link.revision = rev;
  receiveDrive();
  link.latest = p.at("state");
  if (link.busy && !p.value("busy",false)) {
    link.controlError = nullptr;
    link.retryAt = 0;
  }
  link.busy = p.value("busy",false);
  if (!link.busy)
    link.lease.clear();
  if (op == "apparatus.acquired" && !link.acquireRequest.empty() && rid == link.acquireRequest) {
    link.acquireRequest.clear();
    link.lease = p.value("lease",S{});
    link.controlError = nullptr;
    link.retryAt = 0;
    link.renewSent = link.renewed = GetTickCount64();
    link.stationary = false;
    link.seq = 0;
    link.sent = link.latest;
    link.stop = link.latest.value("stop",false);
    link.speed = link.latest.value("speed",1);
    link.controlsPending = true;
    link.applied = false;
  }
}

inline BYTE *netGame(SampFocus &s) {
  BYTE *net = nullptr;
  return s.identify() && SampFocus::read(s.base+0x2aca24,net) ? net : nullptr;
}
inline S serverScope(BYTE *net) {
  std::array<char,257> host{};
  int port = 0;
  // Packed CNetGame on 0.3.DL-1. Host and port come from its active connection.
  if (!SampFocus::read(net+0x30,host) || !SampFocus::read(net+0x235,port) ||
      port <= 0 || port > 65535 || !memchr(host.data(),0,host.size()))
    return {};
  S name = host.data();
  for (char &ch : name) {
    if (ch >= 'A' && ch <= 'Z')
      ch += 'a'-'A';
    if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == ':'))
      return {};
  }
  return name.empty() ? S{} : name+":"+std::to_string(port);
}

inline void pose(Link &link) {
  if (!link.latest.is_object())
    return;
  auto &v = *link.vehicle;
  const auto &s = link.latest;
  const float a = !link.applied || !link.lease.empty() ?
      1.f : 1.f-std::exp(-22.f*I::GetIO().DeltaTime);
  const auto target = [a](float current,float end) {
    return std::abs(end-current) < .00005f ? end : current+(end-current)*a;
  };
  const float supports = val(s,"supports");
  const bool stowed = val(s,"extension") == 0 && val(s,"rotation") == 0 && val(s,"elevation") == 0;
  const float oldExtension = v.motion.extension, oldRotation = v.motion.rotation, oldElevation = v.motion.elevation;
  if (supports < 1 && stowed)
    v.motion = {};
  const float oldSupports = v.outriggers.distance;
  v.motion.extension = target(v.motion.extension,val(s,"extension"));
  v.motion.rotation = target(v.motion.rotation,val(s,"rotation"));
  v.motion.elevation = target(v.motion.elevation,val(s,"elevation"));
  const auto direction = [](float before,float after) { return (after > before)-(after < before); };
  v.motion.movement = {direction(oldExtension,v.motion.extension),
                       direction(oldRotation,v.motion.rotation),
                       direction(oldElevation,v.motion.elevation)};
  v.outriggers.distance = supports == 1 && !stowed ? outrigger544::totalTravel :
      target(v.outriggers.distance,supports*outrigger544::totalTravel);
  v.outriggers.retracting = s.value("retracting",false);
  if (!link.applied || v.motion.movement[0] || v.motion.movement[1] || v.motion.movement[2])
    applyAerial(v);
  if (!link.applied || oldSupports != v.outriggers.distance)
    applyOutriggers(v);
  link.applied = true;
}

inline constexpr double driveLimit = .55;
inline constexpr double rearTireRadius = .596383;

inline bool driveLocked(const Vehicle &v) {
  return v.outriggers.distance != 0 || v.motion.extension != 0 ||
         v.motion.rotation != 0 || v.motion.elevation != 0;
}

inline void drivePose(Link &link, int id, bool driver, ULONGLONG now) {
  auto &v = *link.vehicle;
  if (!v.driveCapable) return;
  const double dt = I::GetIO().DeltaTime;
  Matrix hitchWorld = v.world;
  platformWorld(at<BYTE *>(v.frames.kingpin,4),v.root,hitchWorld);
  hitchWorld = compose(hitchWorld,v.hitchRest);
  const articulation544::Hitch sample{hitchWorld.position.x,hitchWorld.position.y,
      hitchWorld.position.z,std::atan2(hitchWorld.forward.y,hitchWorld.forward.x)};
  const bool locked = driveLocked(v);
  if (!v.driveInitialized) {
    v.shownAngle = link.driveTarget;
    v.driveInitialized = true;
  }
  if (driver) {
    if (!link.localDriver) {
      v.drive = {};
      v.drive.angle = link.driveTarget;
      link.driveSent = 2;
    }
    v.drive.step(sample,dt,std::abs((v.wheelCenters[0].y + v.wheelCenters[1].y)*.5),
                 driveLimit,link.driveMode,locked);
    v.shownAngle = v.drive.angle;
    const double angle = link.driveMode ? std::round(v.drive.angle*500.)/500. : 0.;
    if (now-link.driveSentAt >= 100 &&
        (angle != link.driveSent || link.driveMode != link.sentMode)) {
      link.driveRequest = send("drive",id,link,{{"mode",link.driveMode},{"angle",angle}});
      if (!link.driveRequest.empty()) {
        link.driveSent = angle;
        link.sentMode = link.driveMode;
        link.driveSentAt = now;
      }
    }
  } else if (!locked) {
    const double delta = link.driveTarget - v.shownAngle;
    v.shownAngle += std::abs(delta) < .001 ? delta :
        delta*(1.-std::exp(-14.*std::clamp(dt,0.,.25)));
  }
  if (!driver && link.localDriver)
    link.driveMode = link.remoteMode;
  link.localDriver = driver;
  auto pose = v.hitchRest;
  const float c = float(std::cos(v.shownAngle)), s = float(std::sin(v.shownAngle));
  pose.right = v.hitchRest.right*c + v.hitchRest.forward*s;
  pose.forward = v.hitchRest.forward*c - v.hitchRest.right*s;
  pose.flags &= ~0x20000u;
  auto &pivot = at<Matrix>(v.frames.kingpin,16);
  const bool turned = dot(pivot.right-pose.right,pivot.right-pose.right) > 1e-12f;
  if (turned)
    pivot = pose;

  const auto old = v.lastWheelHitch;
  v.lastWheelHitch = sample;
  v.lastWheelHitch.heading += v.shownAngle;
  const double dx = sample.x-old.x, dy = sample.y-old.y;
  const double yaw = std::remainder(v.lastWheelHitch.heading-old.heading,2*articulation544::pi);
  const bool rolling = v.wheelSample && !locked && dt > 0 && dt <= .5 &&
      std::hypot(dx,dy) <= 1 + 100*dt && std::abs(sample.z-old.z) <= 2 + 30*dt &&
      (link.driveMode || v.shownAngle != 0) && std::hypot(dx,dy) > 1e-6;
  v.wheelSample = true;
  if (rolling) {
    const double heading = old.heading + yaw*.5;
    const double distance = dx*std::cos(heading) + dy*std::sin(heading);
    for (unsigned i = 0; i < v.frames.rearWheels.size(); ++i) {
      const auto &rest = v.wheelRest[i];
      auto wheel = rest;
      v.wheelSpin[i] = float(std::remainder(v.wheelSpin[i] -
          (distance + v.wheelCenters[i].x*yaw)/rearTireRadius,2*articulation544::pi));
      const float wc = std::cos(v.wheelSpin[i]), ws = std::sin(v.wheelSpin[i]);
      wheel.forward = rest.forward*wc + rest.up*ws;
      wheel.up = rest.up*wc - rest.forward*ws;
      wheel.flags &= ~0x20000u;
      at<Matrix>(v.frames.rearWheels[i],16) = wheel;
    }
  }
  if (turned || rolling)
    reinterpret_cast<void *(__cdecl *)(void *)>(0x7F0910)(v.frames.kingpin);
  platformWorld(v.frames.kingpin,v.root,v.deckWorld);
  v.platform = v.world;
  platformWorld(v.profile.anchor,v.root,v.platform);
}

inline void drivingSetting() {
  Link *link = driverId < 0 ? nullptr : &links.at(driverId);
  const bool available = link && link->vehicle && !link->vehicle->moving &&
                         !driveLocked(*link->vehicle);
  const bool es = cfg("Interface","Language","es") != "en";
  bool mode = link && link->driveMode;
  I::BeginDisabled(!available);
  if (I::Checkbox(es ? "Conducci\xC3\xB3n articulada" : "Articulated Driving",&mode))
    link->driveMode = mode;
  I::EndDisabled();
  if (available)
    I::TextUnformatted(mode ? "ARTICULATED MODE" : "STANDARD MODE");
}

inline void begin(ULONGLONG now, bool connected, BYTE *ped = nullptr) {
  ids.clear();
  driverId = -1;
  if (!online || !enabled || !connected) {
    if (online && joined)
      sendOp("apparatus.sync",{{"v",1},{"op","leave"}});
    clear();
    return;
  }
  SampFocus samp;
  auto net = netGame(samp);
  const auto address = net ? serverScope(net) : S{};
  if (address != scope) {
    if (joined)
      sendOp("apparatus.sync",{{"v",1},{"op","leave"}});
    clear();
    scope = address;
  }
  if (scope.empty())
    return;
  if (!joined) {
    if (!joinRequest.empty() && now-joinSent >= responseTimeout) {
      joinRequest.clear();
      joinError = "MFC no confirmo el ambito de SA-MP.";
    }
    if (joinRequest.empty() && (!joinSent || now-joinSent >= responseTimeout+retryDelay)) {
      joinRequest = sendOp("apparatus.sync",{{"v",1},{"op","join"},{"scope",scope}});
      joinSent = now;
    }
    return;
  }
  auto pool = reinterpret_cast<void *(__thiscall *)(void *)>(samp.base+0x1180)(net);
  const auto localCar = ped ? reinterpret_cast<void *(__cdecl *)(int,bool)>(0x56E0D0)(0,false) : nullptr;
  for (auto &[id,link] : links) {
    link.vehicle = nullptr;
    link.wanted = false;
    link.moving = false;
    link.returning = 0;
  }
  if (pool) for (auto &[car,v] : vehicles) {
    if (!v.seen || !v.syncNearby || !syncProfile(v))
      continue;
    const auto id = reinterpret_cast<unsigned short(__thiscall *)(void *,void *)>(samp.base+0x1E650)(pool,car);
    if (id >= 2000 || (!links.count(id) && links.size() >= 24))
      continue;
    auto &link = links[id];
    if (link.root != v.root || link.clump != v.clump || link.generation != v.generation) {
      if (!link.epoch.empty())
        send("unwatch",id,link);
      link = {};
      link.root = v.root;
      link.clump = v.clump;
      link.generation = v.generation;
    }
    const bool wreck = !(at<float>(car,0x4C0) > 0);
    if (wreck && !link.wreck && !link.epoch.empty()) {
      if (drivingAvailable && link.driveRevision > 0)
        send("drive",id,link,{{"mode",false},{"angle",0}});
      send("reset",id,link,{{"lease",link.lease}});
      link.lease.clear();
      link.epoch.clear();
    }
    link.wreck = wreck;
    if (wreck)
      continue;
    link.vehicle = &v;
    ids[&v] = id;
    if (now-link.watched >= 900) {
      const auto p = v.world.position;
      const auto rid = send("watch",id,link,{{"position",{p.x,p.y,p.z}}});
      if (!rid.empty()) {
        link.watchRequest = rid;
        link.watched = now;
      }
    }
    if (link.lease.empty() || !link.applied)
      pose(link);
    if (v.driveCapable && (!drivingAvailable || link.driveRevision >= 0)) {
      const bool driver = drivingAvailable && !link.epoch.empty() && link.driveRevision >= 0 &&
                          localCar == car && at<BYTE *>(car,0x460) == ped;
      if (driver)
        driverId = id;
      drivePose(link,id,driver,now);
    }
  }
  for (auto it = links.begin(); it != links.end();) {
    if (it->second.vehicle) { ++it; continue; }
    if (!it->second.epoch.empty())
      send("unwatch",it->first,it->second);
    it = links.erase(it);
  }
}

inline Link *get(Vehicle &v) {
  const auto id = ids.find(&v);
  return id == ids.end() ? nullptr : &links.at(id->second);
}
inline const char *control(Vehicle &v, bool request) {
  if (!syncProfile(v))
    return nullptr;
  if (!online || !enabled || !joined)
    return joinError ? joinError : "MFC sin sincronizacion disponible.";
  auto *link = get(v);
  if (!link || link->epoch.empty() || !link->applied)
    return link && link->watchError ? link->watchError :
        link && link->controlError ? link->controlError : "Verificando identidad del Tiller.";
  const auto now = GetTickCount64();
  if (!link->lease.empty() && now-link->renewed > 2000) {
    link->lease.clear();
    link->applied = false;
    return "Concesion MFC vencida.";
  }
  if (!link->acquireRequest.empty() && now-link->requested >= responseTimeout) {
    link->acquireRequest.clear();
    link->controlError = "MFC no respondio. Se puede volver a intentar.";
    link->retryAt = now+retryDelay;
  }
  link->wanted = request;
  if (!link->lease.empty())
    return nullptr;
  if (request && link->acquireRequest.empty() && now >= link->retryAt) {
    link->acquireRequest = send("acquire",ids.at(&v),*link);
    link->requested = now;
    if (link->acquireRequest.empty()) {
      link->controlError = "No se pudo enviar la solicitud a MFC.";
      link->retryAt = now+retryDelay;
    }
  }
  if (link->controlError)
    return link->controlError;
  if (!link->acquireRequest.empty())
    return "Solicitando control a MFC.";
  return link->busy ? rejection("busy") : nullptr;
}

inline void end(ULONGLONG now) {
  for (auto &[id,link] : links) {
    if (link.lease.empty() || !link.vehicle)
      continue;
    const auto &v = *link.vehicle;
    J state{{"extension",v.motion.extension},{"rotation",v.motion.rotation},
            {"elevation",v.motion.elevation},{"supports",v.outriggers.deployed() ? 1.f :
              v.outriggers.distance/outrigger544::totalTravel},
            {"retracting",v.outriggers.retracting},{"stop",link.stop},{"speed",link.speed},
            {"returning",link.returning},{"motion",link.moving}};
    const bool final = !link.moving && link.sent.value("motion",false);
    const bool critical = final || !link.wanted || link.stop != link.sent.value("stop",false);
    if (state != link.sent && (critical || now-link.sentAt >= 67)) {
      if (!send("update",id,link,{{"lease",link.lease},{"seq",link.seq+1},
          {"stationary",link.stationary || !v.moving},{"state",state}}).empty()) {
        link.sent = std::move(state);
        link.sentAt = now;
        ++link.seq;
      } else if (critical) {
        continue;
      }
    }
    if (!link.wanted) {
      if (!send("release",id,link,{{"lease",link.lease}}).empty())
        link.lease.clear();
    } else if (now-link.renewSent >= 650) {
      link.renewRequest = send("renew",id,link,{{"lease",link.lease}});
      if (!link.renewRequest.empty())
        link.renewSent = now;
    }
  }
}
}
