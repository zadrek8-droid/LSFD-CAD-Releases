#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace mdt {
inline bool positiveExtent(float width,float height) {
  return std::isfinite(width) && std::isfinite(height) && width>=1.f && height>=1.f;
}

struct Vec {
  float x, y, z;
  Vec operator+(Vec other) const { return {x + other.x, y + other.y, z + other.z}; }
  Vec operator-(Vec other) const { return {x - other.x, y - other.y, z - other.z}; }
  Vec operator*(float scale) const { return {x * scale, y * scale, z * scale}; }
};
inline float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec cross(Vec a, Vec b) {
  return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline Vec unit(Vec v) {
  const float length = std::sqrt(dot(v,v));
  return length > 0.0001f ? v * (1 / length) : Vec{};
}
struct Matrix {
  Vec right; unsigned flags;
  Vec forward; unsigned pad1;
  Vec up; unsigned pad2;
  Vec position; unsigned pad3;
  Vec direction(Vec v) const { return right*v.x + forward*v.y + up*v.z; }
  Vec transform(Vec v) const { return position + direction(v); }
};
static_assert(sizeof(Matrix) == 64);

struct Uv { float u,v; };
inline bool triangleUv(float x, float y, const std::array<Vec,4> &p,
                       int a, int b, int c, Uv &result) {
  constexpr std::array<Uv,4> corners{{{0,0},{1,0},{1,1},{0,1}}};
  const Vec ab=p[b]-p[a], ac=p[c]-p[a];
  const float det=ab.x*ac.y-ab.y*ac.x;
  if (!std::isfinite(det) || std::abs(det)<0.001f ||
      p[a].z<=0 || p[b].z<=0 || p[c].z<=0)
    return false;
  const float dx=x-p[a].x, dy=y-p[a].y;
  const float beta=(dx*ac.y-dy*ac.x)/det;
  const float gamma=(ab.x*dy-ab.y*dx)/det;
  const float alpha=1-beta-gamma;
  if (!std::isfinite(alpha) || !std::isfinite(beta) || !std::isfinite(gamma) ||
      std::min({alpha,beta,gamma}) < -0.0001f)
    return false;
  const float wa=alpha/p[a].z, wb=beta/p[b].z, wc=gamma/p[c].z;
  const float sum=wa+wb+wc;
  if (!std::isfinite(sum) || sum<=0) return false;
  result={(corners[a].u*wa+corners[b].u*wb+corners[c].u*wc)/sum,
          (corners[a].v*wa+corners[b].v*wb+corners[c].v*wc)/sum};
  if (!std::isfinite(result.u) || !std::isfinite(result.v)) return false;
  result.u=std::clamp(result.u,0.f,1.f);
  result.v=std::clamp(result.v,0.f,1.f);
  return true;
}
inline bool screenUv(float x,float y,const std::array<Vec,4> &p,Uv &uv) {
  return triangleUv(x,y,p,0,1,2,uv) || triangleUv(x,y,p,0,2,3,uv);
}
}
