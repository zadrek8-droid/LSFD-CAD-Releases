#pragma once
#include <algorithm>
#include <cmath>
#include <atomic>
#include <cstdint>
namespace portable {
struct Box {
  float x, y, w, h;
};
enum class HudState { Hidden, Collapsed, Expanded };

struct RadioActivation {
  void playback(bool active) { playing = active; }
  bool automatic() const { return playing.load(); }
  bool visible(bool manual) const { return manual || automatic(); }

private:
  std::atomic_bool playing{false};
};

struct HudMotion {
  HudState target = HudState::Hidden;
  double started = 0;
  float origin = 0;

  static float destination(HudState state) {
    switch (state) {
    case HudState::Hidden: return 0;
    case HudState::Collapsed: return 1;
    case HudState::Expanded: return 2;
    }
    return 0;
  }
  float position(double time) const {
    const float t = float(std::clamp((time - started) / 0.32, 0.0, 1.0));
    return origin + (destination(target) - origin) * t * t * (3 - 2 * t);
  }
  void aim(HudState state, double time) {
    if (state == target)
      return;
    origin = position(time);
    started = time;
    target = state;
  }
  float update(double time, bool visible, bool expand) {
    const bool canExpand = target != HudState::Hidden &&
        (target == HudState::Expanded || position(time) >= 1.f);
    aim(!visible ? HudState::Hidden
                 : canExpand && expand ? HudState::Expanded : HudState::Collapsed,
        time);
    return position(time);
  }
  bool hover(bool active, bool inside, float x, float y) {
    const bool moved = std::abs(x - anchorX) > 4 || std::abs(y - anchorY) > 4;
    if (!active) {
      latched = false;
      restartRequiresMotion = false;
    } else if (inside && (!restartRequiresMotion || moved)) {
      latched = true;
      restartRequiresMotion = false;
      anchorX = x;
      anchorY = y;
    } else if (!inside && latched && moved) {
      latched = false;
      restartRequiresMotion = true;
      anchorX = x;
      anchorY = y;
    }
    return latched;
  }
  static float top(Box box, float height, float position) {
    const float rest = height - box.h * .748f;
    return position <= 1 ? height + (rest - height) * position
                         : rest + (box.y - rest) * (position - 1);
  }
  static bool hit(Box box, float height, float x, float y) {
    return x >= box.x && x < box.x + box.w &&
           y >= box.y && y < std::min(height, box.y + box.h);
  }
private:
  bool latched = false, restartRequiresMotion = false;
  float anchorX = 0, anchorY = 0;
};

struct Hover {
  bool latched = false;
  float anchorX = 0, anchorY = 0;
  static float scale(float x, float client, float display) {
    return client > 0 ? x * display / client : -1;
  }
  float move(Box b, float height, float x, float y, bool active, bool drag,
             bool automatic, bool collapsed, float dt, float &phase) {
    float rest = height - b.h * .748f;
    auto top = [&] {
      return rest + (b.y - rest) * phase * phase * (3 - 2 * phase);
    };
    float pad = latched ? 4.f : 0.f;
    bool inside = x >= b.x - pad && x < b.x + b.w + pad && y >= top() - pad &&
                  y <= top() + b.h + pad && y < height;
    if (!active)
      latched = false;
    else if (inside) {
      if (!latched || phase < 1) {
        anchorX = x;
        anchorY = y;
      }
      latched = true;
    } else if (!drag &&
               (std::abs(x - anchorX) > 4 || std::abs(y - anchorY) > 4))
      latched = false;
    bool up = !collapsed || (active && (!automatic || latched || drag));
    phase = std::clamp(phase + (up ? 1.f : -1.f) * std::min(.06f, dt) / .215f,
                       0.f, 1.f);
    return top();
  }
};
} // namespace portable
