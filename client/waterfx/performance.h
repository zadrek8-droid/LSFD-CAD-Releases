#pragma once

namespace waterfx::performance {
enum Phase { Off, Equipped, Spraying, PhaseCount };
enum Work { FrameGap, Update, Network, ServerHose, Resources, Nozzle, WaterPass, WorkCount };
inline constexpr const char *workNames[]{"Frame interval","Update","MFC queue","Gamemode objects",
  "Resource upload","Nozzle render","Water pass"};
struct Sample {
  uint64_t count=0;
  double total=0,peak=0;
};
inline bool enabled=false;
inline Sample samples[PhaseCount][WorkCount]{};
inline LARGE_INTEGER lastFrame{};
inline double microseconds(LONGLONG ticks){
  static const double scale=[]{
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    return 1000000.0/frequency.QuadPart;
  }();
  return ticks*scale;
}
inline void record(Phase phase,Work work,LONGLONG ticks){
  auto &sample=samples[phase][work];
  const auto elapsed=microseconds(ticks);
  ++sample.count;
  sample.total+=elapsed;
  sample.peak=std::max(sample.peak,elapsed);
}
inline void frame(Phase phase){
  if(!enabled){lastFrame={};return;}
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);
  if(lastFrame.QuadPart)record(phase,FrameGap,now.QuadPart-lastFrame.QuadPart);
  lastFrame=now;
}
struct Measure {
  Phase phase;
  Work work;
  LARGE_INTEGER start{};
  Measure(Phase p,Work w):phase(p),work(w){
    if(enabled)QueryPerformanceCounter(&start);
  }
  ~Measure(){
    if(!start.QuadPart)return;
    LARGE_INTEGER end{};
    QueryPerformanceCounter(&end);
    record(phase,work,end.QuadPart-start.QuadPart);
  }
};
}
