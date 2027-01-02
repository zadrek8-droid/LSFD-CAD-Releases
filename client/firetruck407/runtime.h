#pragma once

#include "seats.h"
#include "exit_sync.h"
#include "../diagnostics/log.h"
#include <MinHook.h>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace Firetruck407Fix {
constexpr char subsystem[] = "FIRETRUCK_407_FIX";
constexpr auto info = cadlog::Level::Info;
constexpr auto warning = cadlog::Level::Warning;

using Capacity = int (__cdecl *)(int);
using LeaveTask = void *(__thiscall *)(void *, void *);
using SetPedOut = bool (__thiscall *)(void *, void *);
inline Capacity originalCapacity{};
inline LeaveTask originalFirst{}, originalNext{};
inline SetPedOut originalSetOut{};
inline thread_local const char *exitStage{};
inline thread_local bool writingException{};
using NeedsOnFoot = BOOL (__thiscall *)(void *, short, short, short);
inline NeedsOnFoot originalNeedsOnFoot{};
inline std::atomic<std::uintptr_t> syncBase{};

template<class T> T field(const void *object, std::size_t offset) {
  T value{};
  std::memcpy(&value, static_cast<const BYTE *>(object) + offset, sizeof value);
  return value;
}

template<class T> bool readField(const void *object, std::size_t offset, T &value) {
  return object && ReadProcessMemory(GetCurrentProcess(), static_cast<const BYTE *>(object) + offset,
                                    &value, sizeof value, nullptr);
}

struct LocalExit {
  const void *net{}, *player{}, *ped{}, *vehicle{};
  ExitSeat seat{};
  ULONGLONG finished{};
};
inline thread_local LocalExit pendingExit{};

inline LocalExit localExit(const void *ped, const void *vehicle, ExitSeat seat) {
  LocalExit exit{};
  const void *pools{}, *players{}, *wrapper{}, *localPed{};
  int state{};
  const auto base = syncBase.load();
  if (!base || seat == ExitSeat::Untracked ||
      !readField(reinterpret_cast<const void *>(base), 0x2aca24, exit.net) ||
      !readField(exit.net, 0x3cd, state) || state != 5 ||
      !readField(exit.net, 0x3de, pools) || !readField(pools, 8, players) ||
      !readField(players, 0x1e, exit.player) || !readField(exit.player, 0, wrapper) ||
      !readField(wrapper, 0x2a4, localPed) || localPed != ped)
    return {};
  exit.ped = ped;
  exit.vehicle = vehicle;
  exit.seat = seat;
  return exit;
}

inline BOOL __fastcall needsOnFoot(void *player, void *, short keys, short x, short y) {
  const BOOL native = originalNeedsOnFoot(player, keys, x, y);
  if (!pendingExit.ped ||
      reinterpret_cast<std::uintptr_t>(__builtin_return_address(0)) != syncBase.load() + 0x797e)
    return native;
  const auto exit = pendingExit;
  pendingExit = {};
  const auto current = localExit(exit.ped, exit.vehicle, exit.seat);
  DWORD flags{};
  BYTE action{};
  const void *vehicle{};
  if (!readField(current.ped, 0x46c, flags) || !readField(current.ped, 0x530, action) ||
      !readField(current.ped, 0x58c, vehicle) ||
      !syncExitReady(exit.seat, GetTickCount64() - exit.finished,
                    player == current.player && player == exit.player && current.net == exit.net &&
                    (!vehicle || vehicle == exit.vehicle),
                    (flags & 0x100) != 0, action))
    return native;

  // Let CLocalPlayer::Process select and send ordinary OnFootSync. Expiring
  // the shared send cache also covers a payload identical to the last one.
  const auto expired = expireOnFootCache(field<DWORD>(player, 0x128));
  std::memcpy(static_cast<BYTE *>(player) + 0x128, &expired, sizeof expired);
  cadlog::event(info, subsystem, exit.seat == ExitSeat::Driver
      ? "Native OnFootSync armed after driver exit" : "Native OnFootSync armed after passenger exit");
  return TRUE;
}

inline bool matches(std::uintptr_t address, std::initializer_list<BYTE> signature) {
  BYTE actual[64]{};
  return signature.size() <= sizeof actual &&
      ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address),
                        actual, signature.size(), nullptr) &&
      std::memcmp(actual, signature.begin(), signature.size()) == 0;
}

inline bool imageMatches(HMODULE module, DWORD stamp, DWORD entry, DWORD size) {
  if (!module)
    return false;
  const auto base = reinterpret_cast<std::uintptr_t>(module);
  const auto dos = field<IMAGE_DOS_HEADER>(module, 0);
  if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < sizeof(IMAGE_DOS_HEADER) ||
      dos.e_lfanew > 0x1000 - sizeof(IMAGE_NT_HEADERS32))
    return false;
  const auto pe = field<IMAGE_NT_HEADERS32>(reinterpret_cast<void *>(base), dos.e_lfanew);
  return pe.Signature == IMAGE_NT_SIGNATURE && pe.FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
      pe.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
      pe.FileHeader.TimeDateStamp == stamp && pe.OptionalHeader.AddressOfEntryPoint == entry &&
      pe.OptionalHeader.SizeOfImage == size;
}

inline int __cdecl capacity(int modelId) {
  const int native = originalCapacity(modelId);
  if (modelId != model)
    return native;
  const auto *modelInfo = field<const void *>(reinterpret_cast<const void *>(0xa9b0c8),
                                             model * sizeof(void *));
  const unsigned doors = field<BYTE>(modelInfo, 0x4c);
  const int result = capacityFor(modelId, native, doors, field<int>(modelInfo, 0x3c) == 0);
  static std::atomic<int> reported{-1};
  if (reported.exchange(result) != result) {
    char message[96];
    std::snprintf(message, sizeof message, "407 capacity=%d native=%d doors=%u", result, native, doors);
    cadlog::event(result == passengerCapacity ? info : warning, subsystem, message);
  }
  return result;
}

inline bool is407(const void *vehicle) {
  return vehicle && field<short>(vehicle, 0x22) == model;
}

inline int passengerIndex(const void *vehicle, const void *ped) {
  for (int seat = 0; seat < passengerSlots; ++seat)
    if (field<const void *>(vehicle, 0x464 + seat * sizeof(void *)) == ped)
      return seat;
  return -1;
}

struct ExitScope {
  const char *previous = exitStage;
  explicit ExitScope(const char *stage) { exitStage = stage; }
  ~ExitScope() { exitStage = previous; }
};

inline void logExit(const char *stage, const void *vehicle, int seat, int door, bool consistent) {
  char message[116];
  std::snprintf(message, sizeof message, "%s capacity=%u passenger=%d door=%d%s",
                stage, unsigned(field<BYTE>(vehicle, 0x488)), seat, door,
                consistent ? "" : " inconsistent");
  cadlog::event(consistent ? info : warning, subsystem, message);
}

inline void *__fastcall first(void *task, void *, void *ped) {
  const auto *vehicle = field<const void *>(task, 0xc);
  if (!is407(vehicle) || field<const void *>(vehicle, 0x460) == ped)
    return originalFirst(task, ped);
  const int seat = passengerIndex(vehicle, ped);
  const int requested = field<int>(task, 0x10);
  const int door = requested ? requested : doorFor(seat);
  logExit("Exit started (requested or expected door)", vehicle, seat, door,
          passengerIndexForDoor(door) == seat && seat >= 0 &&
          seat < field<BYTE>(vehicle, 0x488));
  ExitScope scope("LeaveCar::CreateFirstSubTask");
  return originalFirst(task, ped);
}

inline void *__fastcall next(void *task, void *, void *ped) {
  const auto *vehicle = field<const void *>(task, 0xc);
  if (!is407(vehicle) || field<const void *>(vehicle, 0x460) == ped)
    return originalNext(task, ped);
  ExitScope scope("LeaveCar::CreateNextSubTask");
  return originalNext(task, ped);
}

inline bool __fastcall setOut(void *task, void *, void *ped) {
  const auto *vehicle = field<const void *>(task, 0x8);
  if (!is407(vehicle) || !ped)
    return originalSetOut(task, ped);
  const bool driver = field<const void *>(vehicle, 0x460) == ped;
  const int seat = passengerIndex(vehicle, ped);
  const int door = field<int>(task, 0xc);
  const auto max = field<BYTE>(vehicle, 0x488);
  const bool wasInVehicle = (field<DWORD>(ped, 0x46c) & 0x100) &&
                            field<const void *>(ped, 0x58c) == vehicle;
  auto exit = wasInVehicle ? localExit(ped, vehicle, classifyExit(driver, seat, max)) : LocalExit{};
  if (driver && !exit.ped)
    return originalSetOut(task, ped);
  logExit("SetPedOut (actual door)", vehicle, seat, door,
          driver ? door == 10 : seat >= 0 && seat < max && passengerIndexForDoor(door) == seat);
  ExitScope scope("CarSetPedOut::ProcessPed");
  const bool done = originalSetOut(task, ped);
  // The native task holds an entity reference that can be cleared during processing.
  const auto *remaining = field<const void *>(task, 0x8);
  if (done) {
    const bool inVehicle = (field<DWORD>(ped, 0x46c) & 0x100) != 0;
    const bool released = remaining != vehicle || (driver ?
        field<const void *>(remaining, 0x460) != ped : passengerIndex(remaining, ped) == -1);
    if (exit.ped && released && !inVehicle) {
      exit.finished = GetTickCount64();
      pendingExit = exit;
    }
    char message[112];
    std::snprintf(message, sizeof message,
                  "Exit finished passenger=%d door=%d seat_released=%d in_vehicle=%d",
                  seat, door, released, inVehicle);
    cadlog::event(released && !inVehicle ? info : warning, subsystem, message);
  }
  return done;
}

inline LONG CALLBACK recordException(EXCEPTION_POINTERS *exception) {
  const auto &record = *exception->ExceptionRecord;
  if (!exitStage || writingException ||
      (record.ExceptionCode != EXCEPTION_ACCESS_VIOLATION &&
       record.ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION &&
       record.ExceptionCode != EXCEPTION_IN_PAGE_ERROR))
    return EXCEPTION_CONTINUE_SEARCH;
  writingException = true;
  const auto &r = *exception->ContextRecord;
  MEMORY_BASIC_INFORMATION region{};
  VirtualQuery(record.ExceptionAddress, &region, sizeof region);
  char module[MAX_PATH]{};
  if (!GetModuleFileNameA(static_cast<HMODULE>(region.AllocationBase), module, MAX_PATH - 1))
    std::strcpy(module, "unknown");
  const char *name = std::strrchr(module, '\\');
  char message[768]{};
  int used = std::snprintf(message, sizeof message,
      "%s exception=%08lX address=%p module=%s+%lX access=%lu target=%08lX "
      "eip=%08lX esp=%08lX ebp=%08lX eax=%08lX ebx=%08lX ecx=%08lX edx=%08lX "
      "esi=%08lX edi=%08lX ebp_return_addresses=",
      exitStage, record.ExceptionCode, record.ExceptionAddress, name ? name+1 : module,
      DWORD(reinterpret_cast<std::uintptr_t>(record.ExceptionAddress) -
            reinterpret_cast<std::uintptr_t>(region.AllocationBase)),
      record.NumberParameters >= 2 ? DWORD(record.ExceptionInformation[0]) : DWORD(-1),
      record.NumberParameters >= 2 ? DWORD(record.ExceptionInformation[1]) : DWORD(0),
      r.Eip, r.Esp, r.Ebp, r.Eax, r.Ebx, r.Ecx, r.Edx, r.Esi, r.Edi);
  DWORD bp = r.Ebp;
  for (int depth = 0; depth < 12 && used > 0 && used < int(sizeof message) - 16; ++depth) {
    DWORD frame[2]{};
    if (bp < r.Esp || bp - r.Esp > 0x10000 || (bp & 3) ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(bp), frame, sizeof frame, nullptr))
      break;
    used += std::snprintf(message + used, sizeof message - used, "%08lX ", frame[1]);
    if (frame[0] <= bp)
      break;
    bp = frame[0];
  }
  // Retail x86 code often omits EBP frames. Record bounded call-site candidates.
  if (used > 0 && used < int(sizeof message) - 32) {
    used += std::snprintf(message + used, sizeof message - used, " stack_call_candidates=");
    DWORD stack[96]{};
    if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(r.Esp), stack, sizeof stack, nullptr)) {
      for (const DWORD address : stack) {
        if (used >= int(sizeof message) - 16)
          break;
        MEMORY_BASIC_INFORMATION page{};
        if (address < 5 || !VirtualQuery(reinterpret_cast<void *>(address - 5), &page, sizeof page) ||
            page.Type != MEM_IMAGE ||
            !(page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
          continue;
        if (matches(address - 5, {0xe8}))
          used += std::snprintf(message + used, sizeof message - used, "%08lX ", address);
      }
    }
  }
  cadlog::logger().exceptionLine(subsystem, message);
  writingException = false;
  return EXCEPTION_CONTINUE_SEARCH;
}

template<class Function, class Hook>
bool installHook(std::uintptr_t address, std::initializer_list<BYTE> signature,
                 const char *name, Hook hook, Function &original) {
  auto *target = reinterpret_cast<void *>(address);
  if (!matches(address, signature)) {
    cadlog::event(warning, subsystem, std::string(name) + " signature mismatch");
    return false;
  }
  auto status = MH_CreateHook(target, reinterpret_cast<void *>(hook),
                              reinterpret_cast<void **>(&original));
  if (status == MH_OK) {
    status = MH_EnableHook(target);
    if (status != MH_OK)
      MH_RemoveHook(target);
  }
  cadlog::event(status == MH_OK ? info : warning, subsystem,
                std::string(name) + " " + MH_StatusToString(status));
  return status == MH_OK;
}

inline bool installWhenReady() {
  auto samp = GetModuleHandleW(L"samp.dll");
  if (!samp)
    return false;
  static std::atomic_bool attempted{};
  if (attempted.exchange(true))
    return true;
  const auto game = GetModuleHandleW(nullptr);
  const auto sampBase = reinterpret_cast<std::uintptr_t>(samp);
  if (reinterpret_cast<std::uintptr_t>(game) != 0x400000 ||
      !imageMatches(game, 0x427101ca, 0x424570, 0x1177000) ||
      !imageMatches(samp, 0x5a6a3130, 0xfdb60, 0x2be000) ||
      !matches(sampBase + 0xb7e87, {0x8b,0x4e,0x4c,0x8a,0x81,0x88,0x04,0,0,0x5e,0xc3})) {
    cadlog::event(warning, subsystem, "Unsupported GTA SA / SA-MP image");
    return true;
  }
  cadlog::event(info, subsystem, "GTA SA 1.0 US x86 / SA-MP 0.3.DL-R1 recognized");
  if (matches(0x4c8a15, {0x81,0xfe,0x97,0x01,0,0,0x74,0x58}) &&
      matches(0x4c8a75, {0xb1,0x02,0xe9,0x6f,0xff,0xff,0xff}) &&
      matches(0x6d6a76, {0xe8,0x35,0x1f,0xdf,0xff,0x0f,0xbf,0x4e,0x22,0x88,0x86,0x88,0x04,0,0}) &&
      matches(0x64f110, {0x8b,0x4c,0x24,0x04,0x8b,0x91,0x60,0x04,0,0}) &&
      matches(0x64f190, {0x8b,0x54,0x24,0x04,0x8a,0x8a,0x29,0x04,0,0}) &&
      matches(0x64f1e0, {0x8b,0x44,0x24,0x04,0x83,0xb8,0x90,0x05,0,0,0x09})) {
    installHook(0x4c89b0, {0x83,0xec,0x0c,0x56,0x8b,0x74,0x24,0x14,0x8b,0x14,0xb5,0xc8,0xb0,0xa9,0},
                "GetMaximumNumberOfPassengersFromNumberOfDoors", capacity, originalCapacity);
  } else {
    cadlog::event(warning, subsystem, "Capacity hook skipped due to native capacity or door signature mismatch");
  }
  if (!AddVectoredExceptionHandler(1, recordException))
    cadlog::event(warning, subsystem, "Scoped exception handler unavailable");
  installHook(0x641fc0, {0x64,0xa1,0,0,0,0,0x6a,0xff,0x68,0x2f,0x21,0x84,0},
              "LeaveCar::CreateFirstSubTask diagnostics", first, originalFirst);
  installHook(0x6419f0, {0x51,0x53,0x56,0x8b,0xf1,0x8b,0x4e,0x08,0x8b,0x01},
              "LeaveCar::CreateNextSubTask diagnostics", next, originalNext);
  const bool exitHook = installHook(0x647d10, {0x64,0xa1,0,0,0,0,0x6a,0xff,0x68,0x16,0x28,0x84,0},
                                    "CarSetPedOut::ProcessPed", setOut, originalSetOut);
  if (exitHook &&
      matches(0x647fae, {0x89,0x9e,0x30,0x05,0,0}) &&
      matches(sampBase + 0x7979, {0xe8,0x42,0xc8,0xff,0xff,0x85,0xc0,0x75,0x13}) &&
      matches(sampBase + 0x7999, {0x89,0x86,0x33,0x01,0,0,0xe8,0x0c,0xd4,0xff,0xff}) &&
      matches(sampBase + 0x4fdc, {0x2b,0x85,0x28,0x01,0,0,0x3d,0xf4,0x01,0,0,0x77,0x12}) &&
      matches(sampBase + 0x500d, {0x89,0x85,0x28,0x01,0,0})) {
    if (installHook(sampBase + 0x41c0, {0x66,0x8b,0x44,0x24,0x04,0x66,0x3b,0x41,0x3e},
                    "Native OnFootSync transition", needsOnFoot, originalNeedsOnFoot))
      syncBase = sampBase;
  } else {
    cadlog::event(warning, subsystem, "Native OnFootSync transition signature unavailable");
  }
  return true;
}
}
