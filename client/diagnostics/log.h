#pragma once
#include "../version.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <regex>
#include <string>
#include <string_view>

#ifndef CAD_BUILD_COMMIT
#define CAD_BUILD_COMMIT "unknown"
#endif

namespace cadlog {
enum class Level { Info, Warning, Error, Debug, Fatal };
inline constexpr DWORD limit = 5*1024*1024;

inline std::string utf8(const std::wstring &wide) {
  const auto size = WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),nullptr,0,nullptr,nullptr);
  std::string value(size,'\0');
  if (size)
    WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),value.data(),size,nullptr,nullptr);
  return value;
}

inline std::string origin(const std::string &url) {
  const auto separator = url.find("://");
  if (separator == std::string::npos)
    return "[invalid URL]";
  const auto scheme = url.substr(0,separator);
  if (scheme != "http" && scheme != "https" && scheme != "ws" && scheme != "wss")
    return "[invalid URL]";
  auto authority = url.substr(separator+3,url.find_first_of("/?#",separator+3)-(separator+3));
  const auto userinfo = authority.rfind('@');
  if (userinfo != std::string::npos)
    authority.erase(0,userinfo+1);
  if (authority.empty() || authority.size() > 250 ||
      authority.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_:[]") != std::string::npos)
    return "[invalid URL]";
  return scheme+"://"+authority;
}

inline std::string sanitize(const std::string &input) {
  using namespace std::regex_constants;
  static const std::regex urls(R"((?:https?|wss?)://[^\s"'<>]+)",icase);
  static const std::regex secrets(R"(\b(?:proxy-authorization|authorization|set-cookie|cookie)\s*[:=][^\r\n]*|\b(?:access[ _-]?token|api[ _-]?key|member[ _-]?pass|password|passwd|pin|sarp[ _-]?api[ _-]?token)\s*[:=]\s*(?:"[^"\r\n]*"|'[^'\r\n]*'|[^\s;,]+)|\bbearer\s+[^\s;,]+|\bmfc1\.[A-Za-z0-9_.-]+|\b(?:gh[pousr]_|github_pat_)[A-Za-z0-9_]+|\b[0-9a-f]{64}\b)",icase);
  static const std::regex profiles(R"(([a-z]:[\\/](?:users|documents and settings)[\\/])[^\\/\r\n]+(?=[\\/]))",icase);
  // Limit only after redaction so a truncated token cannot escape detection.
  if (input.size() > 8192)
    return "[oversize diagnostic omitted]";
  std::string clean;
  std::size_t end = 0;
  const auto redacted = std::regex_replace(input,secrets,"[redacted]");
  for (std::sregex_iterator it(redacted.begin(),redacted.end(),urls), last; it != last; ++it) {
    clean.append(redacted,end,it->position()-end);
    clean += origin(it->str());
    end = it->position()+it->length();
  }
  clean.append(redacted,end,std::string::npos);
  clean = std::regex_replace(clean,profiles,"$1[profile]");
  for (auto &c : clean)
    if (static_cast<unsigned char>(c) < 32 || c == 127)
      c = ' ';
  return clean;
}

inline std::string timestamp() {
  SYSTEMTIME t{};
  GetLocalTime(&t);
  char stamp[32]{};
  std::snprintf(stamp,sizeof stamp,"%04u-%02u-%02u %02u:%02u:%02u.%03u",
                t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
  return stamp;
}

inline std::string description(DWORD code, HMODULE module = nullptr) {
  wchar_t message[512]{};
  const DWORD flags = FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_FROM_SYSTEM |
      (module ? FORMAT_MESSAGE_FROM_HMODULE : 0);
  const auto count = FormatMessageW(flags,module,code,0,message,DWORD(std::size(message)),nullptr);
  if (!count)
    return {};
  std::wstring value(message,count);
  const auto last = value.find_last_not_of(L"\r\n \t");
  return last == std::wstring::npos ? std::string{} : sanitize(utf8(value.substr(0,last+1)));
}

struct Snapshot {
  std::string state, error, code, attempt;
  std::filesystem::path file;
};

class Log {
  mutable std::mutex lock;
  HANDLE file = INVALID_HANDLE_VALUE;
  DWORD bytes = 0;
  Snapshot info{"OFFLINE",{}, {}, {}, {}};
  std::atomic_bool debug{false};

  bool open(const std::filesystem::path &dir) {
    const auto current = dir/L"LSFD_CAD.log", previous = dir/L"LSFD_CAD.previous.log";
    auto claim = CreateFileW(current.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,
                             nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (claim == INVALID_HANDLE_VALUE)
      return false;
    LARGE_INTEGER original{};
    if (!GetFileSizeEx(claim,&original)) {
      CloseHandle(claim);
      return false;
    }
    if (original.QuadPart > 0) {
      // A claimed file cannot be moved by a second writer while in use.
      if (original.QuadPart > limit) {
        SetFilePointer(claim,limit,nullptr,FILE_BEGIN);
        SetEndOfFile(claim);
      }
      CloseHandle(claim);
      if (!MoveFileExW(current.c_str(),previous.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        return false;
      claim = CreateFileW(current.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,
                          nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
      if (claim == INVALID_HANDLE_VALUE)
        return false;
    }
    file = claim;
    bytes = 0;
    info.file = current;
    return true;
  }

  void append(Level level,const char *subsystem,const std::string &message,const std::string &at) {
    if (file == INVALID_HANDLE_VALUE)
      return;
    constexpr const char *names[]{"INFO","WARNING","ERROR","DEBUG","FATAL"};
    const auto line = at+" ["+names[unsigned(level)]+"] ["+subsystem+"] "+message+"\r\n";
    if (bytes+line.size() > limit) {
      // Keep recent complete lines in the active session. The previous session
      // stays on disk even if the current session reaches its cap.
      std::string tail(limit/2,'\0');
      DWORD read = 0;
      if (SetFilePointer(file,LONG(bytes-tail.size()),nullptr,FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
          !ReadFile(file,tail.data(),DWORD(tail.size()),&read,nullptr))
        return;
      tail.resize(read);
      const auto newline = tail.find('\n');
      if (newline != std::string::npos)
        tail.erase(0,newline+1);
      SetFilePointer(file,0,nullptr,FILE_BEGIN);
      DWORD kept = 0;
      if (!WriteFile(file,tail.data(),DWORD(tail.size()),&kept,nullptr) || !SetEndOfFile(file))
        return;
      bytes = kept;
    }
    DWORD written = 0;
    WriteFile(file,line.data(),DWORD(line.size()),&written,nullptr);
    bytes += written;
    if (level == Level::Error || level == Level::Fatal)
      FlushFileBuffers(file);
  }

public:
  ~Log() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
  void exceptionLine(const char *subsystem, const char *message) noexcept {
    std::unique_lock guard(lock, std::try_to_lock);
    if (!guard || file == INVALID_HANDLE_VALUE) {
      OutputDebugStringA(message);
      return;
    }
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[1024];
    const int length = std::snprintf(line, sizeof line,
        "%04u-%02u-%02u %02u:%02u:%02u.%03u [ERROR] [%s] %s\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,subsystem,message);
    if (length <= 0 || length >= int(sizeof line) || bytes + DWORD(length) > limit) {
      OutputDebugStringA(message);
      return;
    }
    DWORD written{};
    WriteFile(file, line, DWORD(length), &written, nullptr);
    bytes += written;
    FlushFileBuffers(file);
  }
  bool start(const std::filesystem::path &dir,const std::filesystem::path &fallback = {}) {
    std::lock_guard guard(lock);
    if (file != INVALID_HANDLE_VALUE)
      return true;
    if (open(dir))
      return true;
    if (!fallback.empty()) {
      std::error_code error;
      std::filesystem::create_directories(fallback,error);
      if (!error && open(fallback)) {
        append(Level::Warning,"Startup",sanitize("ASI log directory unavailable; fallback "+utf8(info.file.wstring())),timestamp());
        return true;
      }
    }
    OutputDebugStringW(L"LSFD CAD: LSFD_CAD.log could not be opened.\n");
    return false;
  }
  void enableDebug(bool enabled) { debug = enabled; }
  void write(Level level,const char *subsystem,const std::string &message,const std::string &code = {}) {
    if (level == Level::Debug && !debug)
      return;
    const auto clean = sanitize(message), at = timestamp();
    std::lock_guard guard(lock);
    const auto safeCode = sanitize(code);
    if ((level == Level::Error || level == Level::Fatal) && std::string_view(subsystem) == "MFC") {
      info.error = clean;
      info.code = safeCode;
    }
    append(level,subsystem,clean+(safeCode.empty() ? "" : " ("+safeCode+")"),at);
  }
  void state(const char *next,bool attempt = false) noexcept try {
    const auto at = timestamp();
    std::lock_guard guard(lock);
    if (attempt)
      info.attempt = at;
    if (info.state == next)
      return;
    append(Level::Info,"MFC","State "+info.state+" -> "+next,at);
    info.state = next;
  } catch (...) {
    OutputDebugStringW(L"LSFD CAD: diagnostic state could not be recorded.\n");
  }
  Snapshot snapshot() const {
    std::lock_guard guard(lock);
    return info;
  }
};

inline Log &logger() {
  // The module is pinned while detached network workers are active.
  static Log *instance = new Log;
  return *instance;
}
inline void event(Level level,const char *subsystem,const std::string &message,const std::string &code = {}) noexcept try {
  logger().write(level,subsystem,message,code);
} catch (...) {
  OutputDebugStringW(L"LSFD CAD: diagnostic event could not be recorded.\n");
}
inline std::string errorText(DWORD code, HMODULE module = nullptr) {
  const auto text = description(code,module);
  return text.empty() ? "" : " - "+text;
}
inline void start(HMODULE module) noexcept try {
  std::wstring file(32768,L'\0');
  const auto size = GetModuleFileNameW(module,file.data(),DWORD(file.size()));
  file.resize(size < file.size() ? size : 0);
  wchar_t local[MAX_PATH]{};
  std::filesystem::path alternate;
  if (SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))
    alternate = std::filesystem::path(local)/L"LSFD CAD";
  if (file.empty()) {
    if (!alternate.empty() && logger().start(alternate,alternate))
      event(Level::Warning,"Startup","Using LocalAppData because the ASI path is unavailable");
  } else {
    logger().start(std::filesystem::path(file).parent_path(),alternate);
  }
  event(Level::Info,"Startup","LSFD CAD " CAD_VERSION_LABEL " commit " CAD_BUILD_COMMIT);
  event(Level::Info,"Startup","ASI path "+(file.empty() ? std::string("unavailable") : utf8(file)));
} catch (...) {
  OutputDebugStringW(L"LSFD CAD: diagnostic logger initialization failed.\n");
}
}
