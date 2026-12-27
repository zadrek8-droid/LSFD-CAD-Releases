#pragma once
#include "display.h"

namespace apparatusCad {
void observe(void *);
void drawTankLights(void *, void (__thiscall *)(void *));
}
namespace mdt {
struct Profile {
  short model;
  S textureName;
  Vec offset, target, up;
  float fieldOfView, maxDistance;
  unsigned transitionMs;
  std::array<Vec,4> corners;
  bool engine11Keys;
};
inline constexpr std::array<short,3> supportedModels{407,544,416};
inline std::vector<Profile> profiles;
inline Vec localPoint(const J &p) {
  if (!p.is_array() || p.size()!=3)
    throw std::invalid_argument("MDT vector");
  Vec point{p[0].get<float>(),p[1].get<float>(),p[2].get<float>()};
  if (!std::isfinite(dot(point,point)) || dot(point,point)>400.f)
    throw std::invalid_argument("MDT vector range");
  return point;
}
inline void loadProfiles() {
  std::ifstream file(root+"Resources/MDT/vehicles.json");
  if (!file)
    return;
  const auto config=J::parse(file,nullptr,false);
  if (!config.is_object() || !config.contains("profiles") ||
      !config["profiles"].is_array())
    return;
  for (const auto &row:config["profiles"]) {
    try {
      Profile p{};
      const int model=row.at("model").get<int>();
      if (std::find(supportedModels.begin(),supportedModels.end(),model)==supportedModels.end())
        continue;
      p.model=short(model);
      p.textureName=row.at("screenTexture").get<S>();
      if (p.textureName.empty() || p.textureName.size()>=32 ||
          p.textureName.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=S::npos)
        continue;
      p.offset=localPoint(row.at("cameraOffset"));
      p.target=localPoint(row.at("cameraTarget"));
      p.up=localPoint(row.at("cameraUp"));
      p.fieldOfView=row.at("fieldOfView").get<float>();
      p.maxDistance=row.at("interactionDistance").get<float>();
      p.transitionMs=row.at("transitionDurationMs").get<unsigned>();
      const auto &corners=row.at("screenCorners");
      if (corners.size()!=4 || !corners.is_array() ||
          !(p.fieldOfView>=30.f && p.fieldOfView<=85.f) ||
          !(p.maxDistance>.1f && p.maxDistance<5.f) || p.transitionMs>2000u ||
          dot(p.up,p.up)<.1f)
        continue;
      for (std::size_t i=0;i<p.corners.size();++i)
        p.corners[i]=localPoint(corners[i]);
      const auto w=p.corners[1]-p.corners[0], h=p.corners[3]-p.corners[0];
      const auto normal=cross(w,h);
      if (dot(normal,normal)<.00000001f ||
          std::abs(dot(unit(normal),p.corners[2]-p.corners[0]))>.002f)
        continue;
      p.engine11Keys=p.model==407 && row.value("engine11FunctionKeys",false);
      profiles.push_back(std::move(p));
    } catch (const std::exception &) {
      diagnostic("Invalid MDT vehicle profile");
    }
  }
}

inline BYTE *vehicle=nullptr;
inline void *clump=nullptr;
inline Material *material=nullptr, *bodyMaterial=nullptr;
inline const Profile *profile=nullptr;
inline BYTE *camera=reinterpret_cast<BYTE *>(0xB6F028);
inline Vec initialPosition{}, initialDirection{}, initialUp{};
inline Vec eye{}, look{}, cameraUp{};
inline float fov=70.f, initialFov=70.f;
inline std::uint64_t openedAt=0;
inline bool hookReady=false, displayFailed=false, screenPowered=true;
inline float nighttimeBoost=.12f;
inline bool darkCab() {
  const auto hour=*reinterpret_cast<const BYTE *>(0xB70153);
  return hour>=20 || hour<6;
}
inline float originalNear=.9f;
inline void *rwCamera=nullptr;

inline void setNear(void *self,float distance) {
  if (self)
    reinterpret_cast<void *(__cdecl *)(void *,float)>(0x7EE1D0)(self,distance);
}
inline gps::Route route;

template<class T> inline T &at(void *base,std::size_t offset) {
  return *reinterpret_cast<T *>(static_cast<BYTE *>(base)+offset);
}
inline BYTE *passengerVehicle() {
  auto *ped=reinterpret_cast<BYTE *(__cdecl *)(int)>(0x56E210)(0);
  auto *car=reinterpret_cast<BYTE *(__cdecl *)(int,bool)>(0x56E0D0)(0,false);
  if (!ped || !car || at<float>(ped,0x540)<=0 || at<float>(car,0x4C0)<=0 ||
      at<BYTE *>(car,0x464)!=ped || !at<Matrix *>(car,0x14))
    return nullptr;
  return car;
}
inline void closeTerminal() {
  if (!vehicle)
    return;
  vehicle=nullptr;
  clump=nullptr;
  material=nullptr;
  bodyMaterial=nullptr;
  profile=nullptr;
  if (rwCamera==at<void *>(camera,0x954))
    setNear(rwCamera,originalNear);
  rwCamera=nullptr;
  reinterpret_cast<void (__thiscall *)(void *)>(0x50BAB0)(camera);
  if (mdtOwns)
    releaseCAD();
  releaseDisplay();
}
inline bool sampConnected() {
  SampFocus samp;
  BYTE *net=nullptr;
  if (!samp.identify() || !SampFocus::read(samp.base+0x2aca24,net) || !net)
    return false;
  return reinterpret_cast<int (__thiscall *)(void *)>(samp.base+0x2e60)(net)==5;
}
inline bool startTerminal() {
  auto *candidate=passengerVehicle();
  if (!candidate || !sampConnected())
    return false;
  auto *object=at<void *>(candidate,0x18);
  Material *screen=nullptr;
  profile=nullptr;
  for (const auto &entry:profiles) {
    if (entry.model != at<short>(candidate,0x22))
      continue;
    const auto delta=entry.target-entry.offset;
    if (dot(delta,delta)>entry.maxDistance*entry.maxDistance)
      continue;
    screen=screenMaterial(object,entry.textureName.c_str());
    if (screen) {
      profile=&entry;
      break;
    }
  }
  if (!profile || !createDisplay())
    return false;
  if (!acquireMdtInput()) {
    releaseDisplay();
    return false;
  }
  vehicle=candidate;
  clump=object;
  material=screen;
  bodyMaterial=profile->engine11Keys ? screenMaterial(clump,"lsfd_mdt_body") : nullptr;
  const BYTE active=at<BYTE>(camera,0x59);
  void *cam=camera+0x174+(active<3 ? active : 0)*0x238;
  initialPosition=at<Vec>(cam,0x19C);
  initialDirection=unit(at<Vec>(cam,0x190));
  initialUp=unit(at<Vec>(cam,0x1B4));
  initialFov=at<float>(cam,0xB4);
  rwCamera=at<void *>(camera,0x954);
  if (rwCamera) originalNear=at<float>(rwCamera,0x80);
  displayFailed=false;
  openedAt=GetTickCount64();
  look=at<Matrix *>(vehicle,0x14)->transform(profile->target);
  reinterpret_cast<void (__thiscall *)(void *,const Vec *,short,int)>(
      0x50C8B0)(camera,&look,2,1);
  return true;
}

inline void (__thiscall *processCamera)(void *);
inline void __fastcall cameraHook(void *self,void *) {
  if (self==camera && vehicle) {
    if (displayFailed || !sampConnected() || !safe || !mdtOwns || passengerVehicle()!=vehicle ||
        at<void *>(vehicle,0x18)!=clump ||
        at<short>(vehicle,0x22)!=profile->model) {
      closeTerminal();
    } else {
      const auto &matrix=*at<Matrix *>(vehicle,0x14);
      const auto pos=matrix.transform(profile->offset);
      const auto targetPoint=matrix.transform(profile->target);
      const auto elapsed=GetTickCount64()-openedAt;
      float t=std::min(1.f,float(elapsed)/std::max(1u,profile->transitionMs));
      t=t*t*(3.f-2.f*t);
      eye=initialPosition*(1-t)+pos*t;
      const auto direction=unit(initialDirection*(1-t)+unit(targetPoint-pos)*t);
      look=eye+direction;
      cameraUp=unit(initialUp*(1-t)+unit(matrix.direction(profile->up))*t);
      fov=initialFov*(1-t)+profile->fieldOfView*t;
      at<Vec>(camera,0x860)=look;
      at<Vec>(camera,0x86C)=eye;
      at<Vec>(camera,0x878)=cameraUp-Vec{0,0,1};
    }
  }
  if (self==camera && route.state!=gps::State::Idle &&
      route.state!=gps::State::Arrived) {
    if (auto *car=vehicle ? vehicle : passengerVehicle())
      route.update(at<Matrix *>(car,0x14)->position,GetTickCount64());
  }
  processCamera(self);
  if (self==camera && vehicle && rwCamera==at<void *>(camera,0x954))
    setNear(rwCamera,.08f);
}

inline void (__thiscall *fixedCamera)(void *,const Vec &,float,float,float);
inline void __fastcall fixedHook(void *self,void *,const Vec &targetPoint,
                                float orientation,float speed,float desired) {
  fixedCamera(self,targetPoint,orientation,speed,desired);
  const auto camIndex=at<BYTE>(camera,0x59);
  if (!vehicle || camIndex>=3 || self!=camera+0x174+camIndex*0x238)
    return;
  const auto front=unit(look-eye);
  const auto right=unit(cross(front,cameraUp));
  if (dot(right,right)<.5f)
    return;
  at<float>(self,0xB4)=fov;
  at<Vec>(self,0x190)=front;
  at<Vec>(self,0x19C)=eye;
  at<Vec>(self,0x1B4)=unit(cross(right,front));
}

inline void (__thiscall *renderVehicle)(void *);
inline void __fastcall vehicleHook(void *self,void *) {
  if(!qa) apparatusCad::observe(self);
  if (self != vehicle || !safe || !populated ||
      at<void *>(self,0x18)!=clump) {
    apparatusCad::drawTankLights(self,renderVehicle);
    return;
  }
  const auto original=*material;
  auto *body=bodyMaterial;
  auto *originalBodyTexture=body ? body->texture : nullptr;
  const float originalBodyAmbient=body ? body->ambient : 0.f;
  const bool dark=darkCab();
  if (body && dark) body->ambient=std::max(body->ambient,1.18f);
  if (originalBodyTexture && originalBodyTexture->dictionary && (dark || screenPowered)) {
    using FindTexture=Texture *(__cdecl *)(void *,const char *);
    const char *name=dark ? (screenPowered ? "lsfd_mdt_body_night_on" : "lsfd_mdt_body_night")
                          : "lsfd_mdt_body_on";
    if (auto *variant=reinterpret_cast<FindTexture>(0x7F39F0)(originalBodyTexture->dictionary,name))
      body->texture=variant;
  }
  material->texture=texture;
  material->red=material->green=material->blue=screenPowered ? 255 : 0;
  material->ambient=screenPowered ? (dark ? 1.f+nighttimeBoost : 1.f) : 0.f;
  material->diffuse=screenPowered ? .30f : 0.f;
  apparatusCad::drawTankLights(self,renderVehicle);
  *material=original;
  if (body) {
    body->ambient=originalBodyAmbient;
    body->texture=originalBodyTexture;
  }
}
inline bool installHooks() {
  return MH_CreateHook(reinterpret_cast<void *>(0x52B730),
             reinterpret_cast<void *>(cameraHook),reinterpret_cast<void **>(&processCamera))==MH_OK &&
         MH_CreateHook(reinterpret_cast<void *>(0x51D470),
             reinterpret_cast<void *>(fixedHook),reinterpret_cast<void **>(&fixedCamera))==MH_OK &&
         MH_CreateHook(reinterpret_cast<void *>(0x6D0E60),
             reinterpret_cast<void *>(vehicleHook),reinterpret_cast<void **>(&renderVehicle))==MH_OK;
}

inline bool project(const Matrix &matrix,const std::array<Vec,4> &local,
                    std::array<Vec,4> &screen) {
  using Project=bool (__cdecl *)(const Vec &,Vec *,float *,float *,bool,bool);
  const auto draw=reinterpret_cast<Project>(0x70CE30);
  for (std::size_t i=0;i<local.size();++i) {
    float w,h;
    if (!draw(matrix.transform(local[i]),&screen[i],&w,&h,false,false) ||
        !std::isfinite(screen[i].x) || !std::isfinite(screen[i].y) ||
        !std::isfinite(screen[i].z) || screen[i].z<.08f)
      return false;
  }
  return true;
}
}
