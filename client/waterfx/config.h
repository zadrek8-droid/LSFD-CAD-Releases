#pragma once
#include "model.h"
#include <filesystem>
#include <json.hpp>
#include <shlobj.h>

namespace waterfx {
using ConfigJson=nlohmann::json;
inline constexpr Attachment defaultMount{{0,.096800f,-.064500f},
  {-20.322599f,-11.612900f,-31.935499f},{1.318500f,1.318500f,1.318500f}};

inline std::filesystem::path configDirectory(){
  wchar_t folder[MAX_PATH]{};
  if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,folder)))return {};
  return std::filesystem::path(folder)/L"LSFD CAD"/L"WaterFX";
}

inline DWORD writeConfig(const std::filesystem::path &path,const ConfigJson &data){
  if(path.empty()||!path.is_absolute())return ERROR_PATH_NOT_FOUND;
  const auto content=data.dump(2);
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(),ec);
  if(ec)return ec.value();
  wchar_t temporary[MAX_PATH]{};
  if(!GetTempFileNameW(path.parent_path().c_str(),L"wfx",0,temporary))return GetLastError();
  HANDLE file=CreateFileW(temporary,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  DWORD error=ERROR_SUCCESS,written=0;
  if(file==INVALID_HANDLE_VALUE)error=GetLastError();
  else{
    if(!WriteFile(file,content.data(),DWORD(content.size()),&written,nullptr))error=GetLastError();
    else if(written!=content.size())error=ERROR_WRITE_FAULT;
    else if(!FlushFileBuffers(file))error=GetLastError();
    if(!CloseHandle(file)&&!error)error=GetLastError();
  }
  if(!error && !MoveFileExW(temporary,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
    error=GetLastError();
  if(error)DeleteFileW(temporary);
  return error;
}

inline ConfigJson mountJson(const Attachment &a){
  return {{"position",{a.offset.x,a.offset.y,a.offset.z}},
          {"rotation",{a.angles.x,a.angles.y,a.angles.z}},{"scale",a.scale.x}};
}
inline float bounded(float value,float lo,float hi){
  if(!std::isfinite(value))throw std::runtime_error("non-finite setting");
  return std::clamp(value,lo,hi);
}
inline Attachment decodeMount(const ConfigJson &data){
  auto position=data.at("position").get<std::array<float,3>>();
  auto rotation=data.at("rotation").get<std::array<float,3>>();
  for(float &value:position)value=bounded(value,-2,2);
  for(float &value:rotation)value=bounded(value,-180,180);
  const auto &scale=data.at("scale");
  float uniform;
  if(scale.is_number())uniform=bounded(scale.get<float>(),.05f,4.f);
  else{
    auto axes=scale.get<std::array<float,3>>();
    for(float &value:axes)value=bounded(value,.05f,4.f);
    uniform=(axes[0]+axes[1]+axes[2])/3;
  }
  return {{position[0],position[1],position[2]},{rotation[0],rotation[1],rotation[2]},
          {uniform,uniform,uniform}};
}

struct LockSettings {bool enabled=true;float seconds=5;};
struct SoundSettings {bool enabled=true;int volume=70;};
inline ConfigJson studioJson(const Settings &settings,float sensitivity,LockSettings lock,SoundSettings sound){
  ConfigJson data={{"quality",settings.quality},{"budget",settings.budget},{"aimSensitivity",sensitivity}};
  data["waterSound"]=sound.enabled;
  data["waterVolume"]=sound.volume;
  data["continuousFlowLock"]=lock.enabled;
  data["flowLockActivationTime"]=lock.seconds;
  for(const auto &control:sliders)data[control.name]=settings.*control.value;
  return data;
}
inline void decodeStudio(const ConfigJson &data,Settings &settings,float &sensitivity,LockSettings &lock,SoundSettings &sound){
  Settings decoded;
  for(const auto &control:sliders)
    decoded.*control.value=bounded(data.value(control.name,decoded.*control.value),control.lo,control.hi);
  decoded.quality=std::clamp(data.value("quality",2),0,3);
  decoded.budget=std::clamp(data.value("budget",limits[decoded.quality]),128,8192);
  const LockSettings decodedLock{data.value("continuousFlowLock",true),
    bounded(data.value("flowLockActivationTime",5.f),2,10)};
  const SoundSettings decodedSound{data.value("waterSound",true),std::clamp(data.value("waterVolume",70),0,100)};
  sensitivity=bounded(data.value("aimSensitivity",.18f),.03f,.8f);
  lock=decodedLock;
  sound=decodedSound;
  settings=decoded;
}
}
