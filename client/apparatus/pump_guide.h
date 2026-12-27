#pragma once
// Included by panel_407.h. Reuses its state, fonts and Blender textures.
inline J pumpManual, pumpTraining, pumpDiagrams;
inline bool guideOpen = false, guideSearch = false;
inline int guideTab = 0, guideCategory = -1, guideDiagram = 0, viewSide = -1;
inline float guideFade = 0, guideScroll = 0;
inline S guideCard, guideQuery;
inline const PanelLayer *guideFocus = nullptr;
inline ULONGLONG guideFocusUntil = 0;
inline int lessonPart = 0;
inline unsigned completedModules = 0;
inline bool lessonExamined = false;
inline S practiceRequest;
inline J practiceInitial;
inline ULONGLONG practiceRequestedAt = 0;

inline bool loadPumpGuide() {
  if (!pumpManual.is_null()) return pumpManual.is_object();
  try {
    const auto load = [](const char *name) {
      std::ifstream file(root+"Resources/Apparatus/Guide/"+name);
      return J::parse(file);
    };
    auto manual = load("manual.json"), modules = load("training.json"), diagrams = load("diagrams.json");
    if (manual.at("categories").size()!=12 || !manual.at("cards").is_array() ||
        modules.size()!=13 || diagrams.empty())
      throw std::runtime_error("Invalid guide catalog");
    pumpTraining = std::move(modules);
    pumpDiagrams = std::move(diagrams);
    pumpManual = std::move(manual);
    return true;
  } catch (const std::exception &) {
    pumpManual = false;
    diagnostic("Pump Guide resources could not be loaded");
    return false;
  }
}

inline const J *cardBy(const S &value, bool byKey = false) {
  if (!loadPumpGuide()) return nullptr;
  const auto &cards = pumpManual.at("cards");
  const auto it = std::find_if(cards.begin(),cards.end(),[&](const J &entry) {
    return entry.at(byKey?"key":"id")==value;
  });
  return it==cards.end()?nullptr:&*it;
}
inline void openPumpGuide(int tab, const S &card = {}) {
  guideOpen = true;
  guideSearch = false;
  guideTab = tab;
  guideScroll = 0;
  if (!card.empty()) guideCard = card;
  drag = pending = nullptr;
  panning = false;
  panelOptions = false;
}
inline std::pair<int,const PanelLayer *> guideLocation(const J &card) {
  const int index = card.at("side")=="right"?1:0;
  const auto &layers = panels[index].layers;
  const auto it = std::find_if(layers.begin(),layers.end(),
    [&](const PanelLayer &part){return card.at("id")==part.name;});
  return {index,it==layers.end()?nullptr:&*it};
}
inline bool locateGuideCard(const J &card, ULONGLONG now) {
  const auto [index,part] = guideLocation(card);
  if (!part) return false;
  if (viewSide!=index) {
    panX = panY = panGoalX = panGoalY = 0;
    lastFit = 0;
  }
  viewSide = index;
  guideFocus = part;
  guideFocusUntil = now+3000;
  guideOpen = guideSearch = false;
  const auto dimensions = I::GetIO().DisplaySize;
  focusPart(panels[index],*part,pumpPanel::fit(dimensions.x,dimensions.y,
            panels[index].width,panels[index].height),3.1f);
  return true;
}
inline const J *activeLesson() {
  if (!loadPumpGuide() || tutorialStep<0 || tutorialStep>=int(pumpTraining.size())) return nullptr;
  const auto &steps = pumpTraining[tutorialStep].at("steps");
  return lessonPart>=0 && lessonPart<int(steps.size())?&steps[lessonPart]:nullptr;
}
inline void resetLessonStep() {
  tutorialDone = lessonObserved = lessonExamined = false;
  lessonAction.clear();
  focusTutorial = true;
  lessonFade = 0;
}
inline void startPumpModule(Instance &owner, int module) {
  if (!loadPumpGuide() || module<0 || module>=int(pumpTraining.size())) return;
  practice = true;
  tutorialStep = module;
  lessonPart = 0;
  lessonSkipped = false;
  savePanelSetting("TrainingModule",module);
  practiceState = {};
  practiceInitial = {};
  resetLessonStep();
  pressed = drag = pending = nullptr;
  practiceRequest = send(owner,"practice");
  practiceRequestedAt = GetTickCount64();
  owner.lease.clear();
}
inline bool lessonChecks(const J &step,const J &state) {
  if (!state.contains("controls")) return false;
  for (const auto &check : step.at("checks")) {
    const S key = check.at("field");
    const auto it = state.find(key);
    if (it==state.end() || !it->is_number()) return false;
    const float actual = it->get<float>();
    const float threshold = check.value("initial",false) ? val(practiceInitial,key) : check.at("value").get<float>();
    if (check.at("op")==">" ? !(actual>threshold) : !(actual<threshold)) return false;
  }
  if (step.at("value").is_null()) return true;
  const S key = step.at("key");
  if (key=="preset" || key=="idle") return true;
  const float target = step.at("value"), actual = val(state.at("controls"),key);
  return target<.01f ? actual<.02f : actual>=target-(target>.95f?.02f:0.f);
}

inline S guideValue(const J &card, const J &state, ULONGLONG now) {
  const S key = card.at("state"), kind = card.at("kind");
  const bool reading = kind=="gauge" || kind=="indicator" || kind=="readout";
  if (!reading && !state.contains("controls")) return "Sin lectura";
  const auto &values = reading ? state : state.at("controls");
  const auto it = values.find(key);
  if (it==values.end() || !it->is_number()) return "Sin lectura";
  const float number = it->get<float>();
  if (kind=="indicator") {
    const unsigned row = card.at("row");
    const bool foam = key=="foam";
    return std::to_string(int(std::lround(number)))+" L · "+
      (tankLed(state,row+(foam?5:0),now)?"LED encendido":"LED apagado");
  }
  if (kind=="cap") return number>.5f?"Retirado":"Colocado";
  if (kind=="button" || kind=="face")
    return key=="governor" ? (number>.5f?"Presión":"RPM") : (number>.5f?"Activo":"Inactivo");
  const S unit = card.at("unit");
  char text[36];
  std::snprintf(text,sizeof(text),unit=="V"||unit=="L/s"?"%.1f":"%.0f",unit=="%"?number*100:number);
  return S(text)+(unit.empty()?"":" "+unit);
}

inline constexpr std::array<const char *,5> historyKeys{"pressure","rpm","flow","consumption","temperature"};
struct PumpTrace {
  std::array<std::array<float,5>,120> samples{};
  unsigned head = 0, count = 0;
  ULONGLONG next = 0;
  const Instance *vehicle = nullptr;
  bool isolated = false;
  ULONGLONG scenario = 0;
};
inline PumpTrace pumpTrace;
inline void samplePump(const Instance *owner,const J &state,ULONGLONG now) {
  auto &trace = pumpTrace;
  const auto scenario=practice?practiceRequestedAt:0;
  if (trace.vehicle!=owner || trace.isolated!=practice || trace.scenario!=scenario ||
      (trace.next && now>trace.next+3000)) {
    trace = {};
    trace.vehicle = owner;
    trace.isolated = practice;
    trace.scenario = scenario;
  }
  if (!owner || now<trace.next || !state.contains("controls")) return;
  auto &sample = trace.samples[trace.head];
  for (unsigned i=0;i<sample.size();++i) sample[i] = val(state,historyKeys[i]);
  trace.head = (trace.head+1)%trace.samples.size();
  trace.count = std::min<unsigned>(trace.count+1,static_cast<unsigned>(trace.samples.size()));
  trace.next = now+500;
}

inline S pumpSearchFold(S input) {
  for (auto &c : input) if (c>='A' && c<='Z') c += 'a'-'A';
  const char *accents[]{"á","é","í","ó","ú","ñ","Á","É","Í","Ó","Ú","Ñ"};
  constexpr char ascii[]="aeiounaeioun";
  for (unsigned i=0;i<12;++i)
    for (auto at=input.find(accents[i]);at!=S::npos;at=input.find(accents[i],at+1))
      input.replace(at,2,1,ascii[i]);
  return input;
}

struct GuideCanvas {
  ImDrawList &draw;
  float x,y,s,a;
  bool interactive = true;
  ImVec2 point(float px,float py) const {return {x+px*s,y+py*s};}
  ImU32 ink(int r,int g,int b,float opacity=1) const {return panelColor(r,g,b,opacity*a);}
  void box(float px,float py,float w,float h,ImU32 tint,float radius=8) const {
    draw.AddRectFilled(point(px,py),point(px+w,py+h),tint,radius*s);
  }
  void text(float px,float py,float size,const S &value,ImU32 color,bool bold=false,float wrap=0) const {
    draw.AddText(bold?panelSemiBold:panelMedium,size*s,point(px,py),color,
                 value.c_str(),nullptr,wrap*s);
  }
  bool over(float px,float py,float w,float h) const {
    const auto m = I::GetIO().MousePos, p = point(px,py), q = point(px+w,py+h);
    return interactive && m.x>=p.x && m.x<q.x && m.y>=p.y && m.y<q.y;
  }
  bool button(float px,float py,float w,float h,const S &label,bool active=false) const {
    const bool hovered = over(px,py,w,h);
    box(px,py,w,h,active?ink(23,86,99):hovered?ink(43,57,70):ink(29,40,51),6);
    text(px+10,py+(h-14)*.5f,14,label,ink(221,234,242),active);
    return hovered && I::IsMouseClicked(0);
  }
};

inline void guideComponentArt(const GuideCanvas &g,const J &card,float x,float y,float w,float h,const J &state) {
  const auto [index,part] = guideLocation(card);
  if (!part) return;
  const auto &panel = panels[index];
  auto b = part->bounds;
  if (part->kind=="gauge")
    b={part->pivot[0]-58,part->pivot[1]-58,part->pivot[0]+58,part->pivot[1]+58};
  const float padding = part->kind=="readout"?24.f:9.f;
  const float width = b[2]-b[0]+2*padding, height = b[3]-b[1]+2*padding;
  const float scale = std::min({w/width,h/height,3.f});
  auto point = [&](float px,float py) {
    return g.point(x+w*.5f+(px-(b[0]+b[2])*.5f)*scale,
                   y+h*.5f+(py-(b[1]+b[3])*.5f)*scale);
  };
  const auto color = g.ink(255,255,255);
  for (const auto &tile : panel.tiles) {
    const auto &r = tile.bounds;
    const float l=std::max(r[0],b[0]-padding), t=std::max(r[1],b[1]-padding);
    const float right=std::min(r[2],b[2]+padding), bottom=std::min(r[3],b[3]+padding);
    if (right<=l || bottom<=t) continue;
    const float tw=r[2]-r[0],th=r[3]-r[1];
    g.draw.AddImage((ImTextureID)(intptr_t)tile.image.texture,point(l,t),point(right,bottom),
      {(l-r[0])/tw,(t-r[1])/th},{(right-r[0])/tw,(bottom-r[1])/th},color);
  }
  if (!part->frames.empty()) {
    const auto &controls = state.value("controls",J::object());
    float phase = val(controls,part->key);
    if (part->kind=="indicator") {
      const unsigned n = card.at("row");
      phase = tankLed(state,n+(card.at("key")=="foam"?5:0),GetTickCount64())?1.f:0.f;
    }
    const auto frame = static_cast<std::size_t>(std::lround(std::clamp(phase,0.f,1.f)*(part->frames.size()-1)));
    const auto &r = part->frameRects.empty()?part->crop:part->frameRects[frame];
    const float angle = part->kind=="gauge"?4.712389f*std::clamp(val(state,part->key)/500.f,-.04f,1.f):0.f;
    const float cs=std::cos(angle),sn=std::sin(angle);
    const float px=part->pivot[0],py=part->pivot[1];
    const auto pose = [&](float u,float v) {
      return point(px+(u-px)*cs-(v-py)*sn,py+(u-px)*sn+(v-py)*cs);
    };
    g.draw.PushClipRect(point(b[0]-padding,b[1]-padding),point(b[2]+padding,b[3]+padding),true);
    g.draw.AddImageQuad((ImTextureID)(intptr_t)part->frames[frame].texture,
      pose(r[0],r[1]),pose(r[2],r[1]),pose(r[2],r[3]),pose(r[0],r[3]),{0,0},{1,0},{1,1},{0,1},color);
    g.draw.PopClipRect();
  }
}

inline float diagramValue(const S &key,const J &state) {
  const auto &c = state.at("controls");
  if (key.rfind("c:",0)==0) return val(c,key.substr(2));
  if (key=="setting") return val(c,val(c,"governor")>.5f?"target":"throttle");
  if (key=="lighting") return std::max({val(c,"light"),val(c,"panelLight"),val(c,"workLight"),val(c,"backlight")});
  if (key=="inputExternal") return val(c,"inlet")+val(c,"capMainL")+val(c,"capMainR")+
    val(c,"capAuxL")*val(c,"auxL")+val(c,"capAuxR")*val(c,"auxR");
  if (key=="airPath") return val(c,"airOutlet")*(1-val(c,"airShutoff"))*val(state,"air");
  if (key=="foamFlow") {
    const auto &flows = state.value("flows",J::object());
    return val(state,"foam")*val(c,"foam")*(val(flows,"out30")+val(flows,"out93")+val(flows,"out101"));
  }
  return val(state,key);
}
inline void drawPumpDiagram(const GuideCanvas &g,const J &diagram,const J &state,
                            float x,float y,float w,ULONGLONG now,bool interactive) {
  const auto &nodes = diagram.at("nodes");
  const float gap = w/5, width = gap-16;
  auto origin = [&](const J &node){return ImVec2{x+float(node[4])*gap,y+float(node[5])*110};};
  for (const auto &edge : diagram.at("edges")) {
    const auto source = origin(nodes[edge[0].get<unsigned>()]);
    const auto target = origin(nodes[edge[1].get<unsigned>()]);
    const bool forward = target.x>source.x;
    const bool flat = source.y==target.y;
    const bool straight = flat && std::abs(target.x-source.x)<gap*1.1f;
    const bool down = target.y>source.y;
    const float ax=source.x+width*.5f, bx=target.x+width*.5f;
    const ImVec2 a=straight?ImVec2{source.x+(forward?width:0),source.y+30}:
      ImVec2{ax,source.y+(down?60.f:0.f)};
    const ImVec2 b=straight?ImVec2{target.x+(forward?0:width),target.y+30}:
      ImVec2{bx,target.y+(flat?0.f:down?0.f:60.f)};
    const float route=straight?a.y:flat?a.y-18:(a.y+b.y)*.5f+(edge[0].get<int>()%3-1)*10;
    const bool live = state.contains("controls") && diagramValue(edge[2],state)>.05f;
    const auto color = live?g.ink(67,219,202):g.ink(72,92,109);
    ImVec2 points[]{g.point(a.x,a.y),g.point(a.x,route),g.point(b.x,route),g.point(b.x,b.y)};
    g.draw.AddPolyline(points,4,color,0,(live?2.2f:1.35f)*g.s);
    if (straight) {
      const float dir=forward?1.f:-1.f;
      g.draw.AddTriangleFilled(g.point(b.x,b.y),g.point(b.x-dir*5,b.y-4),
                               g.point(b.x-dir*5,b.y+4),color);
    } else {
      const float offset=route>b.y?6.f:-6.f;
      g.draw.AddTriangleFilled(g.point(b.x,b.y),g.point(b.x-4,b.y+offset),
                               g.point(b.x+4,b.y+offset),color);
    }
    if (live) {
      const float f=(now%1600)/1600.f;
      if (std::abs(a.x-b.x)<1)
        g.draw.AddCircleFilled(g.point(a.x,a.y+(b.y-a.y)*f),2.6f*g.s,color);
      else
        g.draw.AddCircleFilled(g.point(a.x+(b.x-a.x)*f,route),2.6f*g.s,color);
    }
  }
  for (const auto &node : nodes) {
    const auto p = origin(node);
    const S key=node[0], field=node[2], unit=node[3];
    g.box(p.x,p.y,width,60,g.ink(24,42,54));
    g.text(p.x+9,p.y+8,13,node[1],g.ink(192,214,226),true);
    S value = "Sin lectura";
    if (state.contains("controls")) {
      if (field=="governorMode") value=val(state.at("controls"),"governor")>.5f?"Presión":"RPM";
      else {
        const float reading=diagramValue(field,state);
        if (unit.empty()) value=reading>.05f?"Activo":"Inactivo";
        else {
          char formatted[32];
          std::snprintf(formatted,sizeof(formatted),unit=="L/s"||unit=="V"?"%.1f":"%.0f",unit=="%"?reading*100:reading);
          value=S(formatted)+" "+unit;
        }
      }
    }
    g.text(p.x+9,p.y+31,16,value,g.ink(113,224,209),true);
    if (interactive && g.over(p.x,p.y,width,60) && I::IsMouseClicked(0))
      if (const auto *card=cardBy(key,true)) openPumpGuide(0,card->at("id"));
  }
}

inline void drawPumpDashboard(const GuideCanvas &g, const J &state) {
  const auto white=g.ink(235,244,249), soft=g.ink(151,174,189), aqua=g.ink(109,225,204);
  g.text(24,70,27,"Estado del sistema",white,true);
  g.text(24,107,14,"Lecturas MFC de la sesión actual · historial local de hasta 60 s",soft);
  const auto &c=state.at("controls");
  const char *names[]{"Acople","RPM","Entrada","Descarga","Caudal","Temperatura","Voltaje","Aporte externo","Gobernador"};
  S values[]{val(c,"engage")>.5f?"Acoplada":"Desacoplada",std::to_string(int(val(state,"rpm")))+" RPM",
    std::to_string(int(val(state,"intake")))+" psi",std::to_string(int(val(state,"pressure")))+" psi",
    std::to_string(int(val(state,"flow")))+" L/s",std::to_string(int(val(state,"temperature")))+" °C",
    "","",val(c,"governor")>.5f?"Presión":"RPM"};
  char format[32];
  std::snprintf(format,sizeof(format),"%.1f V",val(state,"voltage")); values[6]=format;
  std::snprintf(format,sizeof(format),"%.1f L/s",val(state,"external")); values[7]=format;
  for (int i=0;i<9;++i) {
    const float x=24+(i%5)*228, y=137+(i/5)*69;
    g.box(x,y,216,61,g.ink(22,36,48));
    g.text(x+12,y+9,14,names[i],soft);
    g.text(x+12,y+28,21,values[i],white,true);
  }
  for (int i=0;i<2;++i) {
    const float x=24+i*390, y=282;
    const float amount=val(state,i?"foam":"water");
    const float capacity=val(state,i?"foamCapacity":"capacity");
    const float percent=pumpPanel::tankFraction(amount,capacity);
    g.text(x,y,14,i?"Reserva de espuma":"Reserva de agua",white,true);
    g.text(x+190,y,13,std::to_string(int(amount))+" / "+
      (capacity>0?std::to_string(int(capacity)):"—")+" L",soft);
    g.box(x,y+25,356,9,g.ink(33,51,64),4);
    if (percent>0) g.box(x,y+25,356*percent,9,i?g.ink(232,161,80):aqua,4);
  }
  S alarms;
  for (const auto &entry : {std::pair<const char *,const char *>{"dry","Sin alimentación"},
       {"low","Nivel bajo"},{"hot","Temperatura alta"},{"high","Presión alta"}})
    if (state.value(entry.first,false)) alarms+=(alarms.empty()?"":" · ")+S(entry.second);
  g.text(812,278,14,"Alarmas",soft,true);
  g.text(812,300,14,alarms.empty()?"Sin avisos activos":alarms,
         alarms.empty()?aqua:g.ink(247,177,103),false,325);
  const auto &flows=state.value("flows",J::object());
  S outlets;
  for (auto it=flows.begin();it!=flows.end();++it) {
    if (!it.value().is_number() || it.value().get<float>()<=.05f) continue;
    const auto *card=cardBy(it.key(),true);
    const S name=card?card->at("en").get<S>():it.key();
    char flow[24]; std::snprintf(flow,sizeof(flow)," %.1f",it.value().get<float>());
    outlets+=(outlets.empty()?"":"  ·  ")+name+flow+" L/s";
  }
  g.text(24,344,14,"Descargas activas",soft,true);
  g.text(24,367,14,outlets.empty()?"Sin caudal en los ramales":outlets,white,false,1115);
  const char *labels[]{"Presión · psi","Régimen · RPM","Caudal · L/s","Consumo · L/s","Temperatura · °C"};
  constexpr float scales[]{200,2400,35,35,100};
  for (unsigned i=0;i<pumpTrace.samples[0].size();++i) {
    const float x=24+(i%3)*380, y=415+(i/3)*126;
    g.box(x,y,367,113,g.ink(22,36,48));
    g.text(x+12,y+9,14,labels[i],soft,true);
    if (pumpTrace.count<2) {
      g.text(x+12,y+59,12,"Recogiendo lecturas…",soft);
      continue;
    }
    const float maxY=std::max(scales[i],val(state,historyKeys[i]));
    ImVec2 points[120];
    for (unsigned k=0;k<pumpTrace.count;++k) {
      const unsigned start=(pumpTrace.head+pumpTrace.samples.size()-pumpTrace.count)%pumpTrace.samples.size();
      const auto &sample=pumpTrace.samples[(start+k)%pumpTrace.samples.size()];
      points[k]=g.point(x+12+343*k/float(pumpTrace.samples.size()-1),
                        y+99-67*std::clamp(sample[i]/maxY,0.f,1.f));
    }
    g.draw.AddLine(g.point(x+12,y+99),g.point(x+355,y+99),g.ink(61,82,99),g.s);
    g.draw.AddPolyline(points,pumpTrace.count,aqua,0,1.7f*g.s);
  }
}

inline void drawPumpGuide(ImDrawList &draw,const J &state,ULONGLONG now,Instance &owner) {
  if (!loadPumpGuide()) { guideOpen=false; return; }
  const auto screen=I::GetIO().DisplaySize;
  const float scale=std::min(screen.x/1280.f,screen.y/825.f);
  GuideCanvas g{draw,(screen.x-1200*scale)*.5f,(screen.y-700*scale)*.5f,
                scale,guideFade,guideOpen};
  const auto white=g.ink(238,246,251), soft=g.ink(157,182,199), aqua=g.ink(111,232,206);
  g.box(0,0,1200,700,g.ink(12,21,31),16);
  g.box(0,0,1200,54,g.ink(20,33,45),11);
  g.text(22,17,18,"Guía de la bomba",white,true);
  if (g.button(252,10,123,33,"Manual técnico",guideTab==0)) openPumpGuide(0);
  if (g.button(383,10,156,33,"Estado del sistema",guideTab==1)) openPumpGuide(1);
  if (g.button(547,10,106,33,"Diagramas",guideTab==2)) openPumpGuide(2);
  if (g.button(661,10,111,33,"Referencias",guideTab==3)) openPumpGuide(3);
  if (g.button(1054,10,126,33,"Volver al panel")) guideOpen=guideSearch=false;
  if (practice && g.button(780,10,103,33,"Módulos",guideTab==4)) openPumpGuide(4);
  if (guideTab==4 && practice) {
    g.text(25,76,25,"Formación interactiva",white,true);
    g.text(25,116,15,"Práctica de la simulación del videojuego · selecciona un módulo para reiniciarlo",soft);
    for (int i=0;i<int(pumpTraining.size());++i) {
      const float x=25+385.f*(i%3), y=150+99.f*(i/3);
      const auto &module=pumpTraining[i];
      if (g.button(x,y,369,38,std::to_string(i+1)+". "+module.at("title").get<S>(),tutorialStep==i)) {
        startPumpModule(owner,i);
        guideOpen=false;
      }
      g.text(x+8,y+43,12,module.at("intro"),soft,false,350);
      if ((completedModules>>i)&1u) g.text(x+8,y+77,11,"Completado",aqua,true);
    }
    return;
  }
  if (guideTab==1) {
    if (state.contains("controls")) drawPumpDashboard(g,state);
    else g.text(24,85,18,"Esperando estado de MFC",soft);
    return;
  }
  if (guideTab==2) {
    for (int i=0;i<int(pumpDiagrams.size());++i) {
      const auto &diagram=pumpDiagrams[i];
      if (g.button(24+270.f*i,75,252,34,diagram.at("title"),guideDiagram==i)) guideDiagram=i;
    }
    const auto &diagram=pumpDiagrams[guideDiagram];
    g.text(24,140,26,diagram.at("title"),white,true);
    g.text(24,183,16,diagram.at("description"),soft,false,1050);
    drawPumpDiagram(g,diagram,state,30,265,1150,now,true);
    g.text(24,664,13,"Esquema conceptual de LSFD CAD · selecciona un nodo para ver su ficha",soft);
    return;
  }
  if (guideTab==3) {
    g.text(25,80,25,"Referencias técnicas",white,true);
    g.text(25,119,15,"Fuentes identificadas en PUMP_SYSTEM_GUIDE.md. Las fichas separan la documentación de la simulación.",soft);
    int n=0;
    for (const auto &ref : pumpManual.at("references")) {
      const float y=157+88.f*n++;
      g.box(25,y,1150,74,g.ink(22,36,48));
      g.text(40,y+9,17,ref[0],white,true);
      g.text(40,y+39,13,ref[1],aqua);
      if (g.button(1040,y+18,119,34,"Copiar enlace")) I::SetClipboardText(ref[1].get_ref<const S &>().c_str());
    }
    return;
  }
  g.box(14,69,231,612,g.ink(17,28,39));
  if (g.button(25,78,207,33,"Todos los componentes",guideCategory<0)) {
    guideCategory=-1; guideScroll=0;
  }
  const auto &categories=pumpManual.at("categories");
  for (int i=0;i<int(categories.size());++i)
    if (g.button(25,119+42.f*i,207,34,categories[i],guideCategory==i)) {
      guideCategory=i; guideScroll=0;
    }
  if (I::IsMouseClicked(0)) guideSearch=g.over(260,73,300,38);
  g.box(260,73,300,38,guideSearch?g.ink(31,62,72):g.ink(23,39,51));
  g.text(272,83,15,guideQuery.empty()?"Buscar componentes":guideQuery,guideSearch?white:soft);
  if (!guideQuery.empty() && g.button(521,76,34,31,"×")) {guideQuery.clear();guideScroll=0;}
  if (guideSearch) {
    auto &io=I::GetIO();
    if (I::IsKeyPressed(ImGuiKey_Backspace) && !guideQuery.empty()) {
      std::size_t pos=guideQuery.size()-1;
      while (pos>0 && (static_cast<unsigned char>(guideQuery[pos])&0xc0)==0x80) --pos;
      guideQuery.resize(pos);
      guideScroll=0;
    }
    for (const ImWchar c : io.InputQueueCharacters) {
      if (c<32 || c>0xd7ff || guideQuery.size()>=56) continue;
      wchar_t wc=static_cast<wchar_t>(c);
      char utf8[4];
      const int count=WideCharToMultiByte(CP_UTF8,0,&wc,1,utf8,sizeof(utf8),nullptr,nullptr);
      if (count>0) {guideQuery.append(utf8,count);guideScroll=0;}
    }
  }
  const auto query=pumpSearchFold(guideQuery);
  std::vector<const J *> matches;
  for (const auto &entry : pumpManual.at("cards")) {
    if (guideCategory>=0 && entry.at("category")!=guideCategory) continue;
    if (!query.empty() && pumpSearchFold(entry.at("en").get<S>()+" "+entry.at("es").get<S>()+" "+
        entry.at("key").get<S>()).find(query)==S::npos) continue;
    matches.push_back(&entry);
  }
  constexpr float row=49, listTop=141, listHeight=526;
  const float limit=std::max(0.f,row*matches.size()-listHeight);
  if (g.over(260,listTop,300,listHeight)) guideScroll-=I::GetIO().MouseWheel*row*2;
  guideScroll=std::clamp(guideScroll,0.f,limit);
  g.text(263,117,13,std::to_string(matches.size())+" componentes",soft);
  g.draw.PushClipRect(g.point(260,listTop),g.point(562,listTop+listHeight),true);
  for (unsigned i=0;i<matches.size();++i) {
    const auto &entry=*matches[i];
    const float y=listTop+i*row-guideScroll;
    if (y+row<=listTop || y>=listTop+listHeight) continue;
    const bool selected=entry.at("id")==guideCard;
    g.box(260,y,297,row-4,selected?g.ink(23,79,93):g.ink(22,35,46),7);
    g.text(273,y+6,14,entry.at("en"),white,true);
    g.text(273,y+25,12,entry.at("es"),soft);
    if (g.over(260,std::max(y,listTop),297,std::min(y+row,listTop+listHeight)-std::max(y,listTop))
        && I::IsMouseClicked(0)) guideCard=entry.at("id");
  }
  g.draw.PopClipRect();
  if (limit>0) {
    const float thumb=listHeight*listHeight/(row*matches.size());
    g.box(561,listTop+(listHeight-thumb)*guideScroll/limit,3,thumb,aqua,2);
  }
  const auto *card=cardBy(guideCard);
  if (!matches.empty() && (!card || std::find(matches.begin(),matches.end(),card)==matches.end())) {
    card=matches.front();
    guideCard=card->at("id");
  }
  if (!card || matches.empty()) {
    g.text(588,105,20,"Sin coincidencias",white,true);
    g.text(588,138,14,"Prueba una etiqueta, su nombre en español o la variable de simulación.",soft,false,555);
    return;
  }
  g.box(577,72,601,609,g.ink(17,29,41));
  g.text(598,88,26,card->at("en"),white,true,559);
  g.text(598,125,16,card->at("es"),soft,false,559);
  g.box(598,159,224,143,g.ink(24,38,50));
  g.draw.PushClipRect(g.point(598,159),g.point(822,302),true);
  guideComponentArt(g,*card,605,164,210,131,state);
  g.draw.PopClipRect();
  g.text(842,160,13,"ESTADO ACTUAL",soft,true);
  g.text(842,185,22,guideValue(*card,state,now),aqua,true,308);
  g.text(842,223,14,card->at("motion"),white);
  g.text(842,244,13,"MFC · "+card->at("state").get<S>(),soft);
  if (g.button(841,265,186,32,"Localizar en el panel")) locateGuideCard(*card,now);
  const char *labels[]{"Función","Principio","En LSFD CAD"};
  const char *fields[]{"function","principle","cad"};
  for (int i=0;i<3;++i) {
    const float y=320+i*66.f;
    g.text(598,y,14,labels[i],aqua,true);
    g.text(598,y+21,14,card->at(fields[i]),white,false,554);
  }
  g.text(598,523,13,"Relacionados",soft,true);
  int n=0;
  for (const S key : card->at("related"))
    if (key!=card->at("key"))
      if (const auto *related=cardBy(key,true)) {
        S caption=related->at("en");
        if (caption.size()>23) caption=related->at("es");
        if (g.button(598+185.f*n++,547,178,34,caption)) {
          guideCategory=-1;guideQuery.clear();guideScroll=0;guideCard=related->at("id");
        }
      }
  const S ref=card->at("ref");
  if (!ref.empty() && pumpManual.at("references").contains(ref)) {
    const auto &reference=pumpManual.at("references").at(ref);
    if (g.button(598,604,325,34,"Fuente · "+reference[0].get<S>()))
      I::SetClipboardText(reference[1].get_ref<const S &>().c_str());
    g.text(598,649,12,"El enlace se copia al portapapeles.",soft);
  } else g.text(598,609,13,"Identificación de detalle sin referencia concluyente.",soft,false,545);
}
