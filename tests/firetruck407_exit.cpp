#include "../client/firetruck407/exit_sync.h"

using namespace Firetruck407Fix;
static_assert(classifyExit(true, -1, 0) == ExitSeat::Driver);
static_assert(classifyExit(false, 0, 1) == ExitSeat::Passenger);
static_assert(classifyExit(false, 1, 3) == ExitSeat::Passenger);
static_assert(classifyExit(false, 2, 3) == ExitSeat::Passenger);
static_assert(classifyExit(false, 2, 1) == ExitSeat::Untracked);
static_assert(classifyExit(false, -1, 3) == ExitSeat::Untracked);
static_assert(classifyExit(false, 3, 8) == ExitSeat::Untracked);

static_assert(syncExitReady(ExitSeat::Driver, 0, true, false, 1));
static_assert(syncExitReady(ExitSeat::Passenger, 1500, true, false, 12));
static_assert(!syncExitReady(ExitSeat::Driver, 1501, true, false, 1));
static_assert(!syncExitReady(ExitSeat::Passenger, 0, false, false, 1));
static_assert(!syncExitReady(ExitSeat::Passenger, 0, true, true, 1));
static_assert(!syncExitReady(ExitSeat::Passenger, 0, true, false, 50));
static_assert(!syncExitReady(ExitSeat::Passenger, 0, true, false, 54));
static_assert(!syncExitReady(ExitSeat::Untracked, 0, true, false, 12));

static_assert(10000u - expireOnFootCache(10000u) == 501u);
static_assert(12u - expireOnFootCache(12u) == 501u);

int main() {}
