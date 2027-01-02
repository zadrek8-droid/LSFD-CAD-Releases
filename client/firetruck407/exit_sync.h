#pragma once

#include <cstdint>

namespace Firetruck407Fix {
enum class ExitSeat { Untracked, Driver, Passenger };

constexpr ExitSeat classifyExit(bool driver, int passenger, unsigned capacity) {
  if (driver) return ExitSeat::Driver;
  return passenger >= 0 && passenger < 3 && unsigned(passenger) < capacity
      ? ExitSeat::Passenger : ExitSeat::Untracked;
}

constexpr bool syncExitReady(ExitSeat seat, std::uint64_t elapsed, bool samePlayer,
                             bool inVehicle, unsigned action) {
  return seat != ExitSeat::Untracked && elapsed <= 1500 && samePlayer &&
      !inVehicle && (action == 1 || action == 12);
}

// DL-R1's native sender skips an identical OnFootSync for 500 ms.
constexpr std::uint32_t expireOnFootCache(std::uint32_t lastUpdate) {
  return lastUpdate - 501u;
}
}
