#include "../client/main.cpp"
#include <imgui_internal.h>
#include <cassert>
#include <limits>
#include <map>
#ifdef NDEBUG
#error The MDT regression requires assertions.
#endif

static std::map<ImGuiID,ImRect> boxes;
static std::map<S,ImRect> controls;
void ImGuiTestEngineHook_ItemAdd(ImGuiContext *,ImGuiID id,const ImRect &box,const ImGuiLastItemData *) {
  boxes.insert_or_assign(id,box);
}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext *,ImGuiID id,const char *label,ImGuiItemStatusFlags) {
  if (boxes.count(id)) controls.insert_or_assign(label,boxes.at(id));
}
void ImGuiTestEngineHook_Log(ImGuiContext *,const char *,...) {}
const char *ImGuiTestEngine_FindItemDebugLabel(ImGuiContext *,ImGuiID) { return ""; }

static const std::array<mdt::Vec,4> *face;
static bool projectFixture(const mdt::Matrix &,const std::array<mdt::Vec,4> &local,
                           std::array<mdt::Vec,4> &out) {
  if (&local!=face) return false;
  out={{{0,0,1},{20,0,1},{20,20,1},{0,20,1}}};
  return true;
}
int main(int argc,char **) {
  const auto scratch=std::filesystem::temp_directory_path()/
      ("lsfd-hotfix-"+std::to_string(GetCurrentProcessId()));
  std::filesystem::create_directory(scratch);
  root="client/";
  auto create=[] {
    mdt::context=I::CreateContext();
    I::SetCurrentContext(mdt::context);
    mdt::context->TestEngineHookItems=true;
    mdt::terminalStyle();
    I::GetIO().Fonts->Build();
  };
  create();
  root=scratch.string()+"/";
  mdt::assignedUnit="E11";
  online=ready=true;
  st["units"]["E11"]={{"incident","fixture"},{"status","DSP"}};
  st["calls"]["fixture"]={{"id","fixture"},{"address","Market Street"}};
  for (const char *code:{"AVI","DSP","HSP","ONS","OOS","QTR","RAD","TRN"})
    st["statuses"][code]=J::array({code});
  mdt::Matrix matrix{{1,0,0},0,{0,1,0},0,{0,0,1},0,{0,0,0},0};
  auto frame=[&](P mouse=P(-FLT_MAX,-FLT_MAX),bool down=false,P size=P(640,480)) {
    boxes.clear();
    controls.clear();
    auto &io=I::GetIO();
    io.DisplaySize=size;
    io.DeltaTime=1.f/60;
    io.AddMousePosEvent(mouse.x,mouse.y);
    io.AddMouseButtonEvent(0,down);
    I::NewFrame();
    mdt::drawUi(matrix);
    I::Render();
    assert(I::GetDrawData()->Valid);
  };
  auto click=[&](const char *label) {
    assert(controls.count(label));
    const auto point=controls.at(label).GetCenter();
    frame(point);
    frame(point,true);
    frame(point);
    frame(point);
  };

  // ImGui computes zero available width when the window content width is
  // consumed by padding. Exercise the production MAP path in that window.
  I::GetIO().DisplaySize={640,480};
  I::NewFrame();
  I::PushStyleVar(ImGuiStyleVar_WindowMinSize,{1,1});
  I::SetNextWindowSize({10,260});
  I::Begin("Narrow MAP",nullptr,ImGuiWindowFlags_NoDecoration);
  assert(I::GetContentRegionAvail().x==0);
  if (argc>1) {
    const auto available=I::GetContentRegionAvail();
    I::InvisibleButton("##mdt_map", {available.x,std::max(120.f,available.y-30.f)});
    return 2;
  }
  mdt::map(matrix,J::object());
  assert(I::GetCurrentWindow()->GetID("##mdt_map")!=I::GetItemID());
  I::End();
  I::PopStyleVar();
  I::Render();

  frame();
  const char *tabs[]={"INC F2","MESSAGES","MAP","STATUS","FORMS","UTILS"};
  for (int round=0;round<4;++round)
    for (int page=0;page<mdt::PageCount;++page) {
      click(tabs[page]);
      assert(mdt::page==page);
    }
  click("USTAT");
  assert(mdt::page==mdt::Status);
  for (const char *code:{"AVI","HSP","ONS","OOS","QTR","RAD","TRN"}) {
    const S label=S(code)+"##"+code;
    click(label.c_str());
    assert(outgoing.back()["payload"]["status"]==code);
    mdt::pendingRequest.clear();
    frame();
  }
  click("AVL");
  assert(outgoing.back()["payload"]["status"]=="AVI");
  mdt::pendingRequest.clear();
  frame();
  click("ACK");
  assert(outgoing.back()["event"]=="mdtAck");
  mdt::pendingRequest.clear();
  frame();
  click("UP");
  click("DN");
  click("MSG F10");
  assert(mdt::page==mdt::Messages);
  click("MAP");
  click("Center");
  click("North up");
  assert(mdt::headingUp);
  click("PLACE PIN");
  assert(mdt::placingPin);
  click("SELECT POINT");
  assert(!mdt::placingPin);
  mdt::manual={120,-340,0};
  mdt::manualValid=true;
  frame();
  click("Route to pin");
  assert(mdt::route.state==gps::State::Searching);
  click("Cancel navigation");
  assert(mdt::route.state==gps::State::Idle);

  mdt::Profile engine{};
  engine.engine11Keys=true;
  mdt::profile=&engine;
  for (auto *row:{&mdt::lowerKeys.front(),&mdt::engine11Keys.front()}) {
    const int count=row==&mdt::lowerKeys.front() ? 7 : 12;
    for (int i=0;i<count;++i) {
      face=row+i;
      assert(mdt::physicalControls(matrix,{10,10},projectFixture));
      mdt::applyPage();
      frame();
    }
  }
  face=&mdt::lowerKeys[3];
  for (int i=0;i<10;++i) {
    const bool wasOn=mdt::powered;
    assert(mdt::physicalControls(matrix,{10,10},projectFixture));
    assert(mdt::powered!=wasOn);
    frame();
  }
  if (!mdt::powered) mdt::togglePower();
  for (const P size:{P(1920,1080),P(640,480),P(76,130),P(10,10),P(0,0)}) {
    mdt::page=mdt::Map;
    frame({-FLT_MAX,-FLT_MAX},false,size);
  }
  const float nan=std::numeric_limits<float>::quiet_NaN();
  assert(!mdt::positiveExtent(nan,25) && !mdt::positiveExtent(25,INFINITY));
  assert(!mdt::positiveExtent(-5,25) && !mdt::positiveExtent(25,.5f));
  mdt::Uv uv{};
  std::array<mdt::Vec,4> projected{{{0,0,1},{20,0,1},{20,20,1},{0,20,1}}};
  assert(mdt::screenUv(10,10,projected,uv) && uv.u==.5f && uv.v==.5f);
  assert(!mdt::screenUv(nan,10,projected,uv));
  assert(!mdt::displayReady() && !mdt::createDisplay());
  auto *terminal=mdt::context;
  auto *prior=I::CreateContext();
  I::SetCurrentContext(prior);
  mdt::releaseDisplay();
  assert(I::GetCurrentContext()==prior && !mdt::context && !mdt::displayReady());
  assert(terminal!=prior);
  root="client/";
  create();
  I::SetCurrentContext(mdt::context);
  frame();
  I::SetCurrentContext(prior);
  mdt::releaseDisplay();
  I::DestroyContext(prior);
  std::filesystem::remove(scratch/"config.ini");
  std::filesystem::remove(scratch);
  puts("MDT offline interaction regression passed");
}
