#pragma once
#include <map>
#include <cctype>
#include <string>

namespace dispatch_radio {
inline std::string oneLine(const std::string &text) {
  std::string result;
  bool space = false;
  for (unsigned char ch : text) {
    if (ch <= 32 || ch == 127) {
      space = !result.empty();
      continue;
    }
    if (space) result += ' ';
    result += static_cast<char>(ch);
    space = false;
  }
  return result;
}
inline std::string command(const std::string &name) {
  return !name.empty() && name.size() <= 16 &&
         name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == std::string::npos
             ? "/" + name : "";
}

inline std::string classify(const std::string &category, const std::string &overrideName,
                            const std::string &fire, const std::string &ems) {
  if (overrideName.empty())
    return category == "EMS" ? ems : (category == "Fire" || category == "Rescue") ? fire : "";
  const auto selected = command(overrideName);
  return selected == fire || selected == ems ? selected : "";
}

struct SendWindow {
  std::map<std::string, long long> recent;
  long long time = 0;
  bool permits(const std::string &outgoing, long long now) const {
    const auto previous = recent.find(outgoing);
    return (recent.empty() || now - time >= 750) &&
           (previous == recent.end() || now - previous->second >= 3500);
  }
  void sent(const std::string &outgoing, long long now) {
    for (auto entry = recent.begin(); entry != recent.end();)
      if (now - entry->second >= 3500)
        entry = recent.erase(entry);
      else
        ++entry;
    recent[outgoing] = time = now;
  }
};
}
