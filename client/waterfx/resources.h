#pragma once
#include <windows.h>
#include <filesystem>
#include <string>

namespace waterfx {
inline std::filesystem::path moduleDirectory(HMODULE module) {
  std::wstring name(32768, L'\0');
  const DWORD length = GetModuleFileNameW(module, name.data(), DWORD(name.size()));
  if (!length || length >= name.size()) return {};
  name.resize(length);
  return std::filesystem::path(name).parent_path();
}
inline std::filesystem::path resourceDirectory;
inline std::filesystem::path dataDirectory;
}
