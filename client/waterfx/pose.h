#pragma once
namespace waterfx {
struct PoseOwner {
  BYTE *ped=nullptr,*clump=nullptr,*association=nullptr;
  ULONGLONG next=0;
};
inline void *hoseHierarchy=nullptr;
inline unsigned poseCount(const PoseOwner &owner,bool &owned,bool retireExternal=false){
  unsigned count=0;
  owned=false;
  if(!owner.clump||!hoseHierarchy)return 0;
  auto *item=rw<BYTE*>(0x4D15E0,owner.clump);
  for(unsigned i=0;item&&i<128;i++,item=rw<BYTE*>(0x4D6AB0,item)){
    if(field<void*>(item,0x14)!=hoseHierarchy)continue;
    ++count;
    if(item==owner.association)owned=true;
    else if(retireExternal){
      field<unsigned short>(item,0x2E)|=4;
      field<float>(item,0x1C)=-6.f;
    }
  }
  return count;
}
inline void releasePose(PoseOwner &owner,BYTE *livePed){
  bool owned=false;
  if(owner.association&&livePed&&livePed==owner.ped&&field<BYTE*>(livePed,0x18)==owner.clump){
    poseCount(owner,owned);
    if(owned){
      field<unsigned short>(owner.association,0x2E)|=4;
      field<float>(owner.association,0x1C)=-6.f;
    }
  }
  owner={};
}
inline bool maintainPose(PoseOwner &owner,ULONGLONG now,bool replace,unsigned &count){
  bool owned=false;
  count=poseCount(owner,owned,replace);
  if(owned)return false;
  if(owner.association){
    owner.association=nullptr;
    owner.next=now+750;
  }
  if(now<owner.next||count)return false;
  owner.next=now+750;
  auto *block=rw<BYTE*>(0x4D3940,"CHAINSAW");
  if(!block)return false;
  if(!block[0x10]){
    const int index=rw<int>(0x4D3990,"CHAINSAW");
    if(index>=0&&index<180)rw<void>(0x4087E0,25575+index,0);
    return false;
  }
  hoseHierarchy=rw<void*>(0x4D42F0,"csaw_part",block);
  if(!hoseHierarchy)return false;
  count=poseCount(owner,owned,replace);
  if(count)return false;

  // Preserve the original WaterFX partial pose at t=0 and its blend rates.
  auto *association=rw<BYTE*>(0x4D4330,owner.clump,hoseHierarchy,0x11);
  if(!association)return false;
  reinterpret_cast<void(__thiscall*)(BYTE*,float)>(0x4CEA80)(association,0.f);
  field<float>(association,0x24)=0.f;
  field<float>(association,0x28)=0.f;
  field<float>(association,0x18)=0.f;
  field<float>(association,0x1C)=6.5f;
  owner.association=association;
  count=1;
  return true;
}
}
