#pragma once
#include "recognition.h"
#include <array>
#include <cstring>
#include <mutex>
namespace ic {
struct Message {
  S raw, origin;
  unsigned color = 0;
  unsigned long long sequence = 0;
};
// CChat receives the logical entry before rendering and wrapping.
inline S entryText(const char *text, const char *prefix) {
  if (!text)
    return {};
  return prefix && *prefix ? S(prefix) + " " + text : S(text);
}
// SA-MP DL-R1 CChat::ChatEntry, as described by the bundled SDK.
struct Entry {
  unsigned stamp;
  char prefix[28], text[144], padding[64];
  unsigned type, color, prefixColor;
};
static_assert(sizeof(Entry) == 252 && offsetof(Entry, text) == 32 &&
              offsetof(Entry, type) == 240);
using Visible = std::array<Entry, 100>;

template <size_t N> S field(const char (&value)[N]) {
  return S(value, std::find(value, value + N, '\0'));
}

inline bool sameEntry(const Entry &a, const Entry &b) {
  return a.stamp == b.stamp && a.type == b.type && a.color == b.color &&
         a.prefixColor == b.prefixColor &&
         std::strncmp(a.prefix, b.prefix, sizeof a.prefix) == 0 &&
         std::strncmp(a.text, b.text, sizeof a.text) == 0;
}

struct History {
  Visible previous{};
  bool baseline = false;
  bool discontinuity = false;

  std::vector<Entry> capture(const Visible &view) {
    std::vector<Entry> added;
    discontinuity = false;
    if (baseline) {
      for (size_t shift = 0; shift < view.size(); ++shift) {
        if (!std::equal(previous.begin() + shift, previous.end(),
                        view.begin(), sameEntry))
          continue;
        added.assign(view.end() - shift, view.end());
        break;
      }
      discontinuity = !std::equal(previous.begin(), previous.end(),
                                   view.begin(), sameEntry) && added.empty();
    }
    previous = view;
    baseline = true;
    return added;
  }
};

inline bool sensitive(const S &raw) {
  static const R command(R"((^|[\s:>])[/\\][a-z])", R::icase);
  static const R secret = R(R"(\b(?:password|passwd|contrasena|credencial(?:es)?|credentials?|tokens?|secret(?:o)?|clave|pin|login|register|authorization|bearer|apikey|api key|connectionkey|sessionkey)\b)");
  return std::regex_search(raw, command) || std::regex_search(normalize(clean(raw)), secret);
}

inline S assemble(const S &prefix, const S &text) {
  if (prefix.empty() || text.empty())
    return prefix + text;
  // Either field can contain the entire radio header. The parser searches
  // after joining fields that belong to this specific CChat entry.
  static const R characterInPrefix(
      R"(\[\s*CH\s*:[^\]]+\]\s*[^:\[\] ]+(?:[ _]+[^:\[\] ]+)*\s*$)",
      R::icase);
  S trimmed = clean(prefix);
  const auto start = text.find_first_not_of(" \t");
  if (start != S::npos && text[start] != ':' &&
      std::regex_search(trimmed, characterInPrefix))
    return prefix + ": " + text;
  return prefix + " " + text;
}
// Queue occurrences in arrival order, including identical transmissions.
class Inbox {
  std::mutex mutex;
  std::vector<Message> entries;

public:
  bool add(Message message) {
    std::lock_guard lock(mutex);
    if (entries.size() >= 256)
      return false;
    entries.push_back(std::move(message));
    return true;
  }
  std::vector<Message> drain() {
    std::vector<Message> result;
    std::lock_guard lock(mutex);
    result.swap(entries);
    return result;
  }
};
} // namespace ic
