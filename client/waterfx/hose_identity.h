#pragma once
#include "config.h"

namespace waterfx::serverHose {
struct Mount {
  int slot=-1, model=0, bone=0;
  std::array<float,9> transform{};
  BYTE *wrapper=nullptr, *entity=nullptr;
  bool hand=false;

  ConfigJson profile() const {
    return {{"dynamic",slot>=10},{"model",model},{"bone",bone},{"transform",transform}};
  }
  bool same(const Mount &other) const {
    return slot==other.slot && wrapper==other.wrapper && entity==other.entity &&
           model==other.model && bone==other.bone && transform==other.transform;
  }
};

inline bool has(const std::vector<Mount> &set,const Mount &mount){
  return std::any_of(set.begin(),set.end(),[&](const Mount &entry){return entry.same(mount);});
}

inline bool isCommand(const char *line){
  constexpr char name[]="/manguera";
  return line && !_strnicmp(line,name,sizeof(name)-1) &&
    (line[sizeof(name)-1]=='\0'||line[sizeof(name)-1]==' '||line[sizeof(name)-1]=='\t');
}

inline Mount identify(const std::vector<Mount> &seen,const std::vector<Mount> &previous,
                      const std::vector<Mount> &after,const ConfigJson &learned){
  if(seen.size()==1&&has(after,seen.front())&&has(previous,seen.front()))
    return seen.front();
  if(learned.is_null())return {};
  Mount match;
  for(const auto &mount:seen){
    if(!has(after,mount)||!has(previous,mount)||mount.profile()!=learned)continue;
    if(match.entity)return {};
    match=mount;
  }
  return match;
}
}
