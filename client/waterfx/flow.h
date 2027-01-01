#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace waterfx {
constexpr float tau=6.28318530718f;
struct Point {
  float x=0,y=0,z=0;
  Point operator+(Point b) const {return {x+b.x,y+b.y,z+b.z};}
  Point operator-(Point b) const {return {x-b.x,y-b.y,z-b.z};}
  Point operator*(float s) const {return {x*s,y*s,z*s};}
};
inline float dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Point cross(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(Point v){return std::sqrt(dot(v,v));}
inline Point unit(Point v){return v*(1.f/std::max(len(v),.000001f));}
inline Point perpendicular(Point a){return unit(cross(a,std::abs(a.z)>.94f?Point{0,1,0}:Point{0,0,1}));}
inline float sat(float t){return std::clamp(t,0.f,1.f);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
struct Pose {Point origin,axis;};
struct Settings {
  float spread=2,speed=23,density=1,size=1,bore=.027f,opacity=.87f,noise=1,
        gravity=9.81f,breakup=1,mist=1,splash=1,range=9;
  int budget=4096,quality=2;
};
struct Control {const char *name; float Settings::*value;float lo,hi;};
constexpr Control sliders[]={
  {"Spread (deg)",&Settings::spread,2,82},{"Velocity (m/s)",&Settings::speed,6,48},
  {"Particle density",&Settings::density,.15f,2.5f},{"Drop size",&Settings::size,.3f,3},
  {"Core diameter (m)",&Settings::bore,.005f,.06f},{"Opacity",&Settings::opacity,0,1},
  {"Turbulence",&Settings::noise,0,2.5f},{"Gravity",&Settings::gravity,0,20},
  {"Fragmentation",&Settings::breakup,.25f,3},{"Fine mist",&Settings::mist,0,2.5f},
  {"Splash intensity",&Settings::splash,0,2.5f},{"Render distance (m)",&Settings::range,2,24}};
constexpr int limits[]={1024,2048,4096,8192};
constexpr const char *names[]={"Straight Stream","Narrow Fog","Medium Fog","Wide Fog"};
struct Profile {float angle,velocity,flux,core,fragment,drop,fog;};
constexpr Profile patterns[]={{2,1,1,1,1,1,.09f},{17,.965f,1.23f,.54f,1.34f,.9f,.31f},
                              {41,.90f,1.46f,.31f,1.73f,.78f,.67f},{82,.84f,1.8f,.14f,2.2f,.68f,1}};
inline int nearest(float a){return a<9.5f?0:a<29?1:a<61.5f?2:3;}
inline Profile profile(float a){
  int i=a<17?0:a<41?1:2;
  auto u=patterns[i],v=patterns[i+1];float t=sat((a-u.angle)/(v.angle-u.angle));
  return {a,mix(u.velocity,v.velocity,t),mix(u.flux,v.flux,t),mix(u.core,v.core,t),
          mix(u.fragment,v.fragment,t),mix(u.drop,v.drop,t),mix(u.fog,v.fog,t)};
}
enum Layer {Drops,Streak,Mist,Crown,Ground,Break,MistBloom,LayerCount};
struct Plane {Point pos,normal;bool valid=false;};
struct Particle {
  Point p,v;float age,life,r,drag,seed,alpha;Layer kind;int tile;
  Plane wall;
  float travel=0;
};
struct Ring {Point p,v,side; float age,life,r,phase;unsigned id;Plane wall;};
struct Flow {
  std::vector<Particle> pool;
  std::vector<Ring> rings;
  Plane probes[9]{};
  unsigned rng=416,id=0,ray=0;
  float clock=0,carry=0,credit=0;
  Pose last{};
  bool active=false;
  Flow(){pool.reserve(8192);rings.reserve(160);}
  float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)*(1.f/16777216);}
  void clear(){pool.clear();rings.clear();active=false;credit=carry=0;std::fill_n(probes,9,Plane{});}
  static bool through(const Plane& w,Point p){return w.valid && dot(p-w.pos,w.normal)<=0;}
  template<class Trace>
  void tick(const Settings &s,Pose pose,bool fire,float seconds,float lod,Trace trace){
    const auto f=profile(s.spread);
    const float speed=s.speed*f.velocity,theta=s.spread*tau/720.f;
    int cap=std::clamp(s.budget,128,8192);
    if(pool.size()>size_t(cap))pool.resize(cap);
    if(seconds>.24f || len(last.origin-pose.origin)>3.f) {active=false;credit=0;}
    seconds=std::clamp(seconds,0.f,.067f);
    if(!active){last=pose;++id;}
    const auto lateral=perpendicular(pose.axis),vertical=cross(pose.axis,lateral);
    if(fire){
      // Center plus a rotating set of eight cone sectors. A birth keeps its plane.
      if(!active || dot(last.axis,pose.axis)<.96f)std::fill_n(probes,9,Plane{});
      for(int q=0;q<=s.quality+1;q++){
        int slot=q?1+int(ray++%8):0;
        float az=(slot-1)*(tau/8),a=slot?theta*.87f:0;
        Point dir=pose.axis*std::cos(a)+(lateral*std::cos(az)+vertical*std::sin(az))*std::sin(a);
        float flight=s.range/speed;
        probes[slot]=trace(pose.origin,pose.origin+dir*s.range-Point{0,0,.5f*s.gravity*flight*flight});
      }
    }
    carry+=seconds;
    constexpr float dt=1.f/120;
    int effects=0;
    while(carry>=dt){
      carry-=dt;clock+=dt;
      for(size_t i=0;i<pool.size();){
        Particle &b=pool[i];b.age+=dt;
        Point prev=b.p;
        b.v=b.v*(1/(1+b.drag*dt));
        if(b.kind<=Streak || b.kind==Break)b.v.z-=s.gravity*dt;
        if(b.kind==Mist)b.v.z+=.44f*dt;
        b.p=b.p+b.v*dt;
        b.travel+=len(b.p-prev);
        const bool hit=through(b.wall,b.p);
        if(hit && b.kind<=Streak && effects<3 && s.splash>0 && random()<s.splash*.44f){
          float h=dot(prev-b.wall.pos,b.wall.normal);
          float k=sat(h/std::max(.00001f,dot(prev-b.p,b.wall.normal)));
          const bool crown=std::abs(b.wall.normal.z)<.65f || random()<.23f;
          b={prev+(b.p-prev)*k+b.wall.normal*.025f,{},0,crown?1.f:.8f,
             (.15f+random()*.37f)*s.splash,0,random(),std::min(1.f,s.splash),
             crown?Crown:Ground,0,{}};
          ++effects;
        }else if(hit || b.age>=b.life || b.travel>=s.range){
          b=pool.back();pool.pop_back();continue;
        }
        ++i;
      }
      for(auto &r:rings){
        r.age+=dt;r.v.z-=s.gravity*dt;r.p=r.p+r.v*dt;
        if(through(r.wall,r.p))r.age=r.life;
      }
      rings.erase(std::remove_if(rings.begin(),rings.end(),[](auto &r){return r.age>=r.life;}),rings.end());
      if(!fire || lod<=0)continue;
      const float t=sat(1-carry/std::max(seconds,dt));
      Point p=last.origin+(pose.origin-last.origin)*t,axis=unit(last.axis*(1-t)+pose.axis*t);
      Point side=perpendicular(axis),up=cross(axis,side);
      float phase=clock*96;
      float coreLife=std::min(s.range,3.78f*f.core/s.breakup)/speed;
      // Subdivide the stream even at low refresh rates; no transforms of old water.
      int sections=std::clamp(int(155*dt/coreLife),1,3);
      coreLife=std::min(coreLife,155*dt);
      for(int h=0;h<sections && rings.size()<160;h++){
        float age=(sections-h-1)*dt/sections;
        Point vel=axis*speed+(side*std::sin(phase+h*.27f)+up*std::sin(phase*1.74f+h*.47f))*(s.noise*.105f);
        Point at=p+vel*age;
        if(!through(probes[0],at))rings.push_back({at,vel,side,age,coreLife,s.bore*.5f,phase+.27f*h,id,probes[0]});
      }
      credit+=std::min(19500.f,(2300.f+1550*s.quality)*f.flux*s.density*lod)*dt;
      int count=int(credit);credit-=count;
      for(int j=0;j<count && pool.size()<size_t(cap);j++){
        float az=tau*random(),u=random(),r=random(),seed=random();
        Point radial=side*std::cos(az)+up*std::sin(az);
        bool fine=u<.3f*f.fog*s.mist;
        bool secondary=!fine && random()<.19f*f.fragment*s.breakup;
        float a=theta*(r<.61f?.83f+.19f*random():std::sqrt(random()));
        a+=s.noise*(.0035f+.025f*theta)*std::sin(az*14+phase);
        if(secondary||fine)a+=random()*random()*(.06f+.18f*f.fog);
        Point dir=axis*std::cos(a)+radial*std::sin(a);
        float v=speed*(.92f+.15f*random())*(fine?.64f:secondary?.86f:1);
        float drag=.28f+f.fog*(.8f+random()*1.55f)+(fine?3.7f:secondary?1.1f:0);
        Layer layer=fine?(random()<.075f?MistBloom:Mist):secondary&&random()<.066f?Break:random()<.47f?Streak:Drops;
        float radius=s.size*f.drop*(.0019f+.0078f*seed*seed*seed);
        if(secondary)radius*=.68f;
        if(fine)radius=.12f+seed*.48f;
        if(layer==Break)radius=.08f+seed*.15f;
        int sector=1+(int(az*8/tau+.5f)%8);
        Plane plane=a<theta*.47f||!probes[sector].valid?probes[0]:probes[sector];
        float age=dt*random();
        Point start=p+radial*(s.bore*.46f*random());
        if(plane.valid && (through(plane,start)||through(plane,start+dir*(age*v))))age=0;
        float life=std::min(1.6f,s.range/v*(1+.18f*drag));
        if(layer==Break)life=std::min(life,64.f/96);
        pool.push_back({start+dir*(age*v),dir*v,age,life,radius,drag,seed,
                       fine?.12f:.53f+.44f*random(),layer,int(random()*16),plane});
      }
    }
    last=pose;active=fire;
  }
};
} // namespace waterfx
