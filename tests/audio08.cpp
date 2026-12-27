// Standalone x86 test. Uses BASS's no-sound device and the packaged assets.
#include <windows.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

template<class T>
T symbol(HMODULE dll, const char *name) {
  const auto entry = reinterpret_cast<T>(GetProcAddress(dll, name));
  if (!entry)
    throw std::runtime_error(name);
  return entry;
}

int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  const auto root = fs::absolute(argv[1]);
  const auto dll = LoadLibraryExW((root / "lib/lsfd_bass.dll").c_str(), nullptr,
                                 LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!dll)
    return 3;
  const auto init = symbol<BOOL (WINAPI *)(int, DWORD, DWORD, HWND, const GUID *)>(dll, "BASS_Init");
  const auto create = symbol<DWORD (WINAPI *)(BOOL, const void *, UINT64, UINT64, DWORD)>(dll, "BASS_StreamCreateFile");
  const auto read = symbol<DWORD (WINAPI *)(DWORD, void *, DWORD)>(dll, "BASS_ChannelGetData");
  const auto close = symbol<BOOL (WINAPI *)(DWORD)>(dll, "BASS_StreamFree");
  const auto shutdown = symbol<BOOL (WINAPI *)()>(dll, "BASS_Free");
  if (!init(0, 44100, 0, nullptr, nullptr))
    return 4;
  constexpr DWORD decodeUnicode = 0x80200000u;
  unsigned int fixtures = 0;
  for (const auto voice : {"am_onyx", "am_eric", "am_liam"}) {
    const auto folder = root / "Resources/Radio/Voices" / voice;
    for (const auto &file : fs::recursive_directory_iterator(folder)) {
      if (file.path().extension() != ".mp3")
        continue;
      for (int repeat = 0; repeat < 3; ++repeat) {
        const auto stream = create(FALSE, file.path().c_str(), 0, 0, decodeUnicode);
        char block[4096];
        const auto received = stream ? read(stream, block, sizeof block) : DWORD(-1);
        if (!stream || received == DWORD(-1) || !received || !close(stream))
          return 5;
      }
      ++fixtures;
      break;
    }
  }
  for (const auto relative : {"Resources/Sounds/dispatch.wav", "Resources/Radio/Effects/rx_start.wav"}) {
    const auto stream = create(FALSE, (root / relative).c_str(), 0, 0, decodeUnicode);
    if (!stream || !close(stream))
      return 6;
    ++fixtures;
  }
  if (create(FALSE, (root / "missing.mp3").c_str(), 0, 0, decodeUnicode))
    return 7;
  if (fixtures != 5 || !shutdown())
    return 8;
  FreeLibrary(dll);
  std::cout << "Five audio fixtures opened, three voices decoded repeatedly, missing file rejected\n";
}
