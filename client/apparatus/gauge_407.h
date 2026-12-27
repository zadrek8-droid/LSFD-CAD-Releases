#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace pumpPanel {
struct GaugeCalibration {
  float zeroOffset, pivotX, pivotY;
};
inline GaugeCalibration gaugeCalibration(std::string_view key) {
  // Screen-space offset from the installed needle sprite's thin pointer axis
  // to the native zero graduation, measured at the original UV projection.
  constexpr std::array<std::pair<std::string_view,float>,9> offsets{{
    {"pressure",-4.64f},{"psi30",-4.60f},{"psi93",-4.64f},{"psi101",-4.78f},
    {"psi104",-4.74f},{"psi83",-4.74f},{"psi111",-4.67f},{"psi86",-4.64f},
    {"psi80",-4.64f},
  }};
  if (key == "intake")
    return {-5.40f,.145f,-.464f};
  for (const auto &entry : offsets)
    if (entry.first == key)
      return {entry.second,.145f,-.109f};
  return {-4.64f,.145f,-.109f};
}
inline float gaugeAngle(std::string_view key, float psi) {
  // Relative clockwise angles of the original 0, 50, ..., 500 PSI ticks
  // on cad_gauges, measured from the dial centers in Apparatus base.
  constexpr std::array<float,11> discharge{
    0.f,27.8f,55.4f,83.f,110.55f,138.2f,165.8f,193.7f,221.5f,249.4f,277.5f};
  constexpr std::array<float,11> intake{
    0.f,27.3f,54.7f,82.1f,109.6f,137.2f,165.f,193.1f,221.3f,249.6f,277.6f};
  const bool suction = key == "intake";
  const auto &ticks = suction ? intake : discharge;
  const float step = std::clamp(std::isfinite(psi) ? psi : 0.f,suction ? -20.f : 0.f,500.f)/50.f;
  const auto i = static_cast<unsigned>(std::clamp(step,0.f,9.f));
  const float angle = ticks[i]+(ticks[i+1]-ticks[i])*(step-i);
  return (gaugeCalibration(key).zeroOffset+angle)*.01745329252f;
}
}
