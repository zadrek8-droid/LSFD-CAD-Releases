// CPU pack read once by boot. Managed DX9 surfaces survive Reset.
int mapFrame=0;
struct Surface {
  IDirect3DTexture9 *ptr = nullptr;
  int used = 0;
  void release() {
    if (ptr)
      ptr->Release();
    ptr = nullptr;
  }
  ImTextureID get(const unsigned char *src, int n, bool compressed = false,
                  int height = 0) {
    if (!height)
      height = n;
    used = mapFrame;
    if (!ptr && src &&
        SUCCEEDED(device->CreateTexture(
            n, height, 1, 0, compressed ? D3DFMT_DXT1 : D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED, &ptr, nullptr))) {
      D3DLOCKED_RECT r;
      if (FAILED(ptr->LockRect(0, &r, nullptr, 0)))
        release();
      else {
        int stride = n * (compressed ? 2 : 4);
        for (int y = 0; y < (compressed ? height / 4 : height); ++y)
          memcpy((char *)r.pBits + y * r.Pitch, src + y * stride, stride);
        ptr->UnlockRect(0);
      }
    }
    return (ImTextureID)(uintptr_t)ptr;
  }
};
Surface tiles[144], crest[4], atlas;
using Bytes = std::vector<unsigned char>;
Bytes packed, logos[4], overviewData;
void readAsset(Bytes &b, S file, int bytes) {
  std::ifstream in(root + file, std::ios::binary);
  b.resize(bytes);
  if (!in.read((char *)b.data(), bytes))
    b.clear();
}
void loadBrand() {
  int sizes[] = {36, 48, 96, 144};
  for (int i = 0; i < 4; i++)
    readAsset(logos[i], "Resources/Brand/" + std::to_string(sizes[i]) + ".raw",
              sizes[i] * sizes[i] * 4);
}
void badge(int n) {
  int k = n == 36 ? 0 : n == 48 ? 1 : n == 96 ? 2 : 3;
  if (logos[k].empty())
    return;
  if (auto t = crest[k].get(logos[k].data(), n)) {
    P a = I::GetCursorScreenPos();
    a.x = roundf(a.x);
    a.y = roundf(a.y);
    I::GetWindowDrawList()->AddImage(t, a, {a.x + n, a.y + n});
    I::Dummy({float(n), float(n)});
  }
}
void releaseRadar() {
  for (auto &t : tiles)
    t.release();
  atlas.release();
  for (auto &c : crest)
    c.release();
}
bool homeView = true;
float zoom = 2.35f, cx = 1550, cy = -1580;
J chosen;
void centerPoint(const J &v) {
  if (v.is_array() && v.size() == 2) {
    cx = v[0];
    cy = v[1];
    homeView = false;
    zoom = 5;
  }
}
void mapView(float height, bool pick = false) {
  if (btn("Los Santos")) {
    cx = 1550;
    cy = -1580;
    homeView = true;
  }
  line();
  if (btn("State")) {
    cx = cy = 0;
    homeView = false;
    zoom = 1;
  }
  if (st["calls"].contains(detail)) {
    line();
    if (btn("Center map"))
      centerPoint(st["calls"][detail]["point"]);
  }
  const P size(width(), height);
  if (!std::isfinite(size.x) || !std::isfinite(size.y) || size.x<1.f || size.y<1.f)
    return;
  const P a=I::GetCursorScreenPos(), b(a.x+size.x,a.y+size.y);
  I::InvisibleButton("##map", size);
  auto &io = I::GetIO();
  auto *dl = I::GetWindowDrawList();
  bool hover = I::IsItemHovered();
  if (hover)
    I::SetItemKeyOwner(ImGuiKey_MouseWheelY);
  float base = std::min(size.x, height) / 6000,
        dx = io.MousePos.x - a.x - size.x / 2,
        dy = io.MousePos.y - a.y - height / 2;
  if (homeView) {
    cx = 1550;
    cy = -1580;
    zoom = std::max(2.35f, std::max(size.x / 2900, height / 2840) / base);
  }
  if (hover && io.MouseWheel) {
    homeView = false;
    float old = zoom;
    zoom = std::clamp(zoom * powf(1.3f, io.MouseWheel), 1.f, 90.f);
    cx += dx / base * (1 / old - 1 / zoom);
    cy -= dy / base * (1 / old - 1 / zoom);
  }
  float scale = base * zoom;
  if (I::IsItemActive() && I::IsMouseDragging(0)) {
    homeView = false;
    cx -= io.MouseDelta.x / scale;
    cy += io.MouseDelta.y / scale;
  }
  float w = size.x / scale / 2, h = height / scale / 2;
  cx = std::clamp(cx, std::min(0.f, w - 3000), std::max(0.f, 3000 - w));
  cy = std::clamp(cy, std::min(0.f, h - 3000), std::max(0.f, 3000 - h));
  auto screen = [&](float x, float y) {
    return P(a.x + (x - cx + w) * scale, a.y + (cy + h - y) * scale);
  };
  dl->PushClipRect(a, b, true);
  dl->AddRectFilled(a, b, 0xff20170e);
  if (!overviewData.empty())
    if (auto t = atlas.get(overviewData.data(), 1024))
      dl->AddImage(t, screen(-3000, 3000), screen(3000, -3000));
  int budget = 5;
  if (scale > .22f && !packed.empty())
    for (int i = 0; i < 144; i++) {
      int x = i % 12 * 500 - 3000, y = 3000 - i / 12 * 500;
      P l = screen(x, y), r = screen(x + 500, y - 500);
      if (l.x >= b.x || l.y >= b.y || r.x <= a.x || r.y <= a.y)
        continue;
      if (!tiles[i].ptr && budget-- <= 0)
        continue;
      if (auto t = tiles[i].get(packed.data() + i * 131072, 512, true))
        dl->AddImage(t, l, r);
    }
  bool click =
      hover && I::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] < 25;
  float x = cx + dx / scale, y = cy - dy / scale;
  bool hit = false;
  auto marker = [&](const J &v, ImU32 col, S id, bool call) {
    if (!v.is_array() || v.size() != 2)
      return;
    P p = screen(v[0], v[1]);
    dl->AddCircleFilled(p, 10, 0xff121212);
    dl->AddCircleFilled(p, 7, col);
    dl->AddRectFilled({p.x + 9, p.y - 11},
                      {p.x + 17 + I::CalcTextSize(numberOf(id).c_str()).x, p.y + 12},
                      0xe019130d);
    dl->AddText({p.x + 13, p.y - 10}, 0xffffffff, numberOf(id).c_str());
    if (hover && fabs(io.MousePos.x - p.x) < 12 &&
        fabs(io.MousePos.y - p.y) < 12) {
      hit = true;
      I::SetTooltip("%s", (numberOf(id) + "  " + str(v) +
                           (call ? "\n" + tr(str(st["calls"][id]["type"])) +
                                       " / " + str(st["calls"][id]["address"])
                                 : ""))
                              .c_str());
      if (call && click && !pick) {
        detail = id;
        if (admin() && !previewing)
          view(id);
      }
    }
  };
  for (auto &[k, i] : st["calls"].items())
    if (!i.contains("end"))
      marker(i["point"],
             i["priority"] == 1   ? 0xff4444ff
             : i["priority"] == 2 ? 0xff45ccff
                                  : 0xffffaa55,
             k, true);
  auto &loc = st["locations"];
  if (loc.contains("stations"))
    for (auto &[k, v] : loc["stations"].items())
      marker(v, 0xffddce55, "FS " + k, false);
  if (!loc.contains("stations") || !loc["stations"].contains("11"))
    marker(loc["station"], 0xffddce55, "FS 11", false);
  if (hover && !hit && fabs(x) <= 3000 && fabs(y) <= 3000 && admin() &&
      !previewing) {
    I::SetTooltip("X %.0f   Y %.0f", x, y);
    if (click)
      (pick ? form["point"] : chosen) = J::array({round(x), round(y)});
  }
  if (admin() && !previewing)
    marker(pick ? form["point"] : chosen, 0xff93ef62, tr("Selected"), false);
  dl->PopClipRect();
}
