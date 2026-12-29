#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

// The existing host.exe test mode runs the actual packaged ASI without GTA.
int wmain(int argc,wchar_t **argv) {
  if (argc!=3)
    return 2;
  const bool anonymous = std::wstring(argv[2])==L"anonymous";
  const auto module = std::filesystem::absolute(argv[1]);
  auto log = module.parent_path()/"LSFD_CAD.log";
  if (!LoadLibraryW(module.c_str())) {
    std::fprintf(stderr,"Cannot load release x86 ASI (Win32 %lu)\n",GetLastError());
    return 3;
  }
  unsigned status = 0;
  const auto deadline = GetTickCount64()+20000;
  while (GetTickCount64()<deadline) {
    bool connected = false, session = false, snapshot = false;
    std::ifstream stream(log);
    for (std::string line; std::getline(stream,line);) {
      const auto index = line.find(" [MFC] ");
      const auto event = index != std::string::npos ? line.substr(index+7) : std::string{};
      if (event.rfind("HTTP ",0)==0) {
        status = static_cast<unsigned>(std::strtoul(event.c_str()+5,nullptr,10));
        connected = session = snapshot = false;
      }
      connected |= event.rfind("WebSocket upgraded",0)==0;
      session |= event.rfind("MFC session received",0)==0;
      snapshot |= event.rfind("Initial CAD snapshot received",0)==0;
    }
    if (anonymous && status==401) {
      std::puts("Public archive without private authorization: HTTP 401");
      return 0;
    }
    if (!anonymous && status==101 && connected && session && snapshot) {
      std::puts("Packaged ASI: HTTP 101, authenticated session and initial snapshot");
      return 0;
    }
    Sleep(50);
  }
  std::fprintf(stderr,"Release authentication check failed (last HTTP %u)\n",status);
  return 1;
}
