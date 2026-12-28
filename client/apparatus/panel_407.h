#pragma once
// Included inside apparatusCad, after the shared MFC state and command helpers.
#include "label_readability_407.h"
inline void opaqueLegendInk(const ImDrawList *, const ImDrawCmd *) {
  device->SetRenderState(D3DRS_ALPHATESTENABLE,TRUE);
  device->SetRenderState(D3DRS_ALPHAFUNC,D3DCMP_GREATER);
  device->SetRenderState(D3DRS_ALPHAREF,112);
  device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
}

struct PanelImage {
  IDirect3DTexture9 *texture = nullptr;
  apparatusLabels::GlyphMesh glyphs;
  std::vector<apparatusLabels::LegendFace> legendFaces;
  mutable apparatusLabels::LegendMesh legendMesh;
  mutable bool legendsBuilt = false;
  PanelImage() = default;
  PanelImage(const PanelImage &) = delete;
  PanelImage &operator=(const PanelImage &) = delete;
  PanelImage(PanelImage &&other) noexcept
      : texture(other.texture), glyphs(std::move(other.glyphs)),
        legendFaces(std::move(other.legendFaces)), legendMesh(std::move(other.legendMesh)),
        legendsBuilt(other.legendsBuilt),
        width(other.width), height(other.height), originalInk(other.originalInk) {
    other.texture = nullptr;
  }
  ~PanelImage() { reset(); }
  UINT width = 0, height = 0;
  bool originalInk = false;
  void reset() {
    if (texture)
      texture->Release();
    texture = nullptr;
  }
  bool load(const S &relative, IWICImagingFactory &factory,
            const std::array<apparatusLabels::Atlas,2> &atlases, bool interactive = false,
            bool bakedInk = false, bool staticInk = false) {
    originalInk = bakedInk;
    const auto path = std::filesystem::path(root + relative);
    IWICBitmapDecoder *decoder = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *pixels = nullptr;
    HRESULT hr = factory.CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr)) hr = frame->GetSize(&width, &height);
    if (SUCCEEDED(hr) && (!width || !height || width > 2048 || height > 2048))
      hr = E_INVALIDARG;
    if (SUCCEEDED(hr)) hr = factory.CreateFormatConverter(&pixels);
    if (SUCCEEDED(hr))
      hr = pixels->Initialize(frame, GUID_WICPixelFormat32bppBGRA,
                              WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr))
      hr = device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8,
                                 D3DPOOL_MANAGED, &texture, nullptr);
    D3DLOCKED_RECT locked{};
    if (SUCCEEDED(hr)) hr = texture->LockRect(0, &locked, nullptr, 0);
    if (SUCCEEDED(hr)) {
      hr = pixels->CopyPixels(nullptr, locked.Pitch, locked.Pitch * height,
                              static_cast<BYTE *>(locked.pBits));
      if (SUCCEEDED(hr)) apparatusLabels::restore(relative,width,height,locked,atlases,
                                                    interactive ? &glyphs : nullptr, legendFaces, originalInk, staticInk);
      texture->UnlockRect(0);
    }
    if (pixels) pixels->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (FAILED(hr)) reset();
    return texture != nullptr;
  }

  template<class Position>
  void drawLegends(ImDrawList &draw, ImFont *font, Position position) const {
    if (legendFaces.empty() || !font || !font->IsLoaded())
      return;
    if (!legendsBuilt) {
      apparatusLabels::buildLegends(legendFaces,*font,legendMesh);
      legendsBuilt = true;
    }
    if (legendMesh.empty())
      return;
    // Use the font atlas as a stencil. Covered pixels are black at full
    // strength, independent of the sprite tint and the viewport fade.
    draw.AddCallback(opaqueLegendInk,nullptr);
    draw.PushTextureID(font->ContainerAtlas->TexID);
    draw.PrimReserve(int(legendMesh.size()),int(legendMesh.size()));
    for (const auto &vertex : legendMesh)
      draw.PrimVtx(position(vertex.position),vertex.uv,IM_COL32_BLACK);
    draw.PopTextureID();
    draw.AddCallback(ImDrawCallback_ResetRenderState,nullptr);
  }
};
struct PanelTile {
  std::array<float, 4> bounds{};
  PanelImage image;
};
struct PanelLayer {
  S name, kind, key;
  std::array<float, 4> bounds{};
  std::array<float, 2> pivot{};
  std::array<float, 4> crop{};
  std::vector<PanelImage> frames;
  std::vector<std::array<float, 4>> hitRects, frameRects;
  bool interactive() const { return kind != "gauge" && kind != "indicator" && kind != "readout"; }
  bool continuous() const { return kind == "rotary" || kind == "pull" || kind == "lever"; }
  bool momentary() const {
    return key == "idle" || key == "preset" || key == "increase" || key == "decrease" ||
           key.rfind("test",0) == 0;
  }
};
struct PanelProfile {
  std::vector<PanelTile> tiles;
  float width = 0, height = 0;
  pumpPanel::Zone zone{};
  std::vector<PanelLayer> layers;
  J displays;
};
inline PanelProfile panels[2];
inline ImFont *panelMedium = nullptr, *panelSemiBold = nullptr, *panelReadout = nullptr;
inline bool panelAssets = false;
inline ULONGLONG panelRetry = 0;
inline const PanelLayer *drag = nullptr, *pressed = nullptr, *pending = nullptr;
inline float dragStart = 0, dragY = 0, dragValue = -1;
inline bool panning = false;
inline float panelFade = 0, promptFade = 0, promptProgress = 0;
inline J closingState, practiceState;
inline std::map<S, float> closingVisual;
inline int panelMode = 0, panelBackground = 0, panelDimming = 64, panelLighting = 2;
inline int savedZoom = 100, tutorialStep = 0;
inline bool practice = false, tutorialDone = false, focusTutorial = false, panelOptions = false;
inline S lessonAction;
inline bool lessonObserved = false, lessonSkipped = false;
inline float lightingBlend = 1, lessonFade = 0;
inline ULONGLONG saveZoomAt = 0, pressedUntil = 0, pendingUntil = 0;
inline float lastFit = 0;
inline float zoom = 1, zoomGoal = 1, panX = 0, panY = 0, panGoalX = 0, panGoalY = 0;

inline void savePanelSetting(const char *key, int value) {
  WritePrivateProfileStringA("Apparatus",key,std::to_string(value).c_str(),
                             (root+"config.ini").c_str());
}
inline void resetView(float level = 1) {
  zoomGoal = level;
  panGoalX = panGoalY = 0;
}
inline void beginPanel() {
  drag = pressed = pending = nullptr;
  lastFit = 0;
  panning = false;
  panX = panY = 0;
  resetView(savedZoom*.01f);
  zoom = zoomGoal;
  practice = false;
  practiceState = {};
  lessonAction.clear();
  lessonObserved = false;
  lessonFade = 0;
  panelOptions = false;
}
inline bool loadPanels() {
  if (panelAssets)
    return true;
  const auto now = GetTickCount64();
  if (now < panelRetry || !panelMedium || !panelSemiBold)
    return false;
  panelRetry = now + 5000;
  const S folder = "Resources/Apparatus/Blender407/";
  const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory *factory = nullptr;
  if (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE)
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                     IID_IWICImagingFactory, reinterpret_cast<void **>(&factory));
  try {
    if (!factory)
      throw std::runtime_error("WIC unavailable");
    std::ifstream file(root+folder+"firetruck-407.json");
    const auto config = J::parse(file);
    const auto atlases = apparatusLabels::loadAtlases(apparatusLabels::installedSource());
    for (int i = 0; i < 2; ++i) {
      const S name = i == 0 ? "left" : "right";
      const auto &data = config.at(name);
      const auto nativeInk = data.value("originalInk",std::set<S>{});
      const auto staticInk = data.value("staticInk",std::set<S>{});
      auto &panel = panels[i];
      const auto zone = data.at("zone").get<std::array<float, 4>>();
      panel.zone = {zone[0],zone[1],zone[2],zone[3]};
      const auto size = data.at("size").get<std::array<float, 2>>();
      panel.width = size[0];
      panel.height = size[1];
      if (!(panel.width > 0 && panel.height > 0))
        throw std::runtime_error("Invalid panel dimensions");
      for (const auto &entry : data.at("tiles")) {
        PanelTile tile;
        tile.bounds = entry.at("bounds");
        const S filename = entry.at("file");
        if (!tile.image.load(folder+filename, *factory, atlases, false, nativeInk.count(filename)!=0,
                             staticInk.count(filename)!=0))
          throw std::runtime_error("Missing panel tile");
        panel.tiles.push_back(std::move(tile));
      }
      if (panel.tiles.empty())
        throw std::runtime_error("Empty panel");
      panel.displays = data.at("displays");
      for (const auto &entry : data.at("layers")) {
        PanelLayer layer{entry.at("name"),entry.at("kind"),entry.at("key"),
                         entry.at("bounds"),entry.at("pivot"),{}, {}, {}, {}};
        const auto &r = layer.bounds;
        if (r[0] < 0 || r[1] < 0 || r[2] <= r[0] || r[3] <= r[1] ||
            r[2] > panel.width || r[3] > panel.height ||
            layer.name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != S::npos)
          throw std::runtime_error("Invalid panel component");
        if (entry.contains("frames")) {
          layer.crop = entry.at("crop");
          layer.hitRects = entry.at("hitRects");
          if (entry.contains("frameRects"))
            layer.frameRects = entry.at("frameRects");
          for (const S filename : entry.at("frames")) {
            PanelImage frame;
            if (!frame.load(folder+filename, *factory, atlases, layer.interactive(), nativeInk.count(filename)!=0))
              throw std::runtime_error("Missing component frame");
            layer.frames.push_back(std::move(frame));
          }
          if (layer.frames.empty() || layer.frames.size() != layer.hitRects.size() ||
              (!layer.frameRects.empty() && layer.frames.size() != layer.frameRects.size()))
            throw std::runtime_error("Invalid component animation");
        }
        panel.layers.push_back(std::move(layer));
      }
      for (const auto &entry : panel.displays) {
        const auto p = entry.at("point").get<std::array<float,2>>();
        const S key = entry.at("key");
        panel.layers.push_back({"readout_"+key,"readout",key,
          {p[0]-24,p[1]-12,p[0]+24,p[1]+12},p,{}, {}, {}, {}});
      }
    }
    panelAssets = true;
  } catch (const std::exception &) {
    for (auto &panel : panels)
      panel = {};
    diagnostic("Firetruck Blender panel resources missing or invalid");
  }
  if (factory)
    factory->Release();
  if (SUCCEEDED(apartment))
    CoUninitialize();
  return panelAssets;
}

inline int panelSide(const Instance &a, BYTE *ped, float *distance = nullptr) {
  if (!panelAssets || !ped || at<float>(ped, 0x540) <= 0 || !a.stationary ||
      !at<Matrix *>(ped, 0x14) || GetTickCount64() - a.seen > 450)
    return -1;
  const auto delta = at<Matrix *>(ped, 0x14)->position - a.world.position;
  const float x = dot(delta, a.world.right), y = dot(delta, a.world.forward),
              z = dot(delta, a.world.up);
  const int index = x < 0 ? 0 : 1;
  const float offset = pumpPanel::proximity(panels[index].zone, x, y, z);
  if (distance)
    *distance = offset;
  return offset >= 0 ? index : -1;
}
inline float frameSeconds() {
  return std::clamp(I::GetIO().DeltaTime, .001f, .1f);
}
inline ImU32 panelColor(int r, int g, int b, float alpha) {
  return IM_COL32(r, g, b, int(255 * std::clamp(alpha, 0.f, 1.f)));
}
inline void resetHold() {
  promptFade = promptProgress = 0;
}
inline void drawPrompt(bool visible, float progress, bool aerial = false, const char *action = nullptr, const char *hint = nullptr, char promptKey = 0) {
  const float dt = frameSeconds();
  promptFade = pumpPanel::approach(promptFade, visible ? 1.f : 0.f, dt, 19.f);
  promptProgress = action || progress > 0 ? progress : pumpPanel::approach(promptProgress, 0, dt, 19.f);
  if (promptFade < .01f)
    return;
  const auto screen = I::GetIO().DisplaySize;
  const float s = std::min(screen.x / 1280.f, screen.y / 720.f);
  const ImVec2 center(screen.x * .5f, screen.y * hudHeight * .01f + (1-promptFade)*8*s);
  auto *draw = I::GetForegroundDrawList();
  const float extra = action ? 30.f : 0.f;
  const auto at = [&](float x, float y) { return ImVec2(center.x+(x-extra)*s, center.y+y*s); };
  draw->AddRectFilled(at(-132,-29), at(132+2*extra,29), panelColor(13,16,20,.88f*promptFade), 11*s);
  const auto circle = at(-102,0);
  draw->AddCircle(circle, 16*s, panelColor(180,188,200,.31f*promptFade), 48, 1.7f*s);
  if (promptProgress > .004f) {
    draw->PathArcTo(circle, 16*s, -1.570796f, -1.570796f+6.283185f*promptProgress, 48);
    draw->PathStroke(panelColor(240,244,249,promptFade), 0, 2.f*s);
  }
  const char key[] = {promptKey ? promptKey : aerial ? 'E' : char(interaction), 0};
  const auto glyph = panelSemiBold->CalcTextSizeA(16*s, FLT_MAX, 0, key);
  draw->AddText(panelSemiBold, 16*s, {circle.x-glyph.x*.5f,circle.y-glyph.y*.5f},
                panelColor(249,250,252,promptFade), key);
  draw->AddText(panelSemiBold, 15*s, at(-75,-17), panelColor(249,250,252,promptFade), action ? action : aerial ? "OPERAR AEROESCALA" : "OPERAR BOMBA");
  draw->AddText(panelMedium, 12*s, at(-75,3), panelColor(196,204,215,promptFade),
                hint ? hint : aerial ? "Mant\xC3\xA9n pulsado E para interactuar." : "Mant\xC3\xA9n pulsado para interactuar");
}


inline const char *componentName(const PanelLayer &part) {
  static const std::map<S,const char *> names{
      {"rpm","Engine RPM"},{"voltage","Tensión de batería"},{"oil","Presión del aceite"},
      {"temperature","Temperatura del motor"},{"message","Centro de mensajes"},
      {"battery","Auto Charge · nivel de batería"},{"shoreline","Shoreline Inlet"},
      {"workLight","Luz de trabajo"},{"backlight","Retroiluminación"},
      {"intake","Master Intake"},{"pressure","Master Discharge"},{"engage","Acople de la bomba"},
      {"governor","Modo del gobernador"},{"idle","Ralentí"},{"preset","Régimen preestablecido"},
      {"increase","Subir consigna"},{"decrease","Bajar consigna"},{"alarmMute","Silenciar alarma"},
      {"primer","Primer"},{"tank","Tank to Pump"},{"fill","Tank Fill / recirculación"},
      {"reel","Reel Discharge"},{"auxL","Entrada auxiliar del conductor"},{"auxR","Entrada auxiliar del pasajero"},
      {"capMainL","Tapón de entrada principal izquierda"},{"capMainR","Tapón de entrada principal derecha"},
      {"capAuxL","Tapón de entrada auxiliar izquierda"},{"capAuxR","Tapón de entrada auxiliar derecha"},
      {"capOne","Tapón de descarga 1"},{"capTwo","Tapón de descarga 2"},
      {"capThree","Tapón de descarga 3"},{"capFour","Tapón de descarga 4"},
      {"out93","Crosslay 1 · agua y espuma"},{"out30","Crosslay 2 · agua y espuma"},
      {"out101","Crosslay 2½ · agua y espuma"},{"out104","Preconexión lateral del conductor"},
      {"out111","Descarga 1 · conductor"},{"out80","Descarga 2 · pasajero"},
      {"out86","Descarga 3 · conductor"},{"out83","Descarga 4 · pasajero"},
      {"testIntake","Puerto de prueba · vacío"},{"testDischarge","Puerto de prueba · presión"},
      {"testTransmission","Comprobar transmisión"},{"airShutoff","Corte de aire"},
      {"airOutlet","Entrada / salida de aire"},{"light","Iluminación del panel"},
      {"panelLight","Panel Lights"}};
  if (part.key.rfind("cooler",0)==0)
    return "Engine Cooler";
  if (part.kind == "indicator")
    return atoi(part.name.c_str()+9) < 56 ? "Water Level" : "Foam Level";
  if (part.key.rfind("psi",0)==0) {
    const auto it = names.find("out"+part.key.substr(3));
    return it == names.end() ? "Presión de salida" : it->second;
  }
  const auto it = names.find(part.key);
  return it == names.end() ? part.key.c_str() : it->second;
}
inline const char *componentFunction(const PanelLayer &p) {
  const auto &key = p.key;
  if (p.kind=="gauge") return "Indica la presión del circuito en psi.";
  if (p.kind=="indicator") return "Muestra el nivel del depósito.";
  if (key=="engage") return "Acopla la bomba al motor.";
  if (key=="tank") return "Alimenta la bomba desde el depósito.";
  if (key=="fill") return "Rellena el tanque con agua externa y recircula agua de descarga.";
  if (key=="primer") return "Acciona el cebador y genera vacío en la entrada.";
  if (key.rfind("cooler",0)==0) return "Abre un circuito de refrigeración del motor.";
  if (key=="governor") return "Cambia entre consigna de RPM y consigna de presión.";
  if (key=="increase" || key=="decrease" || key=="preset" || key=="idle")
    return "Ajusta el régimen o la presión objetivo del gobernador.";
  if (key=="auxL" || key=="auxR") return "Regula el suministro virtual por la toma auxiliar destapada.";
  if (key.rfind("capMain",0)==0) return "Habilita el suministro virtual por esta entrada.";
  if (key.rfind("capAux",0)==0) return "Habilita la toma para la válvula de entrada auxiliar.";
  if (p.kind=="cap") return "Abre físicamente la boca de descarga de este circuito.";
  if (key=="airShutoff" || key=="airOutlet") return "Aísla o purga el circuito auxiliar de aire.";
  if (key=="alarmMute") return "Silencia el aviso acústico de la bomba.";
  if (key=="panelLight" || key=="light" || key=="backlight")
    return "Conmuta la iluminación de instrumentos.";
  if (key=="workLight") return "Conmuta la luz de trabajo y su consumo eléctrico.";
  if (key=="shoreline") return "Conecta la alimentación virtual para cargar la batería.";
  if (key.rfind("test",0)==0) return "Comprueba el valor del instrumento o el estado del acople.";
  return "Regula el flujo de descarga por esta salida.";
}
inline void focusPart(const PanelProfile &panel, const PanelLayer &part, float fitScale, float level) {
  zoomGoal = level;
  panGoalX = (panel.width*.5f-part.pivot[0])*fitScale*level;
  panGoalY = (panel.height*.5f-part.pivot[1])*fitScale*level;
}
inline void panelText(ImDrawList &draw, ImFont *font, float size, ImVec2 pos,
                      ImU32 color, const S &text, bool centered = false) {
  if (centered) {
    const auto extent = font->CalcTextSizeA(size,FLT_MAX,0,text.c_str());
    pos.x -= extent.x*.5f;
    pos.y -= extent.y*.5f;
  }
  draw.AddText(font,size,pos,color,text.c_str());
}



inline void zoomPanelAt(float wheel, ImVec2 mouse, ImVec2 screen,
                        float &zoomGoal, float &panGoalX, float &panGoalY) {
  const float target = std::clamp(zoomGoal*std::pow(1.21f,wheel),1.f,6.f);
  const float ratio = target/zoomGoal;
  const float x = mouse.x-screen.x*.5f, y = mouse.y-screen.y*.5f;
  panGoalX = x+(panGoalX-x)*ratio;
  panGoalY = y+(panGoalY-y)*ratio;
  zoomGoal = target;
}

inline void easePanelView(float width, float height, float fitScale, ImVec2 screen, float dt,
                          bool panning, float zoomGoal, float &panGoalX, float &panGoalY,
                          float &zoom, float &panX, float &panY) {
  const float limitX = std::max(0.f,width*fitScale*zoomGoal*.5f+screen.x*.30f);
  const float limitY = std::max(0.f,height*fitScale*zoomGoal*.5f+screen.y*.30f);
  panGoalX = std::clamp(panGoalX,-limitX,limitX);
  panGoalY = std::clamp(panGoalY,-limitY,limitY);
  zoom = pumpPanel::approach(zoom,zoomGoal,dt,21);
  const float panRate = panning ? 32.f : 20.f;
  panX = pumpPanel::approach(panX,panGoalX,dt,panRate);
  panY = pumpPanel::approach(panY,panGoalY,dt,panRate);
}

#include "pump_guide.h"

inline void paintPanel(const J &state, std::map<S, float> &visual, int index, Instance *owner) {
  const auto &panel = panels[index];
  const auto &io = I::GetIO();
  const auto screen = io.DisplaySize;
  const auto mouse = io.MousePos;
  const float dt = frameSeconds();
  const auto now = GetTickCount64();
  panelFade = pumpPanel::approach(panelFade,owner?1.f:0.f,dt,owner?23.f:17.f);
  if (panelFade < .01f && !owner) {
    panelFade = 0;
    return;
  }
  auto *draw = I::GetForegroundDrawList();
  const float fitScale = pumpPanel::fit(screen.x,screen.y,panel.width,panel.height);
  if (lastFit>0 && fitScale!=lastFit) {
    const float ratio = fitScale/lastFit;
    panX *= ratio;
    panY *= ratio;
    panGoalX *= ratio;
    panGoalY *= ratio;
  }
  lastFit = fitScale;
  const float ui = std::clamp(screen.y/900.f,.75f,1.4f);
  const float top = 12*ui, buttonHeight = 32*ui;
  const bool mouseOnUi = guideOpen || guideFade>.12f || mouse.y < top+buttonHeight+5*ui ||
    (panelOptions && mouse.x < 268*ui && mouse.y < 272*ui) ||
    (practice && mouse.y > screen.y-186*ui);
  if (owner && saveZoomAt && now >= saveZoomAt) {
    savePanelSetting("Zoom", savedZoom);
    saveZoomAt = 0;
  }
  auto rememberZoom = [&] {
    savedZoom = int(std::lround(zoomGoal*100));
    saveZoomAt = now+400;
  };
  if (owner && !drag && !mouseOnUi && io.MouseWheel != 0) {
    zoomPanelAt(io.MouseWheel,mouse,screen,zoomGoal,panGoalX,panGoalY);
    rememberZoom();
  }
  if (owner && !drag && !mouseOnUi && I::IsMouseClicked(ImGuiMouseButton_Middle))
    panning = true;
  if (panning) {
    panning = owner && I::IsMouseDown(ImGuiMouseButton_Middle);
    if (panning) {
      panGoalX += io.MouseDelta.x;
      panGoalY += io.MouseDelta.y;
    }
  }
  if (owner) samplePump(owner,state,now);
  const J *instruction = practice ? activeLesson() : nullptr;
  const PanelLayer *lesson = nullptr;
  if (instruction) {
    const S key = instruction->at("key");
    for (const auto &part : panel.layers)
      if (part.key==key || (!part.interactive() && key=="water" && part.name=="pump_ind_49") ||
          (!part.interactive() && key=="foam" && part.name=="pump_ind_56")) {
        lesson = &part;
        break;
      }
    if (focusTutorial && lesson) {
      focusPart(panel,*lesson,fitScale,2.45f);
      const float footprint = panel.height*fitScale*zoomGoal;
      panGoalY -= std::min(footprint*.08f,60.f*ui);
      focusTutorial = false;
    }
  }
  easePanelView(panel.width,panel.height,fitScale,screen,dt,panning,zoomGoal,panGoalX,panGoalY,zoom,panX,panY);
  const float scale = fitScale*zoom;
  const ImVec2 offset{(screen.x-panel.width*scale)*.5f+panX,
                     (screen.y-panel.height*scale)*.5f+panY+(1-panelFade)*12};
  auto point = [&](ImVec2 q) { return ImVec2(offset.x+q.x*scale,offset.y+q.y*scale); };

  const auto &control = state.at("controls");
  const bool night = panelLighting == 1 || (panelLighting == 2 && hookReady && darkCab());
  const bool lamps = val(control,"panelLight")>.5f || val(control,"light")>.5f;
  const float lighting = night ? (val(control,"workLight")>.5f ? .84f :
    lamps || val(control,"backlight")>.5f ? .68f : .51f) : 1.f;
  draw->AddRectFilled({0,0},screen,panelBackground ? panelColor(0,0,0,panelFade) :
                       panelColor(7,10,13,panelDimming*.01f*panelFade));
  lightingBlend = pumpPanel::approach(lightingBlend,lighting,dt,10.f);
  const int shade = static_cast<int>(255*lightingBlend);
  const auto tint = panelColor(shade,shade,shade,panelFade);
  for (const auto &tile : panel.tiles) {
    const auto &b = tile.bounds;
    draw->AddImage((ImTextureID)(intptr_t)tile.image.texture, point({b[0],b[1]}),
                   point({b[2],b[3]}), {0,0}, {1,1}, tint);
    if (!tile.image.legendFaces.empty()) {
      draw->PushClipRect(point({b[0],b[1]}),point({b[2],b[3]}),true);
      tile.image.drawLegends(*draw,panelReadout,[&](ImVec2 q) {
        return point({b[0]+q.x*(b[2]-b[0])/tile.image.width,
                      b[1]+q.y*(b[3]-b[1])/tile.image.height});
      });
      draw->PopClipRect();
    }
  }
  const PanelLayer *hit = nullptr;
  std::array<ImVec2,4> hitQuad{};
  for (const auto &layer : panel.layers) {
    auto r = layer.bounds;
    const ImVec2 p{layer.pivot[0],layer.pivot[1]};
    const bool gauge = layer.kind=="gauge", cap = layer.kind=="cap";
    const bool indicator = layer.kind=="indicator";
    float target = gauge ? val(state,layer.key) : val(control,layer.key);
    if (indicator) {
      const int number = atoi(layer.name.c_str()+9);
      target = tankLed(state,number>=56 ? number-51 : number-49,now) ? 1.f : 0.f;
    }
    if (&layer==drag && dragValue>=0) target = dragValue;
    if (&layer==pressed && !cap && now<pressedUntil) target = 1;
    auto &v = visual.try_emplace(layer.name,target).first->second;
    v = pumpPanel::approach(v,target,dt,indicator?22.f:gauge?14.f:24.f);
    const float angle = gauge ? pumpPanel::gaugeAngle(layer.key,v) : 0;
    const float cs = std::cos(angle), sn = std::sin(angle);
    auto moved = [&](ImVec2 q) {
      return point({p.x+(q.x-p.x)*cs-(q.y-p.y)*sn,
                    p.y+(q.x-p.x)*sn+(q.y-p.y)*cs});
    };
    if (!layer.frames.empty()) {
      const float phase = std::clamp(v,0.f,1.f);
      const float sample = phase*(layer.frames.size()-1);
      const auto frame = static_cast<std::size_t>(std::lround(sample));
      const auto lower = static_cast<std::size_t>(sample);
      const auto upper = std::min(lower+1,layer.frames.size()-1);
      const float fraction = sample-lower;
      float dx = 0, dy = 0;
      if (cap || layer.kind=="pull" || layer.kind=="lever") {
        auto interpolated = layer.hitRects[lower];
        for (unsigned i=0; i<4; ++i)
          interpolated[i] += (layer.hitRects[upper][i]-interpolated[i])*fraction;
        const auto &captured = layer.hitRects[frame];
        dx = .5f*(interpolated[0]+interpolated[2]-captured[0]-captured[2]);
        dy = .5f*(interpolated[1]+interpolated[3]-captured[1]-captured[3]);
        if (cap && phase>.02f)
          r = interpolated;
      }
      const float correction = layer.kind=="rotary" && layer.frames.size()>1 ?
        -4.2f*(phase-float(frame)/(layer.frames.size()-1)) : 0;
      const float cc = std::cos(correction), sc = std::sin(correction);
      const auto calibration = gauge ? pumpPanel::gaugeCalibration(layer.key) :
                                    pumpPanel::GaugeCalibration{};
      auto spritePoint = [&](float x,float y) {
        const ImVec2 q{p.x+(x-p.x)*cc-(y-p.y)*sc+dx,
                      p.y+(x-p.x)*sc+(y-p.y)*cc+dy};
        if (gauge)
          return point({p.x+calibration.pivotX+(q.x-p.x)*cs-(q.y-p.y)*sn,
                        p.y+calibration.pivotY+(q.x-p.x)*sn+(q.y-p.y)*cs});
        return moved(q);
      };
      auto drawFrame = [&](std::size_t pose, ImU32 color) {
        const auto &f = layer.frameRects.empty() ? layer.crop : layer.frameRects[pose];
        const auto &image = layer.frames[pose];
        draw->AddImageQuad((ImTextureID)(intptr_t)image.texture,
          spritePoint(f[0],f[1]),spritePoint(f[2],f[1]),spritePoint(f[2],f[3]),spritePoint(f[0],f[3]),
          {0,0},{1,0},{1,1},{0,1},color);
        image.drawLegends(*draw,panelReadout,[&](ImVec2 q) {
          return spritePoint(f[0]+q.x*(f[2]-f[0])/image.width,
                             f[1]+q.y*(f[3]-f[1])/image.height);
        });
        if (image.glyphs.empty())
          return;
        const auto white = I::GetIO().Fonts->TexUvWhitePixel;
        draw->PushTextureID(I::GetIO().Fonts->TexID);
        draw->PrimReserve(int(image.glyphs.size()*3),int(image.glyphs.size()*3));
        for (const auto &triangle : image.glyphs)
          for (const auto &vertex : triangle) {
            const float x = f[0]+vertex.position.x*(f[2]-f[0])/image.width;
            const float y = f[1]+vertex.position.y*(f[3]-f[1])/image.height;
            draw->PrimVtx(spritePoint(x,y),white,
                          IM_COL32_BLACK);
          }
        draw->PopTextureID();
      };
      if (indicator && layer.frames.size() == 2) {
        drawFrame(0,tint);
        if (phase > .005f)
          drawFrame(1,panelColor(shade,shade,shade,phase*panelFade));
      } else {
        drawFrame(frame,tint);
      }
    }
    const std::array<ImVec2,4> quad{moved({r[0],r[1]}),moved({r[2],r[1]}),
                                   moved({r[2],r[3]}),moved({r[0],r[3]})};
    if (owner && ((apparatusHighlight && layer.interactive()) || lesson == &layer || (guideFocus==&layer && now<guideFocusUntil)))
      draw->AddPolyline(quad.data(),4,panelColor(lesson==&layer?255:78,
        lesson==&layer?183:212,lesson==&layer?75:247, .82f*panelFade),ImDrawFlags_Closed,
        lesson==&layer?2.8f:1.35f);
    const float mx = (mouse.x-offset.x)/scale-p.x;
    const float my = (mouse.y-offset.y)/scale-p.y;
    const float x = p.x+mx*cs+my*sn, y = p.y-mx*sn+my*cs;
    if (owner && !mouseOnUi && x>=r[0] && x<r[2] && y>=r[1] && y<r[3]) {
      hit = &layer;
      hitQuad = quad;
    }
  }

  for (const auto &display : panel.displays) {
    const S key = display.at("key");
    if (key=="battery") continue;
    const auto p = display.at("point").get<std::array<float,2>>();
    const auto visualKey = "display:"+key;
    const float target = val(state,key=="message"?"flow":key);
    auto &reading = visual.try_emplace(visualKey,target).first->second;
    reading = pumpPanel::approach(reading,target,dt,12.f);
    S text = std::to_string(int(std::lround(reading)));
    if (key=="voltage")
      text = std::to_string(int(reading))+"."+std::to_string(int(std::lround(reading*10))%10);
    if (key=="message") {
      text += " L/s";
      const bool alarm = state.value("dry",false)||state.value("hot",false)||
                         state.value("high",false)||state.value("low",false);
      if (alarm && (now/500)%2==0)
        text = state.value("dry",false)?"DRY":state.value("hot",false)?"HOT":
               state.value("high",false)?"HIGH":"LOW";
    }
    if (key=="message" && val(control,"testIntake")>.5f) text = std::to_string(int(val(state,"intake")))+" PSI";
    if (key=="message" && val(control,"testDischarge")>.5f) text = std::to_string(int(val(state,"pressure")))+" PSI";
    if (key=="message" && val(control,"testTransmission")>.5f)
      text = val(control,"engage")>.5f ? "PUMP" : "IDLE";
    const float size = (key=="message"?11.f:17.f)*scale;
    panelText(*draw,panelReadout?panelReadout:panelSemiBold,size,point({p[0],p[1]}),
              panelColor(255,144,80,panelFade),text,true);
  }
  if (index==0) {
    const float charge = val(state,"battery");
    auto &chargeLight = visual.try_emplace("battery",charge).first->second;
    chargeLight = pumpPanel::approach(chargeLight,charge,dt,10.f);
    for (int segment=0; segment<5; ++segment) {
      const float y = 391.f-segment*6.9f;
      const bool lit = chargeLight>=segment*.2f;
      draw->AddRectFilled(point({1450.f,y}),point({1463.f,y+4.5f}),
                          lit ? panelColor(253,59+35*segment,35,panelFade) :
                                panelColor(75,17,16,panelFade),scale);
    }
    const bool engaged = val(control,"engage")>.5f;
    const bool ready = engaged && !state.value("dry",false);
    const std::array<bool,3> lights{{engaged,ready,ready && val(state,"rpm")>=590}};
    for (int i=0; i<3; ++i)
      if (lights[i])
        draw->AddCircleFilled(point({962.f,220.f+9.6f*i}),2.7f*scale,
                              panelColor(143,247,102,panelFade),18);
  }
  if (!owner)
    return;
  const bool leftClick = I::IsMouseClicked(ImGuiMouseButton_Left);
  auto button = [&](const S &text,ImVec2 p,float width,bool selected = false) {
    const ImVec2 end{p.x+width*ui,p.y+buttonHeight};
    const bool over = mouse.x>=p.x && mouse.x<end.x && mouse.y>=p.y && mouse.y<end.y;
    draw->AddRectFilled(p,end,selected?panelColor(15,96,118,.96f*panelFade):
                       panelColor(18,26,33,(over?.98f:.91f)*panelFade),6*ui);
    panelText(*draw,panelSemiBold,13*ui,{(p.x+end.x)*.5f,(p.y+end.y)*.5f},
              panelColor(240,245,248,panelFade),text,true);
    return over && leftClick && !drag && !panning;
  };
  guideFade = pumpPanel::approach(guideFade,guideOpen?1.f:0.f,dt,21.f);
  auto changeMode = [&](int value) {
    if (panelMode==value && (value!=2 || practice) && !guideOpen) return;
    guideOpen = guideSearch = false;
    pressed = pending = drag = nullptr;
    if (value==2 && !loadPumpGuide()) return;
    const bool wasPractice = practice;
    panelMode = value;
    savePanelSetting("Mode",value);
    if (value==2 && !wasPractice) {
      viewSide = -1;
      startPumpModule(*owner,tutorialStep);
    } else if (wasPractice && value!=2) {
      send(*owner,"practiceEnd");
      practice = false;
      practiceState = {};
      practiceRequest.clear();
      viewSide = -1;
      owner->claimSide = side;
      owner->claimedAt = now;
      owner->claim = send(*owner,"claim");
    }
    visual.clear();
  };
  const S title = index==0?"Bomba · lado izquierdo":"Bomba · lado derecho";
  panelText(*draw,panelSemiBold,14*ui,{screen.x-178*ui,top+7*ui},
            panelColor(228,235,240,panelFade),title);
  if (!guideOpen) {
    if (button("Operación",{12*ui,top},85,panelMode==0)) {viewSide=-1;changeMode(0);}
    if (button("Asistido",{104*ui,top},76,panelMode==1)) changeMode(1);
    if (button("Guía de la bomba",{187*ui,top},137)) openPumpGuide(0);
    if (button("Tutorial",{331*ui,top},76,panelMode==2)) changeMode(2);
    if (button("Vista",{414*ui,top},57)) {
      if (practice) focusTutorial = true;
      else {viewSide=-1;resetView();rememberZoom();}
    }
    if (button("Opciones",{478*ui,top},77,panelOptions)) panelOptions = !panelOptions;
  }
  if (guideOpen || guideFade>.025f) {
    if (pressed && pressed->momentary() && now>=pressedUntil) {
      if (practice || !owner->lease.empty())
        send(*owner,practice?"practiceInput":"input",{{"key",pressed->key},{"value",0}});
      pressed=nullptr;
    }
    drawPumpGuide(*draw,state,now,*owner);
    return;
  }
  if (panelOptions) {
    const ImVec2 a{12*ui,top+buttonHeight+7*ui}, b{263*ui,a.y+207*ui};
    draw->AddRectFilled(a,b,panelColor(13,20,26,.96f*panelFade),8*ui);
    auto setting = [&](const S &label,int row) {
      return button(label,{a.x+8*ui,a.y+(8+38*row)*ui},235);
    };
    if (setting(panelBackground?"Fondo negro":"Fondo del juego",0)) {
      panelBackground = !panelBackground;
      savePanelSetting("Background",panelBackground);
    }
    if (setting("Oscurecimiento "+std::to_string(panelDimming)+" %",1)) {
      panelDimming = panelDimming>=90 ? 30 : std::min(90,panelDimming+15);
      savePanelSetting("Dimming",panelDimming);
    }
    const char *modes[]{"Iluminación diurna","Iluminación nocturna","Iluminación automática"};
    if (setting(modes[panelLighting],2)) {
      panelLighting = (panelLighting+1)%3;
      savePanelSetting("Lighting",panelLighting);
    }
    if (setting(apparatusHighlight?"Resaltado activo":"Resaltado desactivado",3)) {
      apparatusHighlight = !apparatusHighlight;
      WritePrivateProfileStringA("Apparatus","Highlight",apparatusHighlight?"true":"false",
                                 (root+"config.ini").c_str());
    }
    if (setting("Volumen "+std::to_string(mechanical)+" %",4)) {
      mechanical = mechanical>=100 ? 0 : std::min(100,mechanical+20);
      savePanelSetting("Mechanical",mechanical);
    }
  }
  if (practice && instruction) {
    const auto &module = pumpTraining[tutorialStep];
    const auto stepCount = int(module.at("steps").size());
    const float y = screen.y-180*ui;
    const bool observed = instruction->at("value").is_null()?lessonExamined:lessonObserved;
    if (observed && lessonChecks(*instruction,state)) tutorialDone = true;
    lessonFade = pumpPanel::approach(lessonFade,1.f,dt,19.f);
    GuideCanvas g{*draw,12*ui,y,ui,panelFade};
    const float available=screen.x/ui-24;
    const auto white=g.ink(239,246,251), pale=g.ink(166,189,204), mint=g.ink(112,226,206);
    g.box(0,0,available,167,g.ink(13,24,36,.98f),10);
    g.text(15,9,12,"FORMACIÓN DE LA SIMULACIÓN  ·  MÓDULO "+
      std::to_string(tutorialStep+1)+"/13  ·  PASO "+std::to_string(lessonPart+1)+"/"+std::to_string(stepCount),mint,true);
    g.text(15,28,20,module.at("title"),white,true);
    const float artWidth=available>720?126.f:0.f;
    if (artWidth>0 && lesson)
      if (const auto *card=cardBy(lesson->name)) guideComponentArt(g,*card,available-138,31,122,112,state);
    g.text(15,57,13,module.at("intro"),pale,false,available-artWidth-36);
    const S task=instruction->at("task"), result=instruction->at("result");
    if (!practiceRequest.empty() && now-practiceRequestedAt>2500) practiceRequest.clear();
    const S text=!practiceRequest.empty()?"Preparando una nueva sesión de práctica…":practiceState.empty()?"Sesión sin respuesta. Pulsa Repetir para volver a solicitarla.":
      tutorialDone?result:observed?"Acción confirmada. Esperando la respuesta de la simulación…":task;
    g.text(15,83,14,text,tutorialDone?mint:g.ink(233,244,252,lessonFade),true,available-artWidth-36);
    g.box(13,115,(available-26)*float(lessonPart+(tutorialDone?1:0))/stepCount,3,mint,2);
    auto advance = [&](bool skip) {
      lessonSkipped = lessonSkipped || skip;
      if (lessonPart+1<stepCount) {++lessonPart;resetLessonStep();return;}
      if (!lessonSkipped) {
        completedModules |= 1u<<tutorialStep;
        savePanelSetting("TrainingComplete",completedModules);
      }
      if (tutorialStep+1<int(pumpTraining.size())) startPumpModule(*owner,tutorialStep+1);
      else openPumpGuide(4);
    };
    if (g.button(14,126,75,30,"Anterior")) {
      if (lessonPart>0) {--lessonPart;resetLessonStep();}
      else if (tutorialStep>0) startPumpModule(*owner,tutorialStep-1);
    }
    if (g.button(96,126,82,30,"Siguiente",tutorialDone) && tutorialDone && practiceRequest.empty()) {advance(false);return;}
    if (g.button(185,126,69,30,"Omitir") && practiceRequest.empty()) {advance(true);return;}
    if (g.button(261,126,74,30,"Repetir")) {startPumpModule(*owner,tutorialStep);return;}
    if (g.button(342,126,79,30,"Módulos")) openPumpGuide(4);
    if (g.button(428,126,80,30,"Esquema")) {
      for (int i=0;i<int(pumpDiagrams.size());++i)
        if (pumpDiagrams[i].at("id")==module.at("diagram")) guideDiagram=i;
      openPumpGuide(2);
    }
    if (g.button(515,126,75,30,"Abandonar")) {changeMode(1);return;}
    if (!practiceState.empty() && instruction->at("value").is_null() && hit==lesson && leftClick) lessonExamined=true;
  } else {
    const S hint = owner->lease.empty() ? "Esperando el control compartido de MFC" :
      (viewSide>=0 && viewSide!=side) ? "Vista de consulta · pulsa Vista para regresar a tu lado" :
      "RUEDA · ZOOM     BOTÓN CENTRAL · MOVER     DOBLE CLIC · ENFOCAR     ESC · CERRAR";
    panelText(*draw,panelMedium,12*ui,{screen.x*.5f,screen.y-18*ui},panelColor(231,237,243,panelFade),hint,true);
  }
  if (hit && !drag && !panning && (hit->interactive() || panelMode==1 || practice)) {
    draw->AddPolyline(hitQuad.data(),4,panelColor(234,244,253,.76f*panelFade),ImDrawFlags_Closed,1.2f);
    if (panelMode==1 || practice) {
      const float w = 365*ui, h = 105*ui;
      const ImVec2 a{std::clamp(mouse.x+16*ui,5.f,std::max(5.f,screen.x-w-5)),
                     std::clamp(mouse.y+17*ui,47*ui,std::max(47*ui,screen.y-h-126*ui))};
      draw->AddRectFilled(a,{a.x+w,a.y+h},panelColor(14,22,29,.98f),8*ui);
      const int percent = int(std::lround(val(control,hit->key)*100));
      S details = hit->kind=="gauge" ? std::to_string(int(val(state,hit->key)))+" psi" :
                   hit->kind=="indicator" ? std::to_string(int(val(state,
                     atoi(hit->name.c_str()+9)<56?"water":"foam")))+" L" :
                   hit->kind=="cap" ? (percent?"Retirado · clic para colocar":"Colocado · clic para retirar") :
                   hit->continuous() ? std::to_string(percent)+" % · arrastra arriba o abajo" :
                   hit->momentary() ? "Pulsa para accionar" : (percent?"Activo · clic para desactivar":"Inactivo · clic para activar");
      if (hit->kind=="readout") {
        const auto &k = hit->key;
        const float reading = val(state,k=="message"?"flow":k);
        const S unit = k=="voltage"?" V":k=="oil"?" psi":k=="temperature"?" °C":k=="rpm"?" RPM":" L/s";
        details = (k=="voltage"?std::to_string(reading).substr(0,4):
                   std::to_string(int(std::lround(reading))))+unit;
        if (k=="battery") details = std::to_string(int(std::lround(reading*100)))+" %";
      } else if (hit->key=="airOutlet" || hit->key=="airShutoff") {
        details += " · "+std::to_string(int(val(state,"air")))+" psi";
      }
      panelText(*draw,panelSemiBold,14*ui,{a.x+12*ui,a.y+9*ui},panelColor(245,249,252,1),componentName(*hit));
      const S description = componentFunction(*hit);
      draw->AddText(panelMedium,12*ui,{a.x+12*ui,a.y+32*ui},panelColor(205,217,226,1),
                    description.c_str(),nullptr,w-24*ui);
      if (const auto *card=cardBy(hit->name)) {
        const S action = hit->continuous()?"Arrastra para ajustar":hit->interactive()?"Clic para accionar":"Instrumento de lectura";
        details=guideValue(*card,state,now)+" · "+action;
        panelText(*draw,panelMedium,12*ui,{a.x+12*ui,a.y+85*ui},panelColor(152,184,204,1),"Clic derecho · ficha técnica");
        if (I::IsMouseClicked(ImGuiMouseButton_Right)) openPumpGuide(0,hit->name);
      }
      panelText(*draw,panelMedium,12*ui,{a.x+12*ui,a.y+66*ui},panelColor(148,226,243,1),details);
    }
  }
  if (guideOpen) return;
  const bool operable = practice ? !practiceState.empty() && practiceRequest.empty() :
    !owner->lease.empty() && (viewSide<0 || viewSide==side);
  auto input = [&](const PanelLayer &layer,float value) {
    if (!operable) return;
    const S request = send(*owner,practice?"practiceInput":"input",{{"key",layer.key},{"value",value}});
    if (lesson==&layer && instruction && !instruction->at("value").is_null()) {
      const float target=instruction->at("value");
      if (target<.01f?value<.02f:value>=target-.015f)
        lessonAction=request;
    }
  };
  if (pressed && pressed->momentary() && now>=pressedUntil) {
    input(*pressed,0);
    pressed = nullptr;
  }
  auto actuate = [&](const PanelLayer &layer) {
    const float current = val(control,layer.key);
    if (pressed && pressed->momentary()) input(*pressed,0);
    pressed = &layer;
    pressedUntil = now+175;
    portable::apparatusClick = layer.kind=="cap"?4:layer.key=="engage"?(current>.5f?6:5):1;
    input(layer,layer.momentary() || current<.5f?1.f:0.f);
  };
  if (!mouseOnUi && hit && !drag && !panning && I::IsMouseDoubleClicked(0)) {
    pending = nullptr;
    focusPart(panel,*hit,fitScale,zoomGoal>=4?2.4f:4.3f);
    rememberZoom();
  } else if (operable && !mouseOnUi && hit && hit->interactive() && !panning && leftClick) {
    const float current = val(control,hit->key);
    if (hit->continuous()) {
      portable::apparatusClick = hit->kind=="rotary"?2:3;
      drag = hit;
      dragStart = current;
      dragY = mouse.y;
      dragValue = -1;
      lastInput = 0;
    } else {
      if (pending) actuate(*pending);
      pending = hit;
      pendingUntil = now+static_cast<ULONGLONG>(io.MouseDoubleClickTime*1000);
    }
  }
  if (pending && now>=pendingUntil) {
    actuate(*pending);
    pending = nullptr;
  }
  if (drag) {
    const bool down = I::IsMouseDown(0);
    const float factor = (drag->kind=="rotary"?knobSensitivity:valveSensitivity)*sensitivity*.0001f;
    const float value = std::clamp(dragStart+factor*(dragY-mouse.y)/(145*scale),0.f,1.f);
    if ((!down || now-lastInput>=125) &&
        std::abs(value-(dragValue>=0?dragValue:dragStart))>.003f) {
      input(*drag,value);
      dragValue = value;
      lastInput = now;
    }
    if (!down) drag = nullptr;
  }
}
inline void drawPanel(Instance &a, int index) {
  const auto &state = practice && practiceState.contains("controls") ? practiceState : a.state;
  // Changing modes in paintPanel can discard the practice state.
  closingState = state;
  if (practice && focusTutorial && !guideOpen) {
    if (const auto *lesson=activeLesson())
      if (const auto *card=cardBy(lesson->at("key"),true))
        viewSide=guideLocation(*card).first;
  }
  paintPanel(closingState,closingVisual,viewSide>=0?viewSide:index,&a);
}
inline void drawPanelPreviewFade() {
  if (side>=0 && closingState.contains("controls"))
    paintPanel(closingState,closingVisual,viewSide>=0?viewSide:side,nullptr);
}
