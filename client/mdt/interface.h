#pragma once
#include "runtime.h"
#include "engine11_keys.h"

namespace mdt {
inline S assignedUnit, pendingRequest, pendingStatus, feedback, lastDispatch, alertIncident;
inline std::uint64_t sentAt=0, nextDisplay=0;
inline bool follow=true, headingUp=false, night=false, powered=true;
inline float zoomMdt=1.f, brightness=.9f;
inline Vec center{}, manual{};
inline bool manualValid=false, placingPin=false, pendingAck=false;
inline int scrollStep=0;
enum Page { Inc, Messages, Map, Status, Forms, Utils, PageCount };
inline void savePreference(const char *key,int value) {
  WritePrivateProfileStringA("MDT",key,std::to_string(value).c_str(),(root+"config.ini").c_str());
}
inline int preference(const char *key,int fallback,int minimum,int maximum) {
  return std::clamp(int(GetPrivateProfileIntA("MDT",key,fallback,(root+"config.ini").c_str())),
                    minimum,maximum);
}
inline void changeBrightness(float value) {
  brightness=std::clamp(value,.1f,1.f);
  savePreference("Brightness",int(std::round(brightness*100)));
}
inline void toggleNight() {
  night=!night;
  savePreference("NightMode",night);
}
inline void togglePower() {
  powered=!powered;
  screenPowered=powered;
  savePreference("Powered",powered);
  portable::mdtSound(powered ? "power_on" : "power_off");
}
inline int page=Inc, pendingPage=-1;
inline gps::State previousNavigation=gps::State::Idle;

inline void tone(const char *name) { portable::mdtSound(name); }
inline void startNavigation(Vec point) {
  route.start(point);
  follow=true;
  pendingPage=Map;
  tone("navigation");
}
inline bool incidentPoint(const J &incident,Vec &point) {
  const auto it=incident.find("point");
  if (it==incident.end() || !it->is_array() || it->size()!=2 ||
      !(*it)[0].is_number() || !(*it)[1].is_number())
    return false;
  point={(*it)[0].get<float>(),(*it)[1].get<float>(),0};
  return std::abs(point.x)<=3000 && std::abs(point.y)<=3000;
}
inline J assignedData() {
  const auto units=st.find("units");
  if (units==st.end() || !units->is_object())
    return J::object();
  const auto found=units->find(assignedUnit);
  return found==units->end() ? J::object() : *found;
}
inline J incident(const J &unitData) {
  const S id=unitData.value("incident",S{});
  const auto calls=st.find("calls");
  if (id.empty() || calls==st.end() || !calls->is_object())
    return J::object();
  const auto found=calls->find(id);
  return found==calls->end() ? J::object() : *found;
}

inline void map(const Matrix &matrix,const J &call) {
  if (I::Button(tr("Center").c_str())) {
    follow=true;
    tone("button");
  }
  I::SameLine();
  if (I::Button(tr(headingUp ? "Heading up" : "North up").c_str())) {
    headingUp=!headingUp;
    tone("button");
  }
  I::SameLine();
  I::BeginDisabled(route.state==gps::State::Idle);
  if (I::Button(tr("Cancel navigation").c_str())) route.cancel();
  I::EndDisabled();
  I::SameLine();
  I::BeginDisabled(!manualValid);
  if (I::Button(tr("Route to pin").c_str())) startNavigation(manual);
  I::EndDisabled();
  if (I::Button(placingPin ? "SELECT POINT" : "PLACE PIN")) placingPin=!placingPin;
  const P a=I::GetCursorScreenPos();
  const P available=I::GetContentRegionAvail();
  // Leave a line for route feedback and submit only a usable map rectangle.
  const P size(available.x, available.y-I::GetTextLineHeightWithSpacing());
  if (!positiveExtent(size.x,size.y)) return;
  const P b(a.x+size.x,a.y+size.y);
  const P mid((a.x+b.x)*.5f,(a.y+b.y)*.5f);
  I::InvisibleButton("##mdt_map",size);
  auto &io=I::GetIO();
  if (follow) center=matrix.position;
  const auto heading=std::atan2(matrix.forward.x,matrix.forward.y);
  const float turn=headingUp ? heading : 0.f;
  const float c=std::cos(turn), s=std::sin(turn);
  if (I::IsItemHovered() && io.MouseWheel)
    zoomMdt=std::clamp(zoomMdt*std::pow(1.2f,io.MouseWheel),.15f,15.f);
  const float scale=zoomMdt*.75f;
  if (I::IsItemActive() && I::IsMouseDragging(0)) {
    follow=false;
    center.x-= (io.MouseDelta.x*c-io.MouseDelta.y*s)/scale;
    center.y-= (-io.MouseDelta.x*s-io.MouseDelta.y*c)/scale;
  }
  auto toScreen=[&](float x,float y) -> P {
    x-=center.x;
    y-=center.y;
    return {mid.x+(x*c-y*s)*scale,mid.y-(x*s+y*c)*scale};
  };
  if (I::IsItemHovered() && (I::IsMouseClicked(1) || (placingPin && I::IsMouseClicked(0)))) {
    placingPin=false;
    const float dx=(io.MousePos.x-mid.x)/scale, dy=(mid.y-io.MousePos.y)/scale;
    manual={std::clamp(center.x+dx*c+dy*s,-3000.f,3000.f),
            std::clamp(center.y-dx*s+dy*c,-3000.f,3000.f),matrix.position.z};
    manualValid=true;
    tone("select");
  }
  auto *dl=I::GetWindowDrawList();
  dl->PushClipRect(a,b,true);
  dl->AddRectFilled(a,b,0xff101714);
  if (!overviewData.empty())
    if (auto image=atlas.get(overviewData.data(),1024))
      dl->AddImageQuad(image,toScreen(-3000,3000),toScreen(3000,3000),
                      toScreen(3000,-3000),toScreen(-3000,-3000));
  int textureBudget=3;
  if (scale>.3f && packed.size()==144*131072)
    for (int tile=0;tile<144;++tile) {
      const int x=tile%12*500-3000,y=3000-tile/12*500;
      const P tl=toScreen(float(x),float(y)), trp=toScreen(float(x+500),float(y)),
              br=toScreen(float(x+500),float(y-500)), bl=toScreen(float(x),float(y-500));
      if (std::max({tl.x,trp.x,br.x,bl.x})<a.x || std::min({tl.x,trp.x,br.x,bl.x})>b.x ||
          std::max({tl.y,trp.y,br.y,bl.y})<a.y || std::min({tl.y,trp.y,br.y,bl.y})>b.y)
        continue;
      if (!tiles[tile].ptr && textureBudget--<=0)
        continue;
      if (auto image=tiles[tile].get(packed.data()+tile*131072,512,true))
        dl->AddImageQuad(image,tl,trp,br,bl);
    }
  for (std::size_t j=route.segment;j+1<route.points.size();++j) {
    auto p=route.points[j], q=route.points[j+1];
    dl->AddLine(toScreen(p.x,p.y),toScreen(q.x,q.y),0xff36deb6,4.f);
  }
  Vec marker{};
  if (incidentPoint(call,marker))
    dl->AddCircleFilled(toScreen(marker.x,marker.y),7.f,0xff3c8bff);
  if (manualValid)
    dl->AddCircleFilled(toScreen(manual.x,manual.y),5.f,0xffffcb47);
  const auto car=matrix.position;
  const auto p=toScreen(car.x,car.y);
  const float relative=heading-turn;
  const P front(std::sin(relative),-std::cos(relative));
  dl->AddTriangleFilled({p.x+11*front.x,p.y+11*front.y},
                       {p.x-7*front.x-6*front.y,p.y-7*front.y+6*front.x},
                       {p.x-7*front.x+6*front.y,p.y-7*front.y-6*front.x},0xfff0ffff);
  const float rounded=std::max(10.f,std::round(65.f/scale/10.f)*10.f);
  const float length=rounded*scale;
  dl->AddLine({a.x+9,b.y-15},{a.x+9+length,b.y-15},0xffffffff,2);
  const auto meters=std::to_string(int(rounded))+" m";
  dl->AddText({a.x+9,b.y-34},0xffffffff,meters.c_str());
  dl->PopClipRect();
  switch(route.state) {
    case gps::State::Active:
      I::Text("%.0f m  %s",route.remaining,tr(route.turn>.52f ? "Left ahead" :
            route.turn<-.52f ? "Right ahead" : "Continue").c_str()); break;
    case gps::State::Searching: I::TextUnformatted(tr("Calculating route").c_str()); break;
    case gps::State::Unavailable: I::TextUnformatted(tr("Route unavailable").c_str()); break;
    case gps::State::Arrived: I::TextUnformatted(tr("Destination reached").c_str()); break;
    default: I::TextUnformatted(tr("Right click the map to place a destination").c_str()); break;
  }
}

inline void changeStatus(const char *code) {
  pendingAck=false;
  pendingRequest=sendOp("mdtStatus",{{"id",assignedUnit},{"status",code}});
  pendingStatus=code;
  sentAt=GetTickCount64();
  feedback=tr(pendingRequest.empty() ? "Connection unavailable" : "Awaiting confirmation");
  tone("button");
}
inline bool acknowledged(const J &call) {
  if (call.contains("runs") && call["runs"].is_array())
    for (const auto &run:call["runs"])
      if (run.value("unit",S{})==assignedUnit && !run.contains("clear") &&
          run.contains("acknowledged")) return true;
  return false;
}
inline void acknowledge(const J &call) {
  pendingRequest=sendOp("mdtAck",{{"id",call.value("id",S{})},{"unit",assignedUnit}});
  pendingAck=!pendingRequest.empty();
  sentAt=GetTickCount64();
  feedback=tr(pendingAck ? "Awaiting confirmation" : "Connection unavailable");
  tone("button");
}
inline void yellowBlock(const S &message) {
  if (message.empty()) return;
  const auto begin=I::GetCursorScreenPos();
  const float width=I::GetContentRegionAvail().x;
  if (!std::isfinite(width) || width<=10) return;
  const auto size=I::CalcTextSize(message.c_str(),nullptr,false,width-10);
  I::GetWindowDrawList()->AddRectFilled(begin,{begin.x+width,begin.y+size.y+6},IM_COL32(255,232,89,255));
  I::SetCursorScreenPos({begin.x+5,begin.y+3});
  I::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,1));
  I::PushTextWrapPos(I::GetCursorPosX()+width-10);
  I::TextUnformatted(message.c_str());
  I::PopTextWrapPos();
  I::PopStyleColor();
  I::Dummy({0,2});
}
inline void showMessages(const J &call) {
  I::TextUnformatted("RECEIVED MESSAGES");
  if (!call.contains("messages") || call["messages"].empty())
    I::TextUnformatted("NO MESSAGES FOR ASSIGNMENT");
  else for (const auto &message:call["messages"]) {
    const auto &units=message.value("units",J::array());
    if (units.empty() || std::find(units.begin(),units.end(),J(assignedUnit))!=units.end())
      yellowBlock(message.value("text",S{}));
  }
}
inline void showIncident(const J &call) {
  if (call.empty()) {
    I::TextUnformatted("NO ASSIGNED INCIDENT");
    return;
  }
  I::TextWrapped("%s / %s    %s",call.value("display",S{}).c_str(),
      call.value("area",S{}).c_str(),tr(call.value("type",S{})).c_str());
  if (call.contains("units") && call["units"].is_array())
    I::TextColored({1,.91f,.26f,1},"%s",join(call["units"]).c_str());
  if (call.value("dispatch",0LL)>0) {
    const auto seconds=std::time_t(call["dispatch"].get<long long>()/1000);
    std::tm clock{};
    if (!localtime_s(&clock,&seconds))
      I::Text("%s   %02d:%02d",call.value("state",S{}).c_str(),clock.tm_hour,clock.tm_min);
  }
  if (call.contains("messages"))
    for (auto it=call["messages"].rbegin();it!=call["messages"].rend();++it) {
      if (it->value("kind",S{})=="update") { yellowBlock(it->value("text",S{})); break; }
    }
  I::TextWrapped("%s",call.value("address",S{}).c_str());
  const auto crossStreet=call.value("cross",S{});
  if (!crossStreet.empty()) I::TextWrapped("X: %s",crossStreet.c_str());
  I::TextWrapped("%s",call.value("notes",S{}).c_str());
  if (call.value("id",S{})==alertIncident) alertIncident.clear();
  Vec point{};
  if (incidentPoint(call,point)) {
    if (I::Button("NAVIGATE")) startNavigation(point);
  } else if (I::Button("SET DESTINATION ON MAP")) {
    pendingPage=Map;
    placingPin=true;
  }
}
inline void showStatus(const J &unitData) {
  const bool valid=!unitData.empty();
  const S current=unitData.value("status",S{});
  I::Text("%s",valid ? unitData.value("name",assignedUnit).c_str() :
          tr("No authorized unit assigned").c_str());
  I::Text("%s",current.c_str());
  if (!feedback.empty()) I::TextWrapped("%s",feedback.c_str());
  if (!valid || !st.contains("statuses")) return;
  const char *codes[]={"AVI","DSP","HSP","ONS","OOS","QTR","RAD","TRN"};
  I::BeginDisabled(!online || !ready || !pendingRequest.empty());
  for (int i=0;i<8;++i) {
    const auto &code=codes[i];
    const auto definition=st["statuses"].find(code);
    if (definition==st["statuses"].end() || !definition->is_array() || definition->empty())
      continue;
    const S label=tr(str(definition->at(0)))+"##"+code;
    I::BeginDisabled(code==current);
    if (I::Button(label.c_str(),{190,49})) {
      changeStatus(code);
    }
    I::EndDisabled();
    if (i%3!=2) I::SameLine();
  }
  I::EndDisabled();
}
inline void utilities() {
  int percent=int(std::round(brightness*100));
  if (I::SliderInt("Brightness",&percent,10,100,"%d%%")) changeBrightness(percent/100.f);
  if (I::Checkbox("Night mode",&night)) savePreference("NightMode",night);
  int boost=int(std::round(nighttimeBoost*100));
  if (I::SliderInt("Automatic night compensation",&boost,0,24,"%d%%")) {
    nighttimeBoost=boost/100.f;
    savePreference("NightBoost",boost);
  }
  int volume=portable::mdtVolume.load();
  if (I::SliderInt("MDT volume",&volume,0,100)) {
    portable::mdtVolume=volume;
    savePreference("Volume",volume);
  }
  I::Checkbox("Follow vehicle",&follow);
  I::Checkbox("Heading up",&headingUp);
  I::TextUnformatted("LSFD CAD " CAD_VERSION_LABEL);
  I::Text("MFC %s",serverVersion.c_str());
  I::Text("GPS %s",route.state==gps::State::Unavailable ? "ROUTE UNAVAILABLE" : "POSITION AVAILABLE");
}
inline bool key(const char *name, P size, ImVec4 color) {
  I::PushStyleColor(ImGuiCol_Button,color);
  I::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(color.x*.83f,color.y*.83f,color.z*.83f,1));
  I::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(color.x*.67f,color.y*.67f,color.z*.67f,1));
  I::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,1));
  const bool pressed=I::Button(name,size);
  I::PopStyleColor(4);
  return pressed;
}
inline void selectPage(int target) {
  if (target!=page) {
    pendingPage=target;
    tone("tab");
  }
}
inline void applyPage() {
  if (pendingPage>=0) page=pendingPage;
  pendingPage=-1;
}
inline void drawUi(const Matrix &matrix) {
  const P canvas=I::GetIO().DisplaySize;
  if (!positiveExtent(canvas.x,canvas.y)) return;
  const float footerTop=canvas.y-68;
  I::SetNextWindowPos({0,0});
  I::SetNextWindowSize(canvas);
  const bool visible=I::Begin("##Terminal",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
           ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar);
  if (visible && powered) {
    const auto assigned=assignedData();
    const auto call=incident(assigned);
    const bool linked=online && ready;
    const S status=assigned.value("status",S{});
    const S statusText=status.empty() || !st.contains("statuses") ||
      !st["statuses"].contains(status) ? status : str(st["statuses"][status][0]);
    const ImVec4 yellow{1,.83f,.30f,1}, green{.56f,.81f,.34f,1},
                 red{1,.29f,.18f,1}, grey{.82f,.83f,.87f,1};
    const char *tabs[]={"INC F2","MESSAGES","MAP","STATUS","FORMS","UTILS"};
    const ImVec4 colors[]={red,green,yellow,yellow,yellow,yellow};
    const float widths[]={85,110,76,89,83,83};
    for (int i=0;i<PageCount;++i) {
      if (key(tabs[i],{widths[i],35},colors[i])) selectPage(i);
      I::SameLine();
    }
    const auto badge=I::GetCursorScreenPos();
    I::GetWindowDrawList()->AddRectFilled(badge,{badge.x+80,badge.y+35},IM_COL32(138,23,21,255));
    I::GetWindowDrawList()->AddText({badge.x+16,badge.y+5},IM_COL32_WHITE,"LSFD");
    I::Dummy({80,35});
    I::BeginGroup();
    if (key("UP",{66,54},grey)) scrollStep=-1;
    if (key("DN",{66,54},grey)) scrollStep=1;
    if (key("USTAT",{66,54},yellow)) selectPage(Status);
    I::BeginDisabled(!linked || assigned.empty() || status=="AVI" || !pendingRequest.empty());
    if (key("AVL",{66,54},yellow)) changeStatus("AVI");
    I::EndDisabled();
    I::BeginDisabled(!linked || call.empty() || acknowledged(call) || !pendingRequest.empty());
    if (key("ACK",{66,54},red)) acknowledge(call);
    I::EndDisabled();
    I::EndGroup();
    I::SameLine();
    I::BeginGroup();
    I::PushStyleColor(ImGuiCol_Text,ImVec4(.78f,.81f,.86f,1));
    I::TextUnformatted(!alertIncident.empty() ? "NEW DISPATCH    LSFD" :
      page==Messages ? "MESSAGES    LSFD" : "UNIT TERMINAL    LSFD");
    I::PopStyleColor();
    I::Separator();
    const float contentHeight=footerTop-I::GetCursorPosY();
    if (positiveExtent(I::GetContentRegionAvail().x,contentHeight)) {
      I::PushID(page);
      if (I::BeginChild("##mdt_content",{0,contentHeight},ImGuiChildFlags_Borders)) {
        if (scrollStep) {
          I::SetScrollY(std::clamp(I::GetScrollY()+64.f*scrollStep,0.f,I::GetScrollMaxY()));
          scrollStep=0;
        }
        switch(page) {
          case Inc: showIncident(call); break;
          case Messages: showMessages(call); break;
          case Map: map(matrix,call); break;
          case Status: showStatus(assigned); break;
          case Forms: I::TextUnformatted("NO FORMS AVAILABLE"); break;
          case Utils: utilities(); break;
        }
      }
      I::EndChild();
      I::PopID();
    }
    I::EndGroup();
    if (canvas.x>113 && footerTop>0) {
      I::SetCursorPosY(footerTop);
      I::Separator();
      I::SetWindowFontScale(.78f);
      I::Text("INC: %s   TYPE: %s", call.value("display",S{"--"}).c_str(),
              tr(call.value("type",S{"--"})).c_str());
      I::PushClipRect(I::GetCursorScreenPos(),{canvas.x-113,canvas.y-18},true);
      I::Text("LOC: %s   STATUS: %s",call.value("address",S{"--"}).c_str(),statusText.c_str());
      I::PopClipRect();
      I::TextColored(linked ? ImVec4(.55f,1,.39f,1) : grey,
        "%s   %s   GPS OK   %s",linked ? "COM OK" : "COM --",
        assignedUnit.empty() ? "--" : assignedUnit.c_str(),
        linked ? "LINK CONNECTED" : connectOn ? "RECONNECTING" : "OFFLINE");
      I::SameLine(canvas.x-107);
      I::SetCursorPosY(canvas.y-26);
      if (key("MSG F10",{101,22},yellow)) selectPage(Messages);
      I::SetWindowFontScale(1.f);
    }
  }
  I::End();
  applyPage();
}

struct MouseEdge { int button; bool pressed; P position; };
inline std::vector<MouseEdge> mouseEdges;
inline bool physicalPress=false;
inline bool screenButton[2]{};
inline bool physicalControls(const Matrix &matrix,P mouse,
                             decltype(&project) projectFace=project) {
  if (!profile->engine11Keys)
    return false;
  for (int i=0;i<int(lowerKeys.size());++i) {
    std::array<Vec,4> projected{};
    Uv uv{};
    if (!projectFace(matrix,lowerKeys[i],projected) || !screenUv(mouse.x,mouse.y,projected,uv))
      continue;
    if (i==3) togglePower();
    else if (powered) {
      switch(i) {
        case 0: selectPage(Inc); break;
        case 1: selectPage((page+PageCount-1)%PageCount); break;
        case 2: selectPage((page+1)%PageCount); break;
        case 4: changeBrightness(brightness-.1f); tone("button"); break;
        case 5: changeBrightness(brightness+.1f); tone("button"); break;
        case 6: tone("error"); break; // No authorized emergency operation in MFC.
      }
    }
    return true;
  }
  for (int i=0;i<int(engine11Keys.size());++i) {
    std::array<Vec,4> projected{};
    Uv uv{};
    if (!projectFace(matrix,engine11Keys[i],projected) ||
        !screenUv(mouse.x,mouse.y,projected,uv))
      continue;
    if (!powered) return true;
    switch(i) {
      case 0: selectPage(Inc); break;
      case 1: selectPage(Map); break;
      case 2: selectPage(Status); break;
      case 3: selectPage(Utils); break;
      case 4: selectPage((page+PageCount-1)%PageCount); break;
      case 5: selectPage((page+1)%PageCount); break;
      case 6: changeBrightness(brightness-.1f); tone("button"); break;
      case 7: changeBrightness(brightness+.1f); tone("button"); break;
      case 8: toggleNight(); tone("button"); break;
      case 9: selectPage(Messages); break;
      case 10: scrollStep=1; tone("button"); break;
      case 11: selectPage(Inc); break;
    }
    return true;
  }
  return false;
}

inline void inputReleased() {
  if (vehicle) tone("power_off");
  closeTerminal();
}

inline void tick() {
  const auto now=GetTickCount64();
  if (mdtTogglePending.exchange(false) && foreground()) {
    if (vehicle) {
      tone("power_off");
      closeTerminal();
    } else if (startTerminal()) {
      onMdtInputReleased=inputReleased;
      powered=preference("Powered",1,0,1)!=0;
      screenPowered=powered;
      night=preference("NightMode",0,0,1)!=0;
      brightness=preference("Brightness",90,10,100)/100.f;
      nighttimeBoost=preference("NightBoost",12,0,24)/100.f;
      portable::mdtVolume=preference("Volume",portable::mdtVolume.load(),0,100);
      mouseEdges.clear();
      pendingPage=-1;
      scrollStep=0;
      physicalPress=false;
      screenButton[0]=screenButton[1]=false;
      nextDisplay=0;
      tone("power_on");
    } else {
      flash(tr("MDT requires an equipped vehicle and the front passenger seat"));
    }
  }
  if (!pendingRequest.empty() && now-sentAt>8000) {
    pendingRequest.clear();
    feedback=tr("Confirmation timed out");
    tone("error");
  }
  if (route.state!=previousNavigation) {
    if (route.state==gps::State::Arrived) tone("arrival");
    if (route.state==gps::State::Unavailable) tone("error");
    previousNavigation=route.state;
  }
  if (route.recalculated) tone("recalculation");
  if (!vehicle || !safe || passengerVehicle()!=vehicle || displayFailed ||
      !displayReady() || FAILED(device->TestCooperativeLevel()))
    return;
  const auto &matrix=*at<Matrix *>(vehicle,0x14);
  const auto pos=portable::cursor;
  const bool left=I::IsMouseDown(0);
  const bool clicked=I::IsMouseClicked(0);
  if (clicked && portable::hasCursor) {
    physicalPress=physicalControls(matrix,pos);
    applyPage();
  }
  const bool consumed=physicalPress;
  if (!left) physicalPress=false;
  std::array<Vec,4> projected{};
  Uv uv{};
  const bool hover=powered && !consumed && portable::hasCursor &&
    project(matrix,profile->corners,projected) && screenUv(pos.x,pos.y,projected,uv);
  const P cursorOnScreen=hover ? P(uv.u*logicalWidth,uv.v*logicalHeight)
                              : P(-FLT_MAX,-FLT_MAX);
  if (consumed || !powered || mouseEdges.size()>=16) {
    mouseEdges.clear();
    screenButton[0]=screenButton[1]=false;
  } else for (int button=0;button<2;++button) {
    if (hover && I::IsMouseClicked(button)) {
      screenButton[button]=true;
      mouseEdges.push_back({button,true,cursorOnScreen});
    }
    if (screenButton[button] && !I::IsMouseDown(button)) {
      screenButton[button]=false;
      mouseEdges.push_back({button,false,cursorOnScreen});
    }
  }
  if (now<nextDisplay) return;
  const auto elapsed=nextDisplay ? std::min(250ull,now-nextDisplay+45) : 45ull;
  nextDisplay=now+45;
  const int wheel=mdtWheel.exchange(0);
  ContextScope scope;
  auto &io=I::GetIO();
  io.DisplaySize={logicalWidth,logicalHeight};
  io.DeltaTime=float(elapsed)/1000;
  for (const auto &edge:mouseEdges) {
    io.AddMousePosEvent(edge.position.x,edge.position.y);
    io.AddMouseButtonEvent(edge.button,edge.pressed);
  }
  mouseEdges.clear();
  io.AddMousePosEvent(cursorOnScreen.x,cursorOnScreen.y);
  io.AddMouseButtonEvent(0,screenButton[0]);
  io.AddMouseButtonEvent(1,screenButton[1]);
  if (hover && wheel) io.AddMouseWheelEvent(0,float(wheel)/WHEEL_DELTA);
  ImGui_ImplDX9_NewFrame();
  if (!io.Fonts->IsBuilt() || !io.Fonts->TexID) return;
  I::NewFrame();
  drawUi(matrix);
  I::Render();
  if (!uploadDisplay(I::GetDrawData(),powered ? brightness*(night ? .55f : darkCab() ? .84f : 1.f) : 0.f))
    displayFailed=true;
}
}

inline void mdtReceive(const S &op,const J &message) {
  using namespace mdt;
  if (qa)
    return;
  if (op=="session") {
    const auto unitId=message.at("payload").value("mdtUnit",S{});
    if (unitId!=assignedUnit) {
      alertIncident.clear();
      lastDispatch.clear();
    }
    assignedUnit=unitId;
  } else if (op=="connected" || op=="lost") {
    if (!pendingRequest.empty()) {
      pendingRequest.clear();
      feedback=tr("Connection lost before confirmation");
    }
    if (vehicle) tone(op=="connected" ? "online" : "offline");
  } else if (!pendingRequest.empty() && message.value("requestId",S{})==pendingRequest) {
    if (op=="ack" && (pendingAck || assignedData().value("status",S{})==pendingStatus)) {
      feedback=tr("Confirmed");
      tone(pendingAck ? "dispatch_ack" : "status");
      pendingAck=false;
      pendingRequest.clear();
    } else if (op=="error") {
      feedback=tr(message.at("payload").value("message",S{"Rejected"}));
      tone("error");
      pendingRequest.clear();
    }
  }
}

inline void mdtDispatch(const J &call, bool hasCadAlert) {
  if (qa || mdt::assignedUnit.empty() || !call.contains("units"))
    return;
  const S id=call.value("id",S{});
  const auto &units=call["units"];
  if (id.empty() || id==mdt::lastDispatch ||
      std::find(units.begin(),units.end(),J(mdt::assignedUnit))==units.end())
    return;
  mdt::lastDispatch=id;
  mdt::alertIncident=id;
  if (!hasCadAlert)
    mdt::tone("dispatch");
}
