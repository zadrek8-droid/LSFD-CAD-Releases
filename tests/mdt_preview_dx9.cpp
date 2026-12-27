#include "../client/main.cpp"
#include <cassert>

int main() {
  root="client/";
  const auto h=CreateWindowA("STATIC","LSFD MDT offline preview",WS_POPUP,0,0,512,512,
      nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
  assert(h);
  const auto dx=Direct3DCreate9(D3D_SDK_VERSION);
  assert(dx);
  D3DPRESENT_PARAMETERS p{};
  p.Windowed=TRUE;
  p.SwapEffect=D3DSWAPEFFECT_DISCARD;
  p.hDeviceWindow=h;
  assert(SUCCEEDED(dx->CreateDevice(0,D3DDEVTYPE_HAL,h,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&p,&device)));
  const auto createScreen=[] {
    assert(!mdt::displayReady());
    assert(SUCCEEDED(device->CreateRenderTarget(512,512,D3DFMT_A8R8G8B8,
        D3DMULTISAMPLE_NONE,0,FALSE,&mdt::target,nullptr)));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(512,512,D3DFMT_A8R8G8B8,
        D3DPOOL_SYSTEMMEM,&mdt::readback,nullptr)));
    mdt::context=I::CreateContext();
    mdt::ContextScope scope;
    mdt::terminalStyle();
    assert(ImGui_ImplDX9_Init(device));
    assert(mdt::displayReady());
  };
  createScreen();
  {
    mdt::assignedUnit="E11";
    mdt::page=mdt::Inc;
    online=ready=true;
    st["units"]["E11"]={{"incident","fixture"},{"status","DSP"}};
    st["statuses"]["DSP"]=J::array({"Dispatched"});
    st["calls"]["fixture"]={{"id","fixture"},{"display","INC#000081"},{"area","MARKET"},
      {"type","STRUCTURE FIRE"},{"address","Market Street"},{"cross","Vinewood Boulevard"},
      {"state","DISPATCHED"},{"units",J::array({"E11","T11","RA811"})},
      {"dispatch",1766634120000LL},{"notes","Access via rear alley."},
      {"messages",J::array({{{"kind","update"},{"text","REPORT OF SMOKE FROM COMMERCIAL BUILDING / SECOND FLOOR"}}})}};
    mdt::Matrix matrix{{1,0,0},0,{0,1,0},0,{0,0,1},0,{0,0,0},0};
    for (const char *filename:{"preview-day","preview-night","preview-off"}) {
      if (std::string(filename)=="preview-night") {
        // Simulate resource loss and exercise a real DX9 reset at a new size.
        mdt::releaseDisplay();
        assert(!mdt::displayReady() && !mdt::uploadDisplay(nullptr,1.f));
        p.BackBufferWidth=800;
        p.BackBufferHeight=600;
        assert(SUCCEEDED(device->Reset(&p)));
        createScreen();
      }
      mdt::ContextScope scope;
      mdt::powered=std::string(filename)!="preview-off";
      const float level=std::string(filename)=="preview-day" ? .90f : mdt::powered ? .59f : 0.f;
      I::GetIO().DisplaySize={640,480};
      I::GetIO().DeltaTime=1.f/60;
      ImGui_ImplDX9_NewFrame();
      I::NewFrame();
      mdt::drawUi(matrix);
      I::Render();
      assert(SUCCEEDED(device->BeginScene()));
      assert(mdt::uploadDisplay(I::GetDrawData(),level));
      assert(SUCCEEDED(device->EndScene()));
      assert(SUCCEEDED(device->GetRenderTargetData(mdt::target,mdt::readback)));
      D3DLOCKED_RECT r{};
      assert(SUCCEEDED(mdt::readback->LockRect(&r,nullptr,D3DLOCK_READONLY)));
      std::ofstream file(std::string("build/")+filename+".ppm",std::ios::binary);
      file << "P6\n512 512\n255\n";
      for(int y=0;y<512;++y) {
        const auto *pixels=static_cast<const unsigned char *>(r.pBits)+y*r.Pitch;
        for(int x=0;x<512;++x) {
          const char rgb[]={char(pixels[4*x+2]),char(pixels[4*x+1]),char(pixels[4*x])};
          if (!mdt::powered) assert(!rgb[0] && !rgb[1] && !rgb[2]);
          file.write(rgb,3);
        }
      }
      mdt::readback->UnlockRect();
    }
  }
  mdt::releaseDisplay();
  puts("MDT DX9 render, readback, power-off and resolution reset passed");
  device->Release();
  dx->Release();
  DestroyWindow(h);
}
