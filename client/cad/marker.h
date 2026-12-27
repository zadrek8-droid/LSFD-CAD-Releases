// Reserve identical geometry in either phase. Break only at UTF-8 boundaries.
bool ink(const S &s, bool active, bool constant = false, ImFont *face = nullptr,
         bool clickable = false) {
  if (face)
    I::PushFont(face);
  float h = I::GetFontSize(), limit = std::max(18.f, width() - 10);
  auto font = I::GetFont();
  auto dl = I::GetWindowDrawList();
  double phase = fmod(I::GetTime(), 1.7);
  float shade =
      constant ? 1.f
      : active && pulse
          ? float(std::clamp(std::min(phase, .85 - phase) / .07, 0., 1.))
          : 0.f;
  auto fg = shade > .48 ? IM_COL32(9, 12, 14, 255) : IM_COL32_WHITE;
  const char *pos = s.data();
  const char *end = pos + s.size();
  bool hit = false;
  I::BeginGroup();
  P start = I::GetCursorScreenPos();
  float y = roundf(start.y);
  while (pos < end) {
    auto stop = std::find(pos, end, '\n');
    auto cut =
        font->CalcWordWrapPositionA(h / font->FontSize, pos, stop, limit);
    if (cut <= pos && pos < stop) {
      cut = pos + 1;
      while (cut < stop && (*cut & 192) == 128)
        ++cut;
    }
    auto last = cut;
    while (last > pos && last[-1] == ' ')
      --last;
    P p(roundf(start.x) + 4, y + 2);
    float w = font->CalcTextSizeA(h, FLT_MAX, 0, pos, last).x;
    if (shade > 0 && w > 0)
      dl->AddRectFilled({p.x - 3, y}, {p.x + w + 3, y + h + 3},
                        IM_COL32(255, 232, 54, int(shade * 255)));
    dl->AddText(font, h, p,
                (fg & 0xffffff) |
                    IM_COL32(0, 0, 0, int(I::GetStyle().Alpha * 255)),
                pos, last);
    y += h + 4;
    pos = cut;
    while (pos < stop && *pos == ' ')
      ++pos;
    if (pos == stop && pos < end)
      ++pos;
  }
  I::Dummy({limit + 8, y - start.y});
  I::EndGroup();
  if (clickable && I::IsItemHovered()) {
    I::SetMouseCursor(ImGuiMouseCursor_Hand);
    hit = I::IsItemClicked();
  }
  if (face)
    I::PopFont();
  return hit;
}
bool headline(J &i, ImFont *face, bool pick = false, bool area = false) {
  return ink(
      numberOf(str(i["id"])) +
          (area && !str(i["area"]).empty() ? " / " + str(i["area"]) : "") +
          "  —  " + tr(str(i["type"])),
      !i.contains("end"), false, face, pick);
}
void bulletin(J &i, J &m) {
  I::Spacing();
  ink(tr("ADDITIONAL INFORMATION") + "  —  " + numberOf(str(i["id"])) + "    " +
          stamp(m["time"]).substr(11),
      false, true);
  ink(str(m["text"]), false, true);
  I::Spacing();
}
