#include "../client/main.cpp"
#include <cassert>

static unsigned gameKeys, gameChars;
static LRESULT CALLBACK gameInput(HWND h, UINT m, WPARAM w, LPARAM l) {
  gameKeys += m == WM_KEYDOWN || m == WM_KEYUP;
  gameChars += m == WM_CHAR;
  return DefWindowProcW(h,m,w,l);
}

static BOOL __cdecl gameChar(unsigned) {
  ++gameChars;
  return FALSE;
}

static void checkCadKeyboard(HWND host) {
  window = host;
  qa = true;
  sampInputProc = gameInput;
  sampCharInput = gameChar;
  prevProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(host,GWLP_WNDPROC,LONG_PTR(gameInput)));
  assert(prevProc);
  assert(ImGui_ImplWin32_Init(host));
  cadQueueHook = SetWindowsHookExW(WH_GETMESSAGE,captureQueue,nullptr,GetCurrentThreadId());
  assert(cadQueueHook);

  auto &io = I::GetIO();
  io.DisplaySize = {1600,900};
  io.ConfigInputTrickleEventQueue = false;
  io.Fonts->Build();
  auto pump = [] {
    MSG event;
    while (PeekMessageW(&event,nullptr,0,0,PM_REMOVE)) {
      TranslateMessage(&event);
      DispatchMessageW(&event);
    }
  };
  auto key = [&](WPARAM vk) {
    const LPARAM scan = MapVirtualKeyW(UINT(vk),MAPVK_VK_TO_VSC) << 16;
    PostMessageW(host,WM_KEYDOWN,vk,scan | 1);
    PostMessageW(host,WM_KEYUP,vk,scan | 0xc0000001);
    pump();
  };

  key('T');
  assert(gameKeys==2 && gameChars==1);
  testModifiers = 1;
  proc(host,WM_KEYDOWN,'O',1);
  updateCAD();
  proc(host,WM_KEYUP,'O',1);
  assert(opened && cadKeyboard && !io.WantCaptureKeyboard);
  key('T');
  key('7');
  key(VK_SPACE);
  assert(gameKeys==2 && gameChars==1);
  captureSampInput(host,WM_CHAR,'t',0);
  assert(captureSampChar('T'));
  assert(gameChars==1);
  I::NewFrame();
  assert(io.InputQueueCharacters.Size==5);
  assert(io.InputQueueCharacters[0]=='t' && io.InputQueueCharacters[1]=='7' &&
         io.InputQueueCharacters[2]==' ' && io.InputQueueCharacters[3]=='t' &&
         io.InputQueueCharacters[4]=='T');
  I::EndFrame();

  for (const auto vk : {'W','A','S','D','F','G'})
    key(vk);
  key(VK_BACK);
  key(VK_DELETE);
  key(VK_RETURN);
  key(VK_LEFT);
  assert(gameKeys==2 && gameChars==1);
  captureSampInput(host,WM_KEYDOWN,'O',1);
  updateCAD();
  proc(host,WM_KEYUP,'O',1);
  assert(!opened && !cadKeyboard);
  assert(!captureSampChar('t') && gameChars==2);
  releaseKeys['T'] = true;
  captureSampInput(host,WM_KEYDOWN,'T',1L << 30);
  captureSampInput(host,WM_KEYUP,'T',1L << 31);
  assert(gameKeys==2 && !releaseKeys['T']);
  key('T');
  assert(gameKeys==4 && gameChars==3);

  proc(host,WM_KEYDOWN,'O',1);
  updateCAD();
  assert(opened && cadKeyboard);
  proc(host,WM_KILLFOCUS,0,0);
  assert(!opened && !cadKeyboard);
  UnhookWindowsHookEx(cadQueueHook);
  cadQueueHook = nullptr;
  SetWindowLongPtrW(host,GWLP_WNDPROC,LONG_PTR(prevProc));
  ImGui_ImplWin32_Shutdown();
  qa = false;
  testModifiers = 0;
  window = nullptr;
}

// Runs against an extracted Mod Loader resource directory without loading game
// code. The DX9 device and both ImGui draw lists use the production path.
int main(int argc, char **argv) {
  assert(argc == 3 || argc == 4);
  root = std::string(argv[1]) + "/";
  const auto output = std::filesystem::path(argv[2]);
  std::filesystem::create_directories(output);
  const HWND host = CreateWindowA("STATIC", "LSFD apparatus offline",
      WS_POPUP, 0, 0, 1600, 900, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
  assert(host);
  auto *dx = Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx);
  D3DPRESENT_PARAMETERS pp{};
  pp.Windowed = TRUE;
  pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  pp.hDeviceWindow = host;
  pp.BackBufferWidth = 1600;
  pp.BackBufferHeight = 900;
  pp.BackBufferFormat = D3DFMT_X8R8G8B8;
  assert(SUCCEEDED(dx->CreateDevice(0, D3DDEVTYPE_HAL, host,
      D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &device)));

  I::CreateContext();
  I::GetIO().IniFilename = nullptr;
  assert(ImGui_ImplDX9_Init(device));
  const auto fonts = root + "Resources/Apparatus/Fonts/";
  apparatusCad::panelMedium = I::GetIO().Fonts->AddFontFromFileTTF(
      (fonts + "Inter-Medium.ttf").c_str(), 28.f);
  apparatusCad::panelSemiBold = I::GetIO().Fonts->AddFontFromFileTTF(
      (fonts + "Inter-SemiBold.ttf").c_str(), 30.f);
  apparatusCad::panelReadout = I::GetIO().Fonts->AddFontFromFileTTF(
      (fonts + "Inter-SemiBold.ttf").c_str(), 100.f);
  checkCadKeyboard(host);
  assert(apparatusCad::loadPanels());

  using namespace apparatusCad;
  mdt::Matrix vehicle{{0,1,0},0,{-1,0,0},0,{0,0,1},0,{12,18,3},0};
  Instance apparatus;
  apparatus.world = vehicle;
  apparatus.stationary = true;
  apparatus.seen = GetTickCount64();
  alignas(void *) BYTE ped[0x544]{};
  mdt::Matrix position{};
  mdt::at<mdt::Matrix *>(ped, 0x14) = &position;
  mdt::at<float>(ped, 0x540) = 100;
  position.position = vehicle.transform({-1.7f, -.14f, 0});
  assert(panelSide(apparatus, ped) == 0);
  position.position = vehicle.transform({1.7f, -.14f, 0});
  assert(panelSide(apparatus, ped) == 1);
  position.position = vehicle.transform({1.7f, 2.5f, 0});
  assert(panelSide(apparatus, ped) == -1);
  position.position = vehicle.transform({0, 0, 0});
  assert(panelSide(apparatus, ped) == -1);
  apparatus.stationary = false;
  position.position = vehicle.transform({1.7f, -.14f, 0});
  assert(panelSide(apparatus, ped) == -1);

  apparatus.state = {{"controls", {{"engage",1},{"throttle",.6},{"target",.32},
      {"tank",1},{"inlet",.42},{"out30",.62},{"out83",.35}}},
      {"pressure",120},{"intake",17},{"rpm",1680},{"temperature",42},
      {"flow",5},{"foam",38},{"water",1470},{"capacity",1800}};
  J trace = J::array();
  if (argc==4) {
    std::ifstream file(argv[3]);
    trace=J::parse(file);
    assert(trace.is_array() && trace.size()>1);
    apparatus.state = trace.back();
  }
  assert(loadPumpGuide());
  assert(pumpManual.at("cards").size()==panels[0].layers.size()+panels[1].layers.size());
  const auto *master=cardBy("pressure",true);
  assert(master && guideLocation(*master).second);
  assert(pumpSearchFold("Presión")=="presion");
  const bool hasTiller = std::filesystem::is_regular_file(
      root + "Resources/Apparatus/Blender544/tiller-544.json");
  if (hasTiller) {
    assert(tiller::load());
    // Match the physical Tiller hierarchy under either root, without a model-ID gate.
    alignas(void *) BYTE rootFrame[80]{}, rear[80]{}, turn[80]{}, base[80]{}, console[80]{}, stick[80]{};
    auto parent = [](BYTE *frame, BYTE *ancestor) { mdt::at<BYTE *>(frame,4) = ancestor; };
    const mdt::Matrix identity{{1,0,0},0,{0,1,0},0,{0,0,1},0,{0,0,0},0};
    tiller::Frames frames{turn,base,console,stick};
    parent(turn,rootFrame);
    parent(base,turn);
    parent(console,turn);
    parent(stick,console);
    auto turnLocal = identity;
    turnLocal.position = {.020214f,5.611494f,1.420364f};
    mdt::at<mdt::Matrix>(turn,16) = turnLocal;
    assert(S(tiller::matchProfile(frames,rootFrame).name) == "Truck 11 / remolque");
    auto platform = vehicle;
    assert(tiller::platformWorld(turn,rootFrame,platform));
    const auto stand = vehicle.transform({-1.139786f,5.461494f,1.536389f});
    assert(mdt::dot(platform.transform(tiller::deck)-stand,platform.transform(tiller::deck)-stand) < 1e-6f);
    assert(!tiller::operatorZone(platform,stand+vehicle.up*.95f,tiller::deck).blocked);
    assert(!tiller::operatorZone(platform,stand+vehicle.up*.55f+vehicle.forward*.37f,tiller::deck).blocked);
    assert(tiller::operatorZone(platform,stand+vehicle.up*.25f,tiller::deck).blocked);
    assert(tiller::operatorZone(platform,stand-vehicle.up*.5f,tiller::deck).blocked);
    assert(tiller::operatorZone(platform,stand-vehicle.forward*2.f+vehicle.up*.95f,tiller::deck).blocked);

    parent(turn,rear);
    parent(rear,rootFrame);
    auto rearLocal = identity;
    rearLocal.position = {.00130f,-7.43422f,-.20393f};
    mdt::at<mdt::Matrix>(rear,16) = rearLocal;
    assert(S(tiller::matchProfile(frames,rootFrame).name) == "Truck 11 / integrado");
    platform = vehicle;
    assert(tiller::platformWorld(turn,rootFrame,platform));
    const auto unified = vehicle.transform({-1.138486f,-1.972726f,1.332459f});
    assert(mdt::dot(platform.transform(tiller::deck)-unified,platform.transform(tiller::deck)-unified) < 1e-6f);
    assert(!tiller::operatorZone(platform,unified+vehicle.up*.60f,tiller::deck).blocked);
    assert(!tiller::matchProfile({turn,base,console,nullptr},rootFrame).name);
    parent(rear,nullptr);
    assert(!tiller::platformWorld(turn,rootFrame,platform));
    // Apparatus base/firela.dff: ladder_base hangs from ladder_aereal,
    // while ladder_control attaches to ladder one level higher.
    tiller::Frames original{};
    original.donorLadder = rear;
    original.donorBoom = turn;
    original.donorBase = base;
    original.donorTurn = stick;
    original.donorConsole = console;
    original.kingpin = rootFrame;
    parent(rear,rootFrame);
    parent(turn,rear);
    parent(base,turn);
    parent(stick,turn);
    parent(console,rear);
    auto ladder = identity, boom = identity, platformFrame = identity;
    ladder.position = {.017806f,-1.621598f,1.068347f};
    boom.position = {.008903f,-.160070f,.756745f};
    platformFrame.position = boom.position * -1.f;
    mdt::at<mdt::Matrix>(rear,16) = ladder;
    mdt::at<mdt::Matrix>(turn,16) = boom;
    mdt::at<mdt::Matrix>(base,16) = platformFrame;
    const auto profile = tiller::matchProfile(original,rootFrame);
    assert(profile.name && profile.anchor == base);
    platform = vehicle;
    assert(tiller::platformWorld(profile.anchor,rootFrame,platform));
    const auto firelaStand = vehicle.transform({-1.015f,-1.756f,1.171317f});
    const auto difference = platform.transform(profile.foot)-firelaStand;
    assert(mdt::dot(difference,difference) < 1e-6f);
    assert(!tiller::operatorZone(platform,firelaStand+vehicle.up*.95f,profile.foot).blocked);
    assert(tiller::operatorZone(platform,firelaStand-vehicle.up*.7f,profile.foot).blocked);
    assert(tiller::operatorZone(platform,vehicle.transform({-1.015f,2.8f,2.12f}),profile.foot).blocked);
    auto &io = I::GetIO();
    io.DisplaySize = {1600,900};
    io.DeltaTime = 1.f/60;
    tiller::ui.fade = 1;
    const auto mouseAt = [&](unsigned i) {
      const auto &box = tiller::assets->sprites[i].hit;
      const auto w = float(tiller::assets->base.width), h = float(tiller::assets->base.height);
      const float scale = pumpPanel::fit(io.DisplaySize.x,io.DisplaySize.y,w,h);
      return ImVec2((io.DisplaySize.x+(box[0]+box[2]-w)*scale)*.5f,
                    (io.DisplaySize.y+(box[1]+box[3]-h)*scale)*.5f);
    };
    const auto frame = [&] {
      ImGui_ImplDX9_NewFrame();
      I::NewFrame();
      tiller::draw(true);
      I::EndFrame();
    };
    const auto click = [&](unsigned control) {
      const auto p = mouseAt(control);
      io.AddMousePosEvent(p.x,p.y);
      io.AddMouseButtonEvent(0,true);
      frame();
      io.AddMouseButtonEvent(0,false);
      frame();
    };
    click(tiller::speed);
    assert(tiller::ui.speedIndex == 2);
    click(tiller::firstPage + 2);
    assert(tiller::ui.pageIndex == 2);
    const auto drag = [&](ImVec2 p, float x, float y) {
      io.AddMousePosEvent(p.x,p.y);
      io.AddMouseButtonEvent(0,true);
      frame();
      const int held = tiller::ui.held;
      const float travel = tiller::ui.dragTravel;
      io.AddMousePosEvent(p.x+travel*x,p.y-travel*y);
      frame();
      io.AddMouseButtonEvent(0,false);
      frame();
      return held;
    };
    for (float zoom : {1.f,1.5f}) {
      tiller::ui = tiller::Session{};
      tiller::ui.fade = 1;
      tiller::ui.zoom = tiller::ui.zoomGoal = zoom;
      const auto center = mouseAt(tiller::firstStick);
      const ImVec2 grip{800+(center.x-800)*zoom,450+(center.y-450)*zoom};
      assert(drag(grip,.36f,.48f) == tiller::firstStick);
      const auto first = tiller::ui.axes[0];
      assert(std::abs(first.x-.36f) < .03f && std::abs(first.y-.48f) < .03f);
      assert(tiller::ui.axes[1].x == 0 && tiller::ui.axes[2].y == 0);
      const auto last = io.MousePos;
      io.AddMouseButtonEvent(0,true);
      frame();
      assert(tiller::ui.held == tiller::firstStick);
      assert(tiller::ui.axes[0].x == first.x && tiller::ui.axes[0].y == first.y);
      io.AddMousePosEvent(last.x+tiller::ui.dragTravel,last.y-tiller::ui.dragTravel);
      frame();
      io.AddMouseButtonEvent(0,false);
      frame();
      const auto saturated = tiller::ui.axes[0];
      assert(std::abs(std::hypot(saturated.x,saturated.y)-1) < .001f);
    }

    tiller::Vehicle truckA{}, truckB{};
    truckA.root = rootFrame; truckA.clump = console; truckA.generation = 1;
    truckB.root = rear; truckB.clump = stick; truckB.generation = 2;
    tiller::restorePositions(rootFrame,truckA);
    tiller::ui.fade = 1;
    assert(drag(mouseAt(8),-.36f,.44f) == 8);
    const auto retainedAxes = tiller::ui.axes[0];
    for (unsigned index : {4u,5u,6u,7u}) {
      click(index);
      assert(tiller::ui.target[index] == 1);
      assert(drag(mouseAt(index),.45f,0) == int(index));
      assert(tiller::ui.target[index] == 1);
      assert(drag(mouseAt(index),0,-.50f) == int(index));
      assert(tiller::ui.target[index] == 0);
      assert(drag(mouseAt(index),0,.30f) == int(index));
      assert(tiller::ui.target[index] == 1);
    }
    tiller::opened = rootFrame;
    tiller::close();
    tiller::restorePositions(rear,truckB);
    assert(tiller::ui.axes[0].x == 0 && tiller::ui.target[5] == 0);
    tiller::restorePositions(rootFrame,truckA);
    assert(tiller::ui.axes[0].x == retainedAxes.x && tiller::ui.axes[0].y == retainedAxes.y);
    assert(tiller::ui.target[4] == 1 && tiller::ui.target[7] == 1);
    const auto center = mouseAt(tiller::firstStick);
    tiller::ui.fade = 1;
    assert(drag(center,-retainedAxes.x,-retainedAxes.y) == tiller::firstStick);
    assert(std::hypot(tiller::ui.axes[0].x,tiller::ui.axes[0].y) < .025f);
    // A new pool generation must not inherit the old vehicle position.
    ++truckA.generation;
    tiller::restorePositions(rootFrame,truckA);
    assert(tiller::ui.axes[0].x == 0 && tiller::ui.target[4] == 0);
    tiller::ui.fade = 1;
    assert(drag(mouseAt(8),.22f,.26f) == 8);
    // Invalidate the previous click timing, then click twice on the same handle.
    for (int i = 0; i < 30; ++i)
      frame();
    click(8);
    click(8);
    assert(tiller::ui.axes[0].x == 0 && tiller::ui.axes[0].y == 0);

  }
  for (int view = 0; view < (hasTiller ? 43 : 36); ++view) {
    I::GetIO().DisplaySize = {1600,900};
    I::GetIO().DeltaTime = 1.f/60;
    ImGui_ImplDX9_NewFrame();
    lastFit = 0;
    practice = false;
    guideOpen = guideSearch = false;
    guideFade = 0;
    viewSide = -1;
    apparatusHighlight = view>=3 && view<5;
    panelBackground = view>=3;
    panelMode = view>=3;
    panelLighting = view==4 ? 1 : 0;
    const int index = view==1 || view==4 || view==14 || view==19 || view==35 ? 1 : 0;
    const auto &panel = panels[index];
    resetView(view>=3 && view<5?3.4f:1.f);
    const float fit = pumpPanel::fit(1600,900,panel.width,panel.height);
    if (view>=3 && view<5) {
      const auto target = std::find_if(panel.layers.begin(),panel.layers.end(),
          [&](const PanelLayer &part){return part.key==(index==0?"out93":"cooler150");});
      assert(target!=panel.layers.end());
      focusPart(panel,*target,fit,3.4f);
    }
    if (view>=13 && view<=14) {
      const auto target = std::find_if(panel.layers.begin(),panel.layers.end(),
          [](const PanelLayer &part) {
            return part.interactive() && part.frames.size() > 1 &&
                   (part.frames.front().originalInk || !part.frames.front().legendFaces.empty()) &&
                   (part.frames.back().originalInk || !part.frames.back().legendFaces.empty());
          });
      assert(target!=panel.layers.end());
      focusPart(panel,*target,fit,4.8f);
    }
    if (view>=23 && view<=33) {
      apparatus.state["psi30"] = 50*(view-23);
      closingVisual.clear();
    }
    if (view>=15 && view<=33) {
      const S key = view==15 || view>=23 ? "psi30" : view==19 ? "cooler150" :
                    view==22 ? "primer" : view>=20 ? "out111" : "out93";
      const auto target = std::find_if(panel.layers.begin(),panel.layers.end(),
          [&](const PanelLayer &part){return part.key==key;});
      assert(target!=panel.layers.end());
      focusPart(panel,*target,fit,view==17 ? 2.2f : 4.8f);
      if (view==18 || view==19 || view==21)
        closingVisual[target->name] = .77f;
      if (view==18)
        panelFade = .25f;
    }
    if (view>=34) {
      PanelLayer plates;
      plates.pivot = view==34 ? std::array<float,2>{1455,407} : std::array<float,2>{285,164};
      focusPart(panel,plates,fit,4.8f);
    }
    apparatusCad::zoom=zoomGoal;
    panX=panGoalX;
    panY=panGoalY;
    I::GetIO().MousePos = view>=3 && view<23 ? ImVec2(800,450) : ImVec2(-1,-1);
    I::NewFrame();
    if (view >= 36) {
      tiller::ui = tiller::Session{};
      tiller::ui.fade = 1;
      if (view == 36) {
        drawPrompt(true,.66f,true);
      } else {
        if (view >= 38) {
          tiller::ui.pageIndex = view-38;
          tiller::ui.speedIndex = 2;
          tiller::ui.pose[tiller::speed] = tiller::ui.target[tiller::speed] = 1.f;
          tiller::ui.stickPose = tiller::ui.axes = {{{-.64f,.73f},{.71f,.53f},{-.27f,-.88f}}};
          for (unsigned index : {0u,1u,4u,5u,7u})
            tiller::ui.pose[index] = tiller::ui.target[index] = 1.f;
        }
        panelBackground = 0;
        panelDimming = 0;
        tiller::draw(true);
      }
    } else if (view != 2) {
      if (view!=18) panelFade = 1.f;
      if (view>=5 && view<=9) {
        guideTab=view==5?0:view==6?1:2;
        guideDiagram=view>=7?view-7:0;
        guideCategory=-1;
        guideCard=master->at("id");
        guideFade=1;
        guideOpen=true;
      }
      if (view==6 && !trace.empty()) {
        pumpTrace={};
        const auto timestamp=GetTickCount64();
        for (unsigned i=0;i<trace.size();++i)
          samplePump(&apparatus,trace[i],timestamp-(trace.size()-i)*500);
      }
      if (view==10 || view==11) {
        panelMode=2;
        practice=true;
        practiceState=apparatus.state;
        tutorialStep=6;
        lessonPart=2;
        completedModules=31;
        focusTutorial=true;
        resetLessonStep();
        lessonFade=1.f;
        if (view==11) {
          guideOpen=true;
          guideFade=1;
          guideTab=4;
        }
      }
      if (view==12) {
        guideOpen=true;
        guideFade=1;
        guideTab=3;
      }
      paintPanel(apparatus.state, closingVisual, index, &apparatus);
    } else {
      promptFade = 1.f;
      drawPrompt(true, .66f);
    }
    I::Render();
    auto *data = I::GetDrawData();
    assert(data->TotalVtxCount > 50);
    if (view>=15 && view<=18) {
      unsigned blackVertices = 0;
      for (const auto *list : data->CmdLists)
        for (const auto &vertex : list->VtxBuffer)
          blackVertices += vertex.col == IM_COL32_BLACK;
      assert(blackVertices > 100);
    }
    assert(SUCCEEDED(device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff282f35, 1, 0)));
    assert(SUCCEEDED(device->BeginScene()));
    ImGui_ImplDX9_RenderDrawData(data);
    assert(SUCCEEDED(device->EndScene()));
    IDirect3DSurface9 *back = nullptr, *pixels = nullptr;
    assert(SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(1600,900,pp.BackBufferFormat,
        D3DPOOL_SYSTEMMEM,&pixels,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(back,pixels)));
    D3DLOCKED_RECT locked{};
    assert(SUCCEEDED(pixels->LockRect(&locked,nullptr,D3DLOCK_READONLY)));
    const char *names[] = {"left","right","hud","left-assisted","right-assisted",
      "manual","dashboard","hydraulic","governor","services","tutorial","modules","references","left-label-zoom","right-label-zoom","gauge-zoom","discharge-zoom","discharge-mid-zoom","discharge-moving","knob-rotated","driver-discharge","driver-discharge-moving","primer"};
    const S name = view<23 ? names[view] : view<=33 ? "psi-"+std::to_string(50*(view-23)) :
                   view==34 ? "plates-left" : view==35 ? "plates-right" :
                   view==36 ? "tiller-prompt" : view==37 ? "tiller-panel" : "tiller-page-"+std::to_string(view-37);
    std::ofstream file(output / (name + ".ppm"), std::ios::binary);
    file << "P6\n1600 900\n255\n";
    for (int y = 0; y < 900; ++y) {
      const auto *row = static_cast<const BYTE *>(locked.pBits) + y * locked.Pitch;
      for (int x = 0; x < 1600; ++x) {
        const char rgb[]{char(row[4*x+2]), char(row[4*x+1]), char(row[4*x])};
        file.write(rgb, 3);
      }
    }
    assert(file);
    pixels->UnlockRect();
    pixels->Release();
    back->Release();
  }
  tiller::assets.reset();
  ImGui_ImplDX9_Shutdown();
  I::DestroyContext();
  device->Release();
  dx->Release();
  DestroyWindow(host);
  puts("Firetruck Blender/DX9 assets, rotated vehicle side selection and panel/HUD readback passed");
}
