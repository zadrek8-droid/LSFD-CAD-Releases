#pragma once
#include <random>
#include <string>
#include <vector>

namespace radio_sequence {
inline int variant(std::mt19937 &random, int count, int previous) {
  if (count <= 1)
    return 0;
  if (previous < 0 || previous >= count)
    return std::uniform_int_distribution<int>(0, count - 1)(random);
  const int selected = std::uniform_int_distribution<int>(0, count - 2)(random);
  return selected + (selected >= previous);
}

inline std::string voice(std::mt19937 &random, const std::vector<std::string> &choices,
                         const std::string &previous) {
  if (choices.empty())
    return {};
  std::vector<int> weights;
  for (const auto &choice : choices)
    weights.push_back(choice == previous ? 1 : 4);
  return choices[std::discrete_distribution<size_t>(weights.begin(), weights.end())(random)];
}

inline std::vector<std::string> fragments(const std::string &from, const std::string &to,
                                          const std::vector<std::string> &events) {
  std::vector<std::string> result;
  if (!to.empty())
    result.push_back("id_" + to);
  result.push_back("id_" + from);
  result.insert(result.end(), events.begin(), events.end());
  return result;
}
}
