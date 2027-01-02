#include "../client/firetruck407/seats.h"
#include <climits>

using namespace Firetruck407Fix;

static_assert(capacityFor(407, 1, 4, true) == 3);
static_assert(capacityFor(407, 1, 2, true) == 1);
static_assert(capacityFor(407, 1, 5, true) == 1);
static_assert(capacityFor(407, 1, 4, false) == 1);
static_assert(capacityFor(407, 0, 4, true) == 0);
static_assert(capacityFor(407, 3, 4, true) == 3);
static_assert(capacityFor(416, 1, 4, true) == 1);
static_assert(capacityFor(508, 1, 4, true) == 1);
static_assert(capacityFor(544, 1, 4, true) == 1);
static_assert(capacityFor(554, 1, 4, true) == 1);
static_assert(capacityFor(405, 3, 4, true) == 3);

static_assert(doorFor(0) == 8 && doorFor(1) == 11 && doorFor(2) == 9);
static_assert(doorFor(INT_MIN) == -1 && doorFor(INT_MAX) == -1);
static_assert(passengerIndexForDoor(10) == -1);
static_assert(passengerIndexForDoor(INT_MIN) == -1 && passengerIndexForDoor(INT_MAX) == -1);

constexpr bool checkMapping() {
  for (int seat = -1; seat <= passengerSlots; ++seat) {
    const int door = doorFor(seat);
    if (seat >= 0 && seat < passengerCapacity) {
      if (passengerIndexForDoor(door) != seat)
        return false;
    } else if (door != -1) {
      return false;
    }
  }
  for (int door = 0; door < 32; ++door) {
    const int seat = passengerIndexForDoor(door);
    if (seat != -1 && (seat >= passengerCapacity || doorFor(seat) != door))
      return false;
  }
  return true;
}
static_assert(checkMapping());

int main() {}
