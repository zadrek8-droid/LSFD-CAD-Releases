#pragma once

namespace waterfx {
enum class Equipment { None, Manual, Gamemode };

// gamemodeConfirmed lives for the whole attachment lifecycle, including
// transient streaming gaps. The current render pointer is separate.
constexpr Equipment nextEquipment(Equipment current, bool valid, bool manualToggle,
                                  bool gamemodeConfirmed) {
  if (!valid) return Equipment::None;
  if (manualToggle)
    return current == Equipment::Manual ? Equipment::None : Equipment::Manual;
  if (current == Equipment::Manual) return current;
  return gamemodeConfirmed ? Equipment::Gamemode : Equipment::None;
}
}
