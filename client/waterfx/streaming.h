#pragma once
#include <future>
#include <thread>

namespace waterfx {
inline constexpr const char *waterImages[]={"water_droplets_atlas","water_streaks_atlas",
  "water_mist_atlas","surface_splash","ground_impact","breakup","mist_expansion",
  "water_core","water_turbulence","water_distortion","water_normal"};
struct WaterImage {
  int width=0,levels=0;
  std::vector<char> pixels;
};
inline WaterImage readWaterImage(const std::filesystem::path &base,int index,int quality){
  std::ifstream file(base/(std::string(waterImages[index])+".dds"),std::ios::binary);
  DWORD header[32]{};
  int width=index<LayerCount?2048:1024;
  if(!file.read(reinterpret_cast<char*>(header),128)||header[0]!=0x20534444||
     header[1]!=124||header[3]!=unsigned(width)||header[4]!=unsigned(width)||
     header[22]!=32||header[23]!=0xff0000||header[26]!=0xff000000)return {};
  const int skip=index>=LayerCount?3:quality==0?2:quality==1?1:quality==2&&index>=Crown?1:0;
  for(int i=0;i<skip;++i,width/=2)file.seekg(width*width*4,std::ios::cur);
  const int levels=index>=LayerCount?1:int(header[7])-skip;
  if(levels<1||levels>8)return {};
  size_t size=0;
  for(int i=0;i<levels;++i)size+=size_t(width>>i)*(width>>i)*4;
  WaterImage image{width,levels,std::vector<char>(size)};
  if(!file.read(image.pixels.data(),size))return {};
  return image;
}

// Only the byte reader runs off-thread. DX9 objects belong to the game thread.
struct WaterUpload {
  enum class Result { Pending, Ready, Failed };
  static constexpr size_t bytesPerFrame=2*1024*1024;
  std::future<WaterImage> read;
  std::array<IDirect3DTexture9*,LayerCount> atlas{};
  decltype(GPU::fields) fields{};
  WaterImage image;
  int level=-1,index=0,mip=0,row=0;
  size_t offset=0;
  bool preload=false;
  const char *error="";

  void clear(){
    for(auto &texture:atlas)GPU::drop(texture);
    // This future came from a packaged_task, so dropping it never joins the worker.
    read={};
    image={};
    level=-1;
    index=mip=row=0;
    offset=0;
    preload=false;
  }
  Result fail(const char *reason){
    error=reason;
    clear();
    return Result::Failed;
  }
  Result advance(IDirect3DDevice9 *device,GPU &gpu,const std::filesystem::path &base,int quality){
    // Let an in-flight read finish before starting a new quality.
    if(level!=quality){
      if(read.valid()&&read.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
        return Result::Pending;
      clear();
      level=quality;
    }
    if(preload){
      atlas[index]->PreLoad();
      preload=false;
      ++index;
      return Result::Pending;
    }
    if(index==LayerCount+4){
      if(FAILED(gpu.createDeviceObjects(device)))return fail("DX9 vertex buffer / state block");
      gpu.batch.reserve(GPU::capacity);
      gpu.atlasSwap(atlas);
      gpu.fields=fields;
      gpu.level=quality;
      gpu.loading="Ready";
      clear();
      return Result::Ready;
    }
    gpu.loading=waterImages[index];
    if(!image.width){
      if(!read.valid()){
        std::packaged_task<WaterImage()> task([base,slot=index,quality]{
          SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
          return readWaterImage(base,slot,quality);
        });
        auto pending=task.get_future();
        std::thread(std::move(task)).detach();
        read=std::move(pending);
        return Result::Pending;
      }
      if(read.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return Result::Pending;
      image=read.get();
      if(!image.width)return fail(waterImages[index]);
      if(index>=LayerCount){
        std::memcpy(fields[index-LayerCount].data(),image.pixels.data(),image.pixels.size());
        image={};
        ++index;
        return Result::Pending;
      }
      if(FAILED(device->CreateTexture(image.width,image.width,image.levels,0,D3DFMT_A8R8G8B8,
        D3DPOOL_MANAGED,&atlas[index],nullptr)))return fail(waterImages[index]);
      return Result::Pending;
    }
    const int width=image.width>>mip;
    const int rows=std::min(width-row,int(bytesPerFrame/(width*4)));
    const RECT part{0,row,width,row+rows};
    D3DLOCKED_RECT lock{};
    if(FAILED(atlas[index]->LockRect(mip,&lock,&part,0)))return fail(waterImages[index]);
    for(int i=0;i<rows;++i){
      std::memcpy(static_cast<char*>(lock.pBits)+lock.Pitch*i,image.pixels.data()+offset,width*4);
      offset+=width*4;
    }
    if(FAILED(atlas[index]->UnlockRect(mip)))return fail(waterImages[index]);
    row+=rows;
    if(row==width){
      row=0;
      if(++mip==image.levels){
        mip=0;
        offset=0;
        image={};
        preload=true;
      }
    }
    return Result::Pending;
  }
};
}
