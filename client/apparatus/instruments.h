#pragma once
// One transient texture for the operator. Always restore the vehicle material
// after rendering.
inline Texture *instrumentTexture = nullptr;
inline ULONGLONG instrumentUpdate = 0;
inline std::vector<unsigned> gaugePixels;
inline void freeInstrument() {
  if (instrumentTexture)
    reinterpret_cast<int(__cdecl *)(Texture *)>(0x7F3820)(instrumentTexture);
  instrumentTexture = nullptr;
  instrumentUpdate = 0;
}
inline void drawInstrument(Instance &a) {
  if (GetTickCount64() < instrumentUpdate || !a.state.contains("controls"))
    return;
  instrumentUpdate = GetTickCount64() + 250;
  const int size = a.truck ? 256 : 1024;
  if (!a.truck && gaugePixels.empty()) {
    std::ifstream file(root + "Resources/Apparatus/gauges.bgra",
                       std::ios::binary);
    gaugePixels.resize(size * size);
    if (!file.read(reinterpret_cast<char *>(gaugePixels.data()),
                   size * size * 4)) {
      gaugePixels.clear();
      instrumentUpdate = GetTickCount64() + 10000;
      return;
    }
  }
  if (!instrumentTexture) {
    auto r = reinterpret_cast<Raster *(__cdecl *)(int, int, int, int)>(
        0x7FB230)(size, size, 32, 0x504);
    if (!r)
      return;
    instrumentTexture =
        reinterpret_cast<Texture *(__cdecl *)(Raster *)>(0x7F37C0)(r);
    if (!instrumentTexture) {
      reinterpret_cast<int(__cdecl *)(Raster *)>(0x7FB020)(r);
      return;
    }
    instrumentTexture->filter = 0x3302;
  }
  BITMAPINFO info{};
  auto &h = info.bmiHeader;
  h.biSize = sizeof(h);
  h.biWidth = size;
  h.biHeight = -size;
  h.biPlanes = 1;
  h.biBitCount = 32;
  void *data = nullptr;
  HDC dc = CreateCompatibleDC(nullptr);
  if (!dc)
    return;
  auto bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &data, nullptr, 0);
  if (!bmp) {
    DeleteDC(dc);
    return;
  }
  auto old = SelectObject(dc, bmp);
  if (a.truck)
    std::fill_n(static_cast<unsigned *>(data), size * size, 0xff182230u);
  else
    memcpy(data, gaugePixels.data(), size * size * 4);
  auto font =
      CreateFontA(a.truck ? -26 : -18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                  ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                  ANTIALIASED_QUALITY, FIXED_PITCH, "Consolas");
  auto saved = SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, a.truck ? RGB(168, 223, 255) : RGB(252, 104, 52));
  auto print = [&](int x, int y, const S &s) {
    TextOutA(dc, x, y, s.c_str(), int(s.size()));
  };
  if (a.truck) {
    auto &pos = a.state["position"];
    print(13, 14, "LSFD  AERIAL");
    print(13, 62,
          "LIFT " + std::to_string(int(val(pos, "lift") * 57.296f)) + " DEG");
    print(13, 104,
          "TURN " + std::to_string(int(val(pos, "turn") * 57.296f)) + " DEG");
    print(13, 146,
          "EXT  " + std::to_string(int(val(pos, "extend") * 20)) + " %");
    print(13, 205,
          val(pos, "footL") >= .19f && val(pos, "footR") >= .19f
              ? "SUPPORTS DOWN"
              : "CHECK SUPPORTS");
  } else {
    print(205, 646, std::to_string(int(val(a.state, "rpm"))));
    print(298, 712, std::to_string(int(val(a.state, "temperature"))));
    auto psi = std::to_string(int(val(a.state, "pressure")));
    print(30, 641,
          a.state.value("dry", false)   ? "DRY"
          : a.state.value("hot", false) ? "HOT"
                                        : psi + " PSI");
  }
  GdiFlush();
  auto r = instrumentTexture->raster;
  auto dst = reinterpret_cast<BYTE *(__cdecl *)(Raster *, BYTE, int)>(0x7FB2D0)(
      r, 0, 1);
  if (dst) {
    if (r->stride >= size * 4 && r->height >= size) {
      auto pixels32 = static_cast<unsigned *>(data);
      for (int y = 0; y < size; y++) {
        if (a.truck || (y >= 620 && y < 756))
          for (int x = 0; x < size; x++)
            pixels32[y * size + x] |= 0xff000000;
        memcpy(dst + y * r->stride, pixels32 + y * size, size * 4);
      }
    }
    reinterpret_cast<Raster *(__cdecl *)(Raster *)>(0x7FAEC0)(r);
  }
  SelectObject(dc, saved);
  SelectObject(dc, old);
  DeleteObject(font);
  DeleteObject(bmp);
  DeleteDC(dc);
}
