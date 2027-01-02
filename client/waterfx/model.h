#pragma once
#include "dx9.h"
#include "resources.h"

namespace waterfx {
template<class Result,class... Args>
inline Result rw(unsigned address,Args... args){
  return reinterpret_cast<Result(__cdecl*)(Args...)>(address)(args...);
}
struct Attachment {
  Point offset{}, angles{};
  Point scale{1,1,1};
  Frame apply(const Frame &bone) const {
    const float x=angles.x*tau/360, y=angles.y*tau/360, z=angles.z*tau/360;
    const float a=std::cos(x),b=std::sin(x),c=std::cos(y),d=std::sin(y),e=std::cos(z),f=std::sin(z);
    return {bone.rotate({c*e,c*f,-d})*scale.x,0,
            bone.rotate({b*d*e-a*f,b*d*f+a*e,b*c})*scale.y,0,
            bone.rotate({a*d*e+b*f,a*d*f-b*e,a*c})*scale.z,0,bone.apply(offset),0};
  }
};
struct NozzleFiles {
  std::vector<char> dff,txd;
  Pose outlet{};
  bool valid=false;
  static std::vector<char> read(const std::filesystem::path &path){
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const auto size=file.tellg();
    if(size<12||size>16*1024*1024)return {};
    std::vector<char> bytes(static_cast<size_t>(size));
    if(!file.seekg(0).read(bytes.data(),size))return {};
    return bytes;
  }
  static NozzleFiles load(const std::filesystem::path &base){
    NozzleFiles files;
    files.dff=read(base/"lsfd_hose_ribbed.dff");
    files.txd=read(base/"lsfd_hose_ribbed.txd");
    std::ifstream model(base/"nozzle.wfx",std::ios::binary);
    DWORD tag=0,count=0;
    model.read(reinterpret_cast<char*>(&tag),4)
      .read(reinterpret_cast<char*>(&files.outlet),sizeof files.outlet)
      .read(reinterpret_cast<char*>(&count),4);
    files.valid=bool(model)&&tag==0x31584657&&count==4&&
      len(files.outlet.origin)<1.f&&std::abs(len(files.outlet.axis)-1)<.001f;
    return files;
  }
};
struct NozzleAsset {
  void *dict=nullptr,*clump=nullptr;
  unsigned geometries=0,atomics=0;
  unsigned submissions=0;
  float radius=0;
  std::string error="Not loaded";
  std::string path;
  bool attempted=false;
  struct Sphere {Point center;float radius;};
  void clear(){
    if(clump)rw<int>(0x74A310,clump);
    if(dict)rw<int>(0x7F36A0,dict);
    clump=dict=nullptr;
    attempted=false;geometries=atomics=submissions=0;radius=0;
  }

  static std::vector<char> stock(const char *name){
    const auto game = moduleDirectory(nullptr);
    if(game.empty())return {};
    std::ifstream img(game/"models"/"gta3.img",std::ios::binary);
    char magic[4];uint32_t count=0;
    if(!img.read(magic,4).read((char*)&count,4)||memcmp(magic,"VER2",4)||count>100000)return {};
    struct Entry {uint32_t sector;uint16_t sectors,archive;char name[24];};
    static_assert(sizeof(Entry)==32);
    for(uint32_t i=0;i<count;i++){
      Entry row{};
      if(!img.read((char*)&row,sizeof row))return {};
      if(strncmp(name,row.name,sizeof row.name))continue;
      const auto sectors=row.sectors?row.sectors:row.archive;
      if(!sectors||sectors>512)return {};
      std::vector<char> bytes(sectors*2048u);
      img.seekg(uint64_t(row.sector)*2048);
      if(img.read(bytes.data(),bytes.size()))return bytes;
      return {};
    }
    return {};
  }

  static void *read(const std::vector<char> &bytes,unsigned type,unsigned loader,std::string &error){
    struct Memory {const void *start;unsigned length;};
    if(bytes.empty()){error="Model file unavailable";return nullptr;}
    Memory memory{bytes.data(),unsigned(bytes.size())};
    void *stream=rw<void*>(0x7ECEF0,3,1,&memory);
    if(!stream){error="RenderWare memory stream open failed";return nullptr;}
    void *result=nullptr;
    if(rw<int>(0x7ED2D0,stream,type,static_cast<unsigned*>(nullptr),static_cast<unsigned*>(nullptr)))
      result=rw<void*>(loader,stream);
    rw<int>(0x7ECE20,stream,static_cast<void*>(nullptr));
    if(!result)error="RenderWare chunk decode failed";
    return result;
  }

  static void *__cdecl inspect(void *atomic,void *data){
    auto &asset=*static_cast<NozzleAsset*>(data);
    ++asset.atomics;
    if(*reinterpret_cast<void**>(static_cast<BYTE*>(atomic)+0x18))++asset.geometries;
    return atomic;
  }
  bool load(const NozzleFiles &files,bool vanilla){
    if(attempted)return clump&&geometries;
    attempted=true;
    path=vanilla?"models/gta3.img (bat.dff + bat.txd)":"Resources/WaterFX/lsfd_hose_ribbed";
    dict=vanilla?read(stock("bat.txd"),0x16,0x804C30,error):read(files.txd,0x16,0x804C30,error);
    if(!dict){error="TXD: "+error;return false;}
    auto previous=rw<void*>(0x7F3A90);
    rw<void*>(0x7F3A70,dict);
    clump=vanilla?read(stock("bat.dff"),0x10,0x74B420,error):read(files.dff,0x10,0x74B420,error);
    rw<void*>(0x7F3A70,previous);
    if(!clump){error="DFF: "+error;return false;}
    rw<void*>(0x749B70,clump,inspect,this);
    error=geometries?"":"No renderable geometry";
    return geometries!=0;
  }
  static void *__cdecl bounds(void *atomic,void *data){
    auto &asset=*static_cast<NozzleAsset*>(data);
    auto sphere=rw<const Sphere*>(0x749330,atomic);
    if(sphere)asset.radius=std::max(asset.radius,sphere->radius);
    return atomic;
  }
  void submit(Frame pose,bool measureBounds=false){
    if(!clump||!geometries)return;
    // The clump root is RwObject.parent. Keep RW in charge of dirty-frame synchronization.
    void *frame=*reinterpret_cast<void**>(static_cast<BYTE*>(clump)+4);
    if(!frame){error="Clump has no root frame";return;}
    rw<Frame*>(0x7F18A0,&pose);
    rw<void*>(0x7F0F70,frame,&pose,0);
    rw<void*>(0x7F0990,frame);
    if(measureBounds){
      radius=0;
      rw<void*>(0x749B70,clump,bounds,this);
    }

    // These states are cached by RenderWare. Restore through the same API.
    constexpr unsigned states[]={D3DRS_COLORWRITEENABLE,D3DRS_ZENABLE,D3DRS_ZWRITEENABLE};
    constexpr unsigned values[]={15,D3DZB_TRUE,TRUE};
    unsigned saved[3]{};
    for(int i=0;i<3;i++){
      rw<void>(0x7FC320,states[i],&saved[i]);
      rw<void>(0x7FC2D0,states[i],values[i]);
    }
    if(rw<void*>(0x749B20,clump))++submissions;
    for(int i=0;i<3;i++)rw<void>(0x7FC2D0,states[i],saved[i]);
  }
};
} // namespace waterfx
