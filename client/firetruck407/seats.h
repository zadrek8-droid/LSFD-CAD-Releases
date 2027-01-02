#pragma once

#include <array>
#include <cstddef>

namespace Firetruck407Fix {
constexpr int model = 407;
constexpr int passengerSlots = 8;
constexpr std::array<int, 3> passengerDoors{8, 11, 9};
constexpr int passengerCapacity = static_cast<int>(passengerDoors.size());
static_assert(passengerCapacity <= passengerSlots);

constexpr int capacityFor(int modelId, int nativeCapacity, unsigned doors, bool automobile) {
  return modelId == model && automobile && doors == 4 && nativeCapacity == 1
      ? passengerCapacity : nativeCapacity;
}

constexpr int doorFor(int seat) {
  return seat >= 0 && seat < passengerCapacity ? passengerDoors[static_cast<std::size_t>(seat)] : -1;
}

constexpr int passengerIndexForDoor(int door) {
  for (int seat = 0; seat < passengerCapacity; ++seat)
    if (doorFor(seat) == door)
      return seat;
  return -1;
}
}
