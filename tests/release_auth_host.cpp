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
  const std::wstring mode = argv[2];
  const bool anonymous = mode==L"anonymous", rejected = mode==L"rejected";
  const auto module = std::filesystem::absolute(argv[1]);
  auto log = module.parent_path()/"LSFD_CAD.log";
  if (!LoadLibraryW(module.c_str())) {
    std::fprintf(stderr,"Cannot load release x86 ASI (Win32 %lu)\n",GetLastError());
    return 3;
  }
  unsigned status = 0;
  const auto deadline = GetTickCount64()+20000;
  while (GetTickCount64()<deadline) {
    bool connected = false, session = false, snapshot = false, online = false;
    bool observer = false, sawRejection = false;
    std::ifstream stream(log);
    for (std::string line; std::getline(stream,line);) {
      const auto index = line.find(" [MFC] ");
      const auto event = index != std::string::npos ? line.substr(index+7) : std::string{};
      if (event.rfind("HTTP ",0)==0) {
        status = static_cast<unsigned>(std::strtoul(event.c_str()+5,nullptr,10));
        sawRejection |= status==401;
        connected = session = snapshot = observer = false;
      }
      online |= event.find(" -> ONLINE")!=std::string::npos;
      observer |= event.rfind("Public Observer session active",0)==0;
      connected |= event.rfind("WebSocket upgraded",0)==0;
      session |= event.rfind("MFC session received",0)==0;
      snapshot |= event.rfind("Initial CAD snapshot received",0)==0;
    }
    if (status==101 && connected && session && snapshot && online &&
        observer==(anonymous || rejected) && sawRejection==rejected) {
      std::puts(observer ? "Packaged ASI: HTTP 101, ONLINE as Observer and initial snapshot" :
                           "Packaged ASI: HTTP 101, ONLINE with existing access and initial snapshot");
      return 0;
    }
    Sleep(50);
  }
  std::fprintf(stderr,"Release authentication check failed (last HTTP %u)\n",status);
  return 1;
}
