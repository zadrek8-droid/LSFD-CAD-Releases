#pragma once
#include "config.h"

namespace waterfx::serverHose {
struct Mount {
  int slot=-1, model=0, bone=0;
  std::array<float,9> transform{};
  BYTE *wrapper=nullptr, *entity=nullptr;
  bool hand=false,linked=false,visible=true;
  int gameModel=0;
  BYTE *parent=nullptr;
  Point position{};
  bool positioned=false;

  ConfigJson profile() const {
    return {{"dynamic",slot>=10},{"model",model},{"bone",bone},{"transform",transform}};
  }
  bool same(const Mount &other) const {
    return slot==other.slot && linked==other.linked &&
           model==other.model && bone==other.bone && transform==other.transform;
  }
};

inline bool changed(const Mount &a,const Mount &b){
  return !a.same(b)||a.wrapper!=b.wrapper||a.entity!=b.entity||
    a.gameModel!=b.gameModel||a.parent!=b.parent||a.visible!=b.visible||
    a.positioned!=b.positioned||
    (!a.linked&&a.positioned&&b.positioned&&len(a.position-b.position)>.2f);
}

inline bool eligible(const Mount &mount){
  return mount.entity&&mount.visible&&mount.linked&&mount.hand;
}

inline bool has(const std::vector<Mount> &set,const Mount &mount){
  return std::any_of(set.begin(),set.end(),[&](const Mount &entry){return entry.same(mount);});
}

inline bool isCommand(const char *line){
  constexpr char name[]="/manguera";
  return line && !_strnicmp(line,name,sizeof(name)-1) &&
    (line[sizeof(name)-1]=='\0'||line[sizeof(name)-1]==' '||line[sizeof(name)-1]=='\t');
}

inline bool sameVisibleMount(const std::vector<Mount> &set,const Mount &mount){
  return std::any_of(set.begin(),set.end(),[&](const Mount &entry){
    return eligible(entry)&&entry.same(mount);
  });
}

inline Mount uniqueHose(const std::vector<Mount> &mounts,const ConfigJson &signature){
  Mount match;
  for(const auto &mount:mounts){
    if(!eligible(mount)||(!signature.is_null()&&mount.profile()!=signature))continue;
    if(match.entity)return {};
    match=mount;
  }
  return match;
}

// SARP registers the seven attached water meshes against GTA's waterfall model.
inline constexpr int waterMeshBase=19840;
inline bool handWaterMesh(const Mount &mount,int base){
  return mount.slot>=0&&mount.slot<10&&mount.bone==6&&eligible(mount)&&base==waterMeshBase;
}

inline Mount remoteNozzle(const std::vector<Mount> &mounts,const ConfigJson &signature){
  if(signature.is_object()){
    const auto exact=uniqueHose(mounts,signature);
    if(exact.entity)return exact;
    const auto model=signature.find("model");
    const auto bone=signature.find("bone");
    const auto dynamic=signature.find("dynamic");
    Mount sameAsset;
    for(const auto &mount:mounts){
      if(!eligible(mount)||model==signature.end()||bone==signature.end()||
         dynamic==signature.end()||mount.model!=*model||mount.bone!=*bone||
         (mount.slot>=10)!=*dynamic)continue;
      if(sameAsset.entity)return {};
      sameAsset=mount;
    }
    if(sameAsset.entity)return sameAsset;
  }
  Mount known;
  for(const auto &mount:mounts){
    if(!eligible(mount)||mount.slot>=10||mount.bone!=6||
       (mount.model!=-1476&&mount.model!=-1477))continue;
    if(known.entity)return {};
    known=mount;
  }
  return known.entity?known:uniqueHose(mounts,{});
}

constexpr bool hoseMissingLongEnough(ULONGLONG now,ULONGLONG since,bool withdrawal){
  return since&&now>=since&&now-since>=(withdrawal?600:1500);
}

inline Mount identify(const std::vector<Mount> &seen,const std::vector<Mount> &previous,
                      const std::vector<Mount> &after,const ConfigJson &learned){
  Mount match,known;
  unsigned matches=0,knownMatches=0;
  for(const auto &live:after){
    if(!eligible(live)||!has(seen,live)||!sameVisibleMount(previous,live))continue;
    match=live;
    ++matches;
    if(live.profile()==learned){
      known=live;
      ++knownMatches;
    }
  }
  if(matches==1)return match;
  return knownMatches==1?known:Mount{};
}
}
