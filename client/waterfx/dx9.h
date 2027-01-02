#pragma once
#include "flow.h"
#include <d3d9.h>
#include <fstream>
#include <string>
#include <cstring>
#include <filesystem>
namespace waterfx {
struct Frame {
  Point x;DWORD a;Point y;DWORD b;Point z;DWORD c;Point pos;DWORD d;
  Point rotate(Point v)const{return x*v.x+y*v.y+z*v.z;}
  Point apply(Point v)const{return pos+rotate(v);}
};
static_assert(sizeof(Frame)==64);
struct Vertex {Point p;DWORD color;float u,v;};
struct ModelVertex {Point p,n;float u,v;};
struct Part {IDirect3DTexture9 *tex=nullptr;std::vector<ModelVertex> mesh;};
struct GPU {
  IDirect3DVertexBuffer9 *vb=nullptr;
  IDirect3DStateBlock9 *state=nullptr;
  IDirect3DTexture9 *atlas[LayerCount]{};
  Part parts[4];
  Pose local{};
  std::array<std::array<DWORD,128*128>,4> fields{};
  std::vector<Vertex> batch;
  int level=-1;
  bool debug=false, markers=false, opaque=false;
  bool visible[LayerCount]{true,true,true,true,true,true,true};
  bool coreVisible=true;
  unsigned draws=0,submissions=0;
  float lightLevel=1;
  HRESULT lastError=S_OK;
  bool check(HRESULT hr){
    if(FAILED(hr)){drawError=lastError=hr;return false;}
    return true;
  }
  Pose emitter(const Frame &hand)const{return {hand.apply(local.origin),unit(hand.rotate(local.axis))};}
  HRESULT drawError=S_OK;
  const char *loading="Idle";
  static constexpr UINT capacity=8192*6;
  template<class T> static void drop(T *&p){if(p)p->Release();p=nullptr;}
  void releaseDeviceObjects(){
    drop(state);drop(vb);
    draws=submissions=0;
  }
  HRESULT createDeviceObjects(IDirect3DDevice9 *d){
    if(vb && state)return S_OK;
    releaseDeviceObjects();
    HRESULT hr=d->CreateVertexBuffer(capacity*sizeof(Vertex),D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY,
      0,D3DPOOL_DEFAULT,&vb,nullptr);
    if(SUCCEEDED(hr))hr=d->CreateStateBlock(D3DSBT_ALL,&state);
    if(FAILED(hr)){releaseDeviceObjects();lastError=hr;}
    return hr;
  }
  void reset(){
    releaseDeviceObjects();
    for(auto &p:parts)drop(p.tex);
    for(auto &p:atlas)drop(p);
    level=-1;draws=submissions=0;
  }
  void atlasSwap(std::array<IDirect3DTexture9*,LayerCount> &textures){
    std::swap_ranges(std::begin(atlas),std::end(atlas),textures.begin());
  }
  static bool readPixels(std::istream &in,IDirect3DTexture9 *tex,int mip,int width,int height){
    D3DLOCKED_RECT locked;
    if(FAILED(tex->LockRect(mip,&locked,nullptr,0)))return false;
    for(int i=0;i<height && in;i++)in.read((char*)locked.pBits+locked.Pitch*i,width*4);
    return SUCCEEDED(tex->UnlockRect(mip)) && bool(in);
  }
  std::string loadError;
  bool load(IDirect3DDevice9 *d,const std::filesystem::path &base,int q,bool fixtureModel=true){
    reset();
    batch.reserve(capacity);
    loading="nozzle.wfx";
    loadError.clear();
    std::ifstream model(base/"nozzle.wfx",std::ios::binary);
    if(!model){loadError="cannot open";return false;}
    DWORD tag=0,count=0;
    model.read((char*)&tag,4).read((char*)&local,sizeof local).read((char*)&count,4);
    if(!model||!(len(local.origin)<1.f)||tag!=0x31584657||count!=4||!(std::abs(len(local.axis)-1)<.001f)){
      loadError="invalid WFX1 header";return false;
    }
    if(fixtureModel)for(auto &part:parts){
      UINT w=0,h=0,n=0;
      model.read((char*)&w,4).read((char*)&h,4).read((char*)&n,4);
      if(!model||!n||n>10000||n%3||w!=h||(w!=256&&w!=128))return false;
      if(FAILED(d->CreateTexture(w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&part.tex,nullptr))||
         !readPixels(model,part.tex,0,w,h))return false;
      part.mesh.resize(n);
      if(!model.read((char*)part.mesh.data(),n*sizeof(ModelVertex)))return false;
    }
    const char *files[]={"water_droplets_atlas","water_streaks_atlas","water_mist_atlas",
      "surface_splash","ground_impact","breakup","mist_expansion",
      "water_core","water_turbulence","water_distortion","water_normal"};
    for(int i=0;i<LayerCount+4;i++){
      loading=files[i];
      std::ifstream file(base/(std::string(files[i])+".dds"),std::ios::binary);
      if(!file){loadError="cannot open";return false;}
      DWORD head[32]{};
      int w=i<LayerCount?2048:1024;
      if(!file.read((char*)head,128)||head[0]!=0x20534444 || head[1]!=124 || head[3]!=unsigned(w)||
         head[4]!=unsigned(w)||head[22]!=32||head[23]!=0xff0000||head[26]!=0xff000000)return false;
      int skip=i>=LayerCount?3:q==0?2:q==1?1:q==2&&i>=Crown?1:0;
      for(int k=0;k<skip;k++,w/=2)file.seekg(w*w*4,std::ios::cur);
      if(i>=LayerCount){
        if(!file.read((char*)fields[i-LayerCount].data(),128*128*4))return false;
        continue;
      }
      int mips=int(head[7])-skip;
      if(mips<1||mips>8||FAILED(d->CreateTexture(w,w,mips,0,D3DFMT_A8R8G8B8,
          D3DPOOL_MANAGED,&atlas[i],nullptr)))return false;
      for(int k=0;k<mips;k++,w/=2)if(!readPixels(file,atlas[i],k,w,w))return false;
    }
    loading="DX9 vertex buffer / state block";
    if(FAILED(createDeviceObjects(d)))return false;
    loading="Ready";
    level=q;
    return true;
  }
  void flush(IDirect3DDevice9 *d,IDirect3DTexture9 *tex){
    if(batch.empty())return;
    for(size_t offset=0;offset<batch.size();offset+=capacity){
      void *dst=nullptr;
      const UINT count=UINT(std::min<size_t>(capacity,batch.size()-offset));
      const UINT bytes=count*sizeof(Vertex);
      ++submissions;
      if(check(vb->Lock(0,bytes,&dst,D3DLOCK_DISCARD))){
        memcpy(dst,batch.data()+offset,bytes);
        if(check(vb->Unlock()) && check(d->SetTexture(0,tex)) &&
            check(d->SetStreamSource(0,vb,0,sizeof(Vertex))) &&
            check(d->DrawPrimitive(D3DPT_TRIANGLELIST,0,count/3)))++draws;
      }
    }
    batch.clear();
  }
  static DWORD tint(float value,float alpha){
    int v=int(255*sat(value));
    return D3DCOLOR_ARGB(int(255*sat(alpha)),v*96/100,v*99/100,v);
  }
  void stream(const Flow &flow,Point eye,const Settings &s,bool remote=false){
    Vertex prev[13]{},row[13]{};
    const int sides=6+2*s.quality;
    const Ring *before=nullptr;
    if(flow.rings.empty())return;
    // Join the last simulated section to the current outlet, even above 120 Hz.
    Ring head=flow.rings.back();
    bool join=flow.active && head.id==flow.id && !Flow::through(head.wall,flow.last.origin);
    head.p=flow.last.origin;head.v=flow.last.axis*len(head.v);head.age=0;
    head.side=perpendicular(flow.last.axis);
    for(size_t i=0;i<flow.rings.size()+size_t(join);++i){
      const auto &r=i<flow.rings.size()?flow.rings[i]:head;
      Point axis=unit(r.v),up=unit(cross(axis,r.side)),side=cross(up,axis);
      float t=r.age/r.life;
      const auto toEye=unit(eye-r.p);
      const float fade=remote?1.f:sat((s.range+12-len(eye-r.p))*.2f);
      bool connected=before && before->id==r.id && len(before->p-r.p)<.62f;
      for(int j=0;j<=sides;j++){
        float a=tau*j/sides;
        int k=(int(r.phase*4)&127)+128*((j%sides)*128/sides);
        auto mask=fields[0][k],noise=fields[1][k],warp=fields[2][k],normal=fields[3][k];
        float grain=((noise>>16)&255)/255.f-.5f;
        float h=((warp>>8)&255)/255.f-.5f;
        Point n=side*std::cos(a)+up*std::sin(a);
        float radius=r.r*sat(2.35f*(1-t))*std::max(.12f,1+s.noise*(grain*.68f+h*.49f+
            .21f*std::sin(3*a+r.phase)+.14f*std::cos(7*a-2*r.phase))+t*.42f*std::sin(r.phase*3));
        Point tangent=cross(axis,n);
        auto signedByte=[](DWORD data,int shift){return ((data>>shift)&255)/127.5f-1;};
        Point perturbed=unit(n*signedByte(normal,0)+axis*signedByte(normal,16)+tangent*signedByte(normal,8));
        float fresnel=1-std::abs(dot(perturbed,toEye));
        float crest=((mask>>8)&255)/255.f;
        float glint=sat(dot(perturbed,unit(toEye+Point{-.4f,.35f,.84f}))+.22f*grain);
        float spec=std::pow(glint,12.f+24.f*(normal>>24)/255.f);
        row[j]={r.p+n*radius,tint(lightLevel*(.54f+.16f*crest+.27f*fresnel)+.5f*spec,
            fade*s.opacity*sat((1-t)*1.6f)*(.10f+.28f*fresnel+.25f*(mask>>24)/255.f+.25f*spec)),0,0};
        if(j && connected){
          batch.insert(batch.end(),{prev[j-1],prev[j],row[j],prev[j-1],row[j],row[j-1]});
        }
      }
      // Tapered filaments from the production core reference, carried by each section.
      if(connected)for(int l=1;l<=2+s.quality;l++){
        auto edge=[&](const Ring &q,float sign){
          float u=q.age/q.life,az=l*2.4f+.29f*std::sin(q.phase*.6f+l);
          Point radial=q.side*std::cos(az)+unit(cross(unit(q.v),q.side))*std::sin(az);
          float distance=q.age*len(q.v);
          Point center=q.p+radial*(q.r*.68f+distance*(.004f+.003f*l+q.flare*.72f));
          Point width=unit(cross(q.v,eye-center))*(sign*q.r*.39f*sat((1-u)*1.8f));
          float alpha=fade*s.opacity*(1-u)*(.24f+.17f*std::sin(q.phase*2.21f+l));
          return Vertex{center+width,tint(.97f*lightLevel,alpha),0,0};
        };
        auto a=edge(*before,-1),b=edge(*before,1),c=edge(r,1),d=edge(r,-1);
        batch.insert(batch.end(),{a,b,c,a,c,d});
      }
      std::copy_n(row,sides+1,prev);before=&r;
    }
  }
  void sprite(const Particle &p,Point right,Point up,float opacity){
    const bool flip=p.kind>=Crown;
    const float u0[]={.5f,.5f,.5f,.5f,.44f,.5f,.45f};
    const float v0[]={.5f,.5f,.5f,.76f,.78f,.1f,.58f};
    const float fps[]={0,0,0,64,80,96,40};
    int idx=flip?std::min(63,int(p.age*fps[p.kind])):p.tile;
    int cells=flip?8:4;
    float u=float(idx%cells)/cells,v=float(idx/cells)/cells;
    // Atlas mips terminate at four texels per cell. Inset small sprites further.
    float pad=std::clamp(.0007f/std::max(p.r,.001f),.012f,.125f)/cells,edge=1.f/cells-pad;
    float w=2*p.r,h=w;
    Point x=right,y=up*(-1);
    if(p.kind==Streak||p.kind==Break){
      float dx=dot(right,p.v),dy=dot(up,p.v),mag=std::sqrt(dx*dx+dy*dy);
      if(mag>.01f){x=(right*(-dy)+up*dx)*(1/mag);y=(right*dx+up*dy)*(1/mag);}
      if(p.kind==Streak){h+=mag*(.0018f+.003f*p.seed);w*=5;}
    }else if(p.kind==Crown||p.kind==Ground){
      float dx=dot(right,p.wall.normal),dy=dot(up,p.wall.normal),mag=std::hypot(dx,dy);
      if(mag>.12f){x=(right*dy-up*dx)*(1/mag);y=(right*dx+up*dy)*(-1/mag);}
    }else if(p.kind==Drops||p.kind==Mist){
      float a=p.seed*tau+p.age*1.9f;
      x=right*std::cos(a)+up*std::sin(a);y=right*std::sin(a)-up*std::cos(a);
    }
    Point o=p.p-x*(w*u0[p.kind])-y*(h*v0[p.kind]);
    float age=p.age/p.life;
    DWORD c=tint(lightLevel*(.91f+.21f*p.seed),opacity*p.alpha*sat(4*(1-age))*
               ((p.kind==Mist||p.kind==MistBloom)?sat(age*8):1));
    Vertex a{o,c,u+pad,v+pad},b{o+x*w,c,u+edge,v+pad},d{o+y*h,c,u+pad,v+edge},
           e{o+x*w+y*h,c,u+edge,v+edge};
    batch.insert(batch.end(),{a,b,e,a,e,d});
  }
  struct StreamDraw {const Flow *flow=nullptr;const Settings *settings=nullptr;};
  void draw(IDirect3DDevice9 *d,const Flow &flow,const Frame &hand,const Settings &s,
            const D3DMATRIX *worldView=nullptr,const D3DMATRIX *worldProjection=nullptr,bool fixtureModel=true,
            const StreamDraw *group=nullptr,unsigned count=1){
    draws=submissions=0;drawError=S_OK;
    D3DMATRIX view{};
    if(worldView)view=*worldView;
    IDirect3DSurface9 *depth=nullptr;
    if(level<0 || !vb || !state || (!worldView && !check(d->GetTransform(D3DTS_VIEW,&view))) ||
       !check(d->GetDepthStencilSurface(&depth))||!depth)return;
    depth->Release();
    Point right{view._11,view._21,view._31},up{view._12,view._22,view._32},
          look{view._13,view._23,view._33};
    Point eye=right*(-view._41)-up*view._42-look*view._43;
    if((!group&&len(eye-hand.pos)>s.range+20) || !check(state->Capture()))return;
    struct Restore{GPU &g;~Restore(){g.check(g.state->Apply());}} restore{*this};
    DWORD ambient=0;
    if(FAILED(d->GetRenderState(D3DRS_FOGCOLOR,&ambient)))ambient=0xffffff;
    float sky=(.21f*((ambient>>16)&255)+.72f*((ambient>>8)&255)+.07f*(ambient&255))/255.f;
    lightLevel=.71f+.31f*std::sqrt(sky);
    D3DMATRIX world{};world._11=world._22=world._33=world._44=1;
    d->SetTransform(D3DTS_WORLD,&world);
    if(worldView)d->SetTransform(D3DTS_VIEW,worldView);
    if(worldProjection)d->SetTransform(D3DTS_PROJECTION,worldProjection);
    d->SetStreamSourceFreq(0,1);
    d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
    d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    auto rs=[&](D3DRENDERSTATETYPE k,DWORD val){d->SetRenderState(k,val);};
    rs(D3DRS_COLORWRITEENABLE,15);rs(D3DRS_MULTISAMPLEMASK,0xffffffff);
    rs(D3DRS_SRGBWRITEENABLE,FALSE);d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE);
    rs(D3DRS_LIGHTING,0);rs(D3DRS_FOGENABLE,0);rs(D3DRS_CULLMODE,D3DCULL_NONE);
    rs(D3DRS_ZENABLE,D3DZB_TRUE);rs(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);rs(D3DRS_ZWRITEENABLE,TRUE);
    rs(D3DRS_SCISSORTESTENABLE,FALSE);rs(D3DRS_DEPTHBIAS,0);rs(D3DRS_SLOPESCALEDEPTHBIAS,0);
    rs(D3DRS_ALPHATESTENABLE,0);rs(D3DRS_ALPHABLENDENABLE,0);rs(D3DRS_STENCILENABLE,0);
    rs(D3DRS_SEPARATEALPHABLENDENABLE,0);rs(D3DRS_VERTEXBLEND,D3DVBF_DISABLE);
    rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);rs(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    rs(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);rs(D3DRS_CLIPPLANEENABLE,0);
    d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    auto stage=[&](D3DTEXTURESTAGESTATETYPE k,DWORD val){d->SetTextureStageState(0,k,val);};
    stage(D3DTSS_RESULTARG,D3DTA_CURRENT);
    d->SetSamplerState(0,D3DSAMP_MAXMIPLEVEL,0);
    d->SetSamplerState(0,D3DSAMP_MIPMAPLODBIAS,0);
    rs(D3DRS_SHADEMODE,D3DSHADE_GOURAUD);rs(D3DRS_FILLMODE,D3DFILL_SOLID);
    stage(D3DTSS_TEXCOORDINDEX,0);stage(D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    stage(D3DTSS_COLORARG1,D3DTA_TEXTURE);stage(D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    stage(D3DTSS_ALPHAARG1,D3DTA_TEXTURE);stage(D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    stage(D3DTSS_COLOROP,D3DTOP_MODULATE);stage(D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    for(auto k:{D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER})d->SetSamplerState(0,k,D3DTEXF_LINEAR);
    for(auto k:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,k,D3DTADDRESS_WRAP);
    if(fixtureModel)for(auto &part:parts){
      for(auto &v:part.mesh){
        auto n=hand.rotate(v.n);
        float light=.66f+.32f*dot(n,{-.4f,.3f,.82f});
        batch.push_back({hand.apply(v.p),tint(light,1),v.u,v.v});
      }
      flush(d,part.tex);
    }
    rs(D3DRS_ZWRITEENABLE,FALSE);rs(D3DRS_ALPHABLENDENABLE,TRUE);
    stage(D3DTSS_COLOROP,D3DTOP_SELECTARG2);stage(D3DTSS_ALPHAOP,D3DTOP_SELECTARG2);
    const StreamDraw local{&flow,&s};
    if(!group)group=&local;
    if(!debug||coreVisible){
      for(unsigned i=0;i<count;++i)stream(*group[i].flow,eye,*group[i].settings,group!=&local);
      flush(d,nullptr);
    }
    if(debug && markers && count==1){
      rs(D3DRS_ALPHABLENDENABLE,FALSE);
      const auto pose=emitter(hand);
      const auto origin=pose.origin,tip=origin+pose.axis*.65f;
      const DWORD green=0xff39ff9a, yellow=0xffffc354;
      batch.insert(batch.end(),{{origin-right*.055f-up*.042f,green,0,0},
        {origin+right*.055f-up*.042f,green,0,0},{origin+up*.06f,green,0,0},
        {origin-up*.018f,yellow,0,0},{origin+up*.018f,yellow,0,0},{tip,yellow,0,0}});
      flush(d,nullptr);
      rs(D3DRS_ALPHABLENDENABLE,TRUE);
    }
    stage(D3DTSS_COLOROP,D3DTOP_MODULATE);stage(D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    for(auto k:{D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV})d->SetSamplerState(0,k,D3DTADDRESS_CLAMP);
    for(auto layer:{MistBloom,Mist,Break,Streak,Drops,Ground,Crown}){
      if(debug&&!visible[layer])continue;
      if(debug&&opaque){
        rs(D3DRS_ALPHABLENDENABLE,FALSE);
        stage(D3DTSS_COLOROP,D3DTOP_SELECTARG2);stage(D3DTSS_ALPHAOP,D3DTOP_SELECTARG2);
      }
      for(unsigned i=0;i<count;++i){
        const auto &s=*group[i].settings;
        for(auto &p:group[i].flow->pool)if(p.kind==layer && dot(p.p-eye,look)>-.3f &&
           (group!=&local||len(p.p-eye)<s.range+12)){
        if(debug&&opaque){
          float radius=std::clamp(p.r,.015f,.045f);
          DWORD color=p.kind==Mist?0xff89bbff:0xfffcbb53;
          batch.insert(batch.end(),{{p.p-right*radius,color,0,0},
            {p.p+right*radius,color,0,0},{p.p+up*radius,color,0,0}});
        }else{
          float fade=p.reach>0?sat(5*(1-p.travel/p.reach)):1;
          sprite(p,right,up,s.opacity*fade*(group==&local?sat((s.range+12-len(p.p-eye))*.2f):1.f));
        }
      }
      }
      flush(d,debug&&opaque?nullptr:atlas[layer]);
    }
  }
};
} // namespace waterfx
