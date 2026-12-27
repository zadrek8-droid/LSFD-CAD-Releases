#pragma once
// Restore only projected print from the Firetruck TXD present in Mod Loader.
namespace apparatusLabels {
struct InkRegion {float left,top,right,bottom; int mode;};
struct InkVertex {float x,y,u,v;};
struct InkTriangle {int atlas; InkVertex v[3];};
struct InkImage {const char *name; unsigned first,count,width,height;};
#include "label_projection_407.inc"

// These plates already have clear print. Keep their original shading and
// legacy ink restoration instead of applying the direct static patch.
inline constexpr int staticInkExclusions[][2] = {
  {559,382},{539,426}, // Waterous identification plate
  {185,521},{177,584},{180,549}, // Automatic battery charger
};

inline bool bakeStaticInk(const InkRegion &region, int atlas) {
  if (region.mode==3)
    return false;
  if (atlas==0)
    for (const auto &excluded : staticInkExclusions)
      if (int(region.left)==excluded[0] && int(region.top)==excluded[1])
        return false;
  return true;
}

struct Ink {BYTE b=0,g=0,r=0,a=0;};
struct Atlas {unsigned size=0; std::vector<Ink> pixels;};

inline unsigned u32(const BYTE *p) {
  return unsigned(p[0]) | unsigned(p[1])<<8 | unsigned(p[2])<<16 | unsigned(p[3])<<24;
}
inline unsigned u16(const BYTE *p) {return unsigned(p[0]) | unsigned(p[1])<<8;}
inline Ink rgb565(unsigned value) {
  const unsigned b=value&31,g=(value>>5)&63,r=(value>>11)&31;
  return {BYTE((b<<3)|(b>>2)),BYTE((g<<2)|(g>>4)),BYTE((r<<3)|(r>>2)),255};
}
inline Ink mix(Ink a,Ink b,int n,int d) {
  return {BYTE((a.b*n+b.b*(d-n))/d),BYTE((a.g*n+b.g*(d-n))/d),
          BYTE((a.r*n+b.r*(d-n))/d),255};
}
inline Ink sourceInk(Ink color,unsigned x,unsigned y,int atlas) {
  const auto *regions=atlas==0?regions0:regions1;
  const auto count=atlas==0?std::size(regions0):std::size(regions1);
  for (std::size_t i=0;i<count;++i) {
    const auto &r=regions[i];
    if (x<r.left || x>=r.right || y<r.top || y>=r.bottom) continue;
    if (!color.a) return {};
    const int hi=std::max({color.r,color.g,color.b}),lo=std::min({color.r,color.g,color.b});
    if (r.mode==3) {
      const float dx=x-769.f*(1024.f/870), dy=y-(y<235?98.f:304.f)*(1024.f/870);
      const float radius2=dx*dx+dy*dy;
      // Preserve the glass, logo and moving needle. The original atlas has
      // another printed needle, which must never be restored under the sprite.
      if (radius2<65*65 || radius2>105*105 || std::abs(dx+dy)<8) return {};
    }
    const int strength=r.mode==2?std::clamp((lo-81)*255/142,0,255):
      r.mode==4?std::clamp((123-hi)*255/105,0,255):
      std::clamp((218-(r.mode==0?lo:hi))*255/178,0,255);
    if (!strength) return {};
    // Undo the paper contribution in mixed DXT edge texels. The coverage
    // remains a separate channel so blue, green and red ink keep their hue.
    if (r.mode==0 && hi-lo>42) {
      const auto restore = [lo,hi](int v){return BYTE(std::clamp((v-lo)*255/std::max(1,hi-lo),0,255));};
      color={restore(color.b),restore(color.g),restore(color.r),BYTE(strength)};
    } else if (r.mode==2) {
      const BYTE tone=BYTE(std::max(193,hi));
      color={tone,tone,tone,BYTE(strength)};
    } else {
      const BYTE tone=BYTE(std::min(hi/3,52));
      color={tone,tone,tone,BYTE(strength)};
    }
    return color;
  }
  return {};
}
inline Atlas decode(const BYTE *native,std::size_t bytes,int atlas) {
  const unsigned size=atlas==0?1024:512;
  const unsigned length=size*size/2;
  if (bytes<92+length || u32(native)!=9 || u32(native+76)!=0x31545844 ||
      u16(native+80)!=size || u16(native+82)!=size || u32(native+88)!=length)
    return {};
  Atlas a{size,std::vector<Ink>(size*size)};
  const BYTE *block=native+92;
  for (unsigned y=0;y<size;y+=4)
    for (unsigned x=0;x<size;x+=4,block+=8) {
      const auto n0=u16(block),n1=u16(block+2);
      const Ink A=rgb565(n0),B=rgb565(n1);
      const Ink colors[]{A,B,n0>n1?mix(A,B,2,3):mix(A,B,1,2),n0>n1?mix(A,B,1,3):Ink{}};
      const auto indices=u32(block+4);
      for (unsigned row=0;row<4;++row)
        for (unsigned col=0;col<4;++col)
          a.pixels[(y+row)*size+x+col]=sourceInk(
            colors[(indices>>(2*(4*row+col)))&3],x+col,y+row,atlas);
    }
  return a;
}
inline std::array<Atlas,2> loadAtlases(const std::filesystem::path &file) {
  std::array<Atlas,2> atlas{};
  std::ifstream stream(file,std::ios::binary|std::ios::ate);
  const auto total=stream.tellg();
  if (total<12 || total>64*1024*1024) return atlas;
  std::vector<BYTE> data(static_cast<std::size_t>(total));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char *>(data.data()),data.size())) return atlas;
  const auto top=u32(data.data()+4);
  if (u32(data.data())!=22 || top>data.size()-12) return atlas;
  const std::size_t end=12+top;
  for (std::size_t i=12;i+12<=end;) {
    const BYTE *chunk=data.data()+i;
    const auto bytes=u32(chunk+4);
    if (bytes>end-i-12) break;
    if (u32(chunk)==21 && bytes>=104 && u32(chunk+12)==1) {
      const auto inner=u32(chunk+16);
      if (inner<=bytes-12 && inner>=92) {
        const BYTE *native=chunk+24;
        const S name(reinterpret_cast<const char *>(native+8),32);
        const auto zero=name.find('\0');
        const S label=name.substr(0,zero);
        if (label=="cad_gauges") atlas[0]=decode(native,inner,0);
        if (label=="cad_panels") atlas[1]=decode(native,inner,1);
      }
    }
    i+=12+bytes;
  }
  return atlas;
}

inline std::filesystem::path installedSource() {
  return std::filesystem::path(root)/".."/".."/"LSFD Engine 11"/"firetruk.txd";
}
inline Ink sample(const Atlas &atlas,float u,float v) {
  if (u<.5f || v<.5f || u>=atlas.size-.5f || v>=atlas.size-.5f) return {};
  u-=.5f;v-=.5f;
  const auto x=unsigned(u),y=unsigned(v);
  const float dx=u-x,dy=v-y;
  const auto i=y*atlas.size+x;
  const Ink p[]{atlas.pixels[i],atlas.pixels[i+1],atlas.pixels[i+atlas.size],atlas.pixels[i+atlas.size+1]};
  const float weights[]{(1-dx)*(1-dy),dx*(1-dy),(1-dx)*dy,dx*dy};
  float b=0,g=0,r=0,a=0;
  for (unsigned j=0;j<4;++j) {
    const float w=weights[j]*p[j].a;
    b+=w*p[j].b;g+=w*p[j].g;r+=w*p[j].r;a+=w;
  }
  if (a<12) return {};
  // Steepen coverage in subpixels without expanding glyph outlines.
  return {BYTE(b/a),BYTE(g/a),BYTE(r/a),BYTE(std::clamp((a-13.f)*1.28f,0.f,255.f))};
}

struct Legend {
  float left, top, right, bottom;
  const char *first, *second, *third = nullptr;
  bool onStaticPanel = false;
};
// Text and bounds read from the cad_gauges atlas in the installed Firetruck TXD.
inline constexpr Legend legends[] = {
  {20,104,119,129,"NO. 1 CROSSLAY","WATER - FOAM",nullptr,true},
  {20,153,119,180,"NO. 2 CROSSLAY","WATER - FOAM",nullptr,true},
  {20,204,119,230,"2 1/2\" CROSSLAY","WATER - FOAM",nullptr,true},
  {32,378,110,397,"REEL DISCHARGE",nullptr,nullptr,true},
  {151,103,250,130,"NO. 2 PASSENGER","SIDE DISCHARGE",nullptr,true},
  {151,152,250,179,"NO. 1 DRIVER","SIDE DISCHARGE",nullptr,true},
  {151,204,250,232,"NO. 4 PASSENGER","SIDE DISCHARGE",nullptr,true},
  {151,253,250,280,"NO. 3 DRIVER","SIDE DISCHARGE",nullptr,true},
  {274,405,378,426,"AERIAL DISCHARGE",nullptr,nullptr,true},
  {395,351,506,381,"DRIVER SIDE","1 1/2\" PRE-CONNECT",nullptr,true},
  {20,248,120,285,"TANK TO PUMP","IN - OPEN","OUT - CLOSED"},
  {20,321,122,351,"TANK FILL &","RECIRCULATING LINE"},
  {278,100,374,129,"TANK FILL &","RE-CIRCULATING LINE"},
  {280,155,371,177,"TANK TO PUMP",nullptr},
  {275,205,375,227,"PANEL LIGHTS",nullptr},
  {278,253,374,279,"SHORELINE INLET",nullptr},
  {278,305,374,327,"NO. 1 CROSSLAY",nullptr},
  {278,354,374,377,"2 1/2\" CROSSLAY",nullptr},
  {150,303,250,333,"PASSENGER SIDE","AUX. INLET"},
  {153,355,249,376,"AIR SHUT-OFF",nullptr},
  {402,103,499,130,"PRIMER",nullptr},
  {402,155,499,177,"PUMP DRAIN",nullptr},
  {402,200,499,231,"MANUAL","PUMP SHIFT"},
  {402,251,499,280,"AIR INLET-","OUTLET"},
  {403,304,495,328,"ENGINE COOLER",nullptr},
  {395,405,505,434,"DRIVER SIDE","AUX INLET"},
  {858,151,954,165,"PUMP DISCHARGE",nullptr,nullptr,true},
  {861,390,951,406,"PUMP INTAKE",nullptr,nullptr,true},
};
struct LegendFace {
  const InkTriangle *triangle;
  const Legend *legend;
};
struct LegendVertex {
  ImVec2 position, uv;
};
using LegendMesh = std::vector<LegendVertex>;

inline const Legend *legendAt(float u, float v) {
  for (const auto &label : legends)
    if (u >= label.left && u <= label.right && v >= label.top && v <= label.bottom)
      return &label;
  return nullptr;
}

inline float cross(ImVec2 a, ImVec2 b, ImVec2 p) {
  return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
}

inline void projectGlyph(const InkTriangle &tri, float left, float top, float right,
                         float bottom, const ImFontGlyph &glyph, LegendMesh &mesh) {
  std::array<ImVec2,8> polygon{{{left,top},{right,top},{right,bottom},{left,bottom}}};
  unsigned count = 4;
  const ImVec2 surface[]{{tri.v[0].u,tri.v[0].v},{tri.v[1].u,tri.v[1].v},
                        {tri.v[2].u,tri.v[2].v}};
  const float area = cross(surface[0],surface[1],surface[2]);
  if (std::abs(area) < .001f)
    return;
  const float sign = area < 0 ? -1.f : 1.f;
  for (unsigned edge = 0; edge < 3 && count; ++edge) {
    std::array<ImVec2,8> clipped{};
    unsigned size = 0;
    const auto a = surface[edge], b = surface[(edge+1)%3];
    for (unsigned i = 0; i < count; ++i) {
      const auto p = polygon[i], q = polygon[(i+1)%count];
      const float d = sign*cross(a,b,p), e = sign*cross(a,b,q);
      if (d >= 0)
        clipped[size++] = p;
      if ((d < 0) != (e < 0) && d != 0 && e != 0)
        clipped[size++] = {p.x+(q.x-p.x)*d/(d-e),p.y+(q.y-p.y)*d/(d-e)};
    }
    polygon = clipped;
    count = size;
  }
  auto vertex = [&](ImVec2 p) {
    const float a = cross(surface[1],surface[2],p)/area;
    const float b = cross(surface[2],surface[0],p)/area;
    const float c = 1-a-b;
    return LegendVertex{{a*tri.v[0].x+b*tri.v[1].x+c*tri.v[2].x,
                         a*tri.v[0].y+b*tri.v[1].y+c*tri.v[2].y},
                        {glyph.U0+(glyph.U1-glyph.U0)*(p.x-left)/(right-left),
                         glyph.V0+(glyph.V1-glyph.V0)*(p.y-top)/(bottom-top)}};
  };
  for (unsigned i = 1; i+1 < count; ++i) {
    mesh.push_back(vertex(polygon[0]));
    mesh.push_back(vertex(polygon[i]));
    mesh.push_back(vertex(polygon[i+1]));
  }
}

inline void buildLegends(const std::vector<LegendFace> &faces, ImFont &font, LegendMesh &mesh) {
  const float referenceHeight = font.FindGlyph('H')->Y1-font.FindGlyph('H')->Y0;
  for (const auto &face : faces) {
    const auto &r = *face.legend;
    const unsigned rows = r.third ? 3 : r.second ? 2 : 1;
    const float lineHeight = (r.bottom-r.top)/rows;
    const float sy = std::min(10.f,lineHeight*.77f)/referenceHeight;
    const char *lines[]{r.first,r.second,r.third};
    for (unsigned row = 0; row < rows; ++row) {
      float width = 0;
      for (const char *p = lines[row]; *p; ++p)
        width += font.GetCharAdvance(*p);
      const float sx = std::min(sy*.82f,(r.right-r.left-4)/width);
      const float center = r.top+(row+.5f)*lineHeight;
      const auto *cap = font.FindGlyph('H');
      const float y = center-.5f*(cap->Y0+cap->Y1)*sy;
      float x = .5f*(r.left+r.right-width*sx);
      for (const char *p = lines[row]; *p; ++p) {
        const auto *g = font.FindGlyph(*p);
        if (g->Visible)
          projectGlyph(*face.triangle,x+g->X0*sx,y+g->Y0*sy,
                       x+g->X1*sx,y+g->Y1*sy,*g,mesh);
        x += g->AdvanceX*sx;
      }
    }
  }
}

// The original glyph silhouettes are traced from the installed ink coverage.
// Each animation pose supplies its own surface projection in targets.
struct GlyphVertex {
  ImVec2 position;
  float coverage;
};
using GlyphTriangle = std::array<GlyphVertex, 3>;
using GlyphMesh = std::vector<GlyphTriangle>;

inline void traceGlyphTriangle(const GlyphTriangle &triangle, GlyphMesh &mesh) {
  constexpr float edge = 42.f;
  std::array<GlyphVertex, 4> polygon{};
  unsigned count = 0;
  for (unsigned i = 0; i < 3; ++i) {
    const auto &a = triangle[i], &b = triangle[(i+1)%3];
    if (a.coverage >= edge)
      polygon[count++] = a;
    if ((a.coverage >= edge) != (b.coverage >= edge)) {
      const float t = (edge-a.coverage)/(b.coverage-a.coverage);
      polygon[count++] = {{a.position.x+t*(b.position.x-a.position.x),
                           a.position.y+t*(b.position.y-a.position.y)},edge};
    }
  }
  for (unsigned i = 1; i+1 < count; ++i) {
    mesh.push_back({polygon[0],polygon[i],polygon[i+1]});
  }
}

inline void separateGlyphs(const std::vector<Ink> &projected, UINT width, UINT height,
                           D3DLOCKED_RECT &rect, GlyphMesh &mesh) {
  const auto pixel = [&](unsigned i) {
    return static_cast<BYTE *>(rect.pBits)+(i/width)*rect.Pitch+4*(i%width);
  };
  std::vector<BYTE> coverage(width*height);
  for (unsigned i = 0; i < coverage.size(); ++i) {
    const BYTE alpha = pixel(i)[3];
    coverage[i] = unsigned(projected[i].a)*alpha/255;
  }
  for (unsigned y = 0; y+1 < height; ++y)
    for (unsigned x = 0; x+1 < width; ++x) {
      const unsigned i = y*width+x;
      const auto a = coverage[i], b = coverage[i+1];
      const auto c = coverage[i+width+1], d = coverage[i+width];
      if (std::max({a,b,c,d}) < 42)
        continue;
      const float l = x+.5f, t = y+.5f;
      const GlyphVertex A{{l,t},float(a)}, B{{l+1,t},float(b)};
      const GlyphVertex C{{l+1,t+1},float(c)}, D{{l,t+1},float(d)};
      traceGlyphTriangle({A,B,C},mesh);
      traceGlyphTriangle({A,C,D},mesh);
    }
}

inline void repairInk(UINT width, D3DLOCKED_RECT &rect, std::vector<BYTE> &masked) {
  const auto pixel = [&](unsigned i) {
    return static_cast<BYTE *>(rect.pBits)+(i/width)*rect.Pitch+4*(i%width);
  };
  std::vector<unsigned> boundary;
  // Extend neighboring surface colors into the ink footprint without editing
  // the sprite silhouette or any pixel outside that footprint.
  auto neighbors = [&](unsigned i, auto visit) {
    if (i%width) visit(i-1);
    if (i%width+1<width) visit(i+1);
    if (i>=width) visit(i-width);
    if (i+width<masked.size()) visit(i+width);
  };
  for (unsigned i = 0; i < masked.size(); ++i)
    if (masked[i])
      neighbors(i,[&](unsigned j) {
        if (!masked[j] && pixel(j)[3]) {
          masked[i] = 2;
        }
      });
  for (unsigned i = 0; i < masked.size(); ++i)
    if (masked[i] == 2)
      boundary.push_back(i);
  for (std::size_t head = 0; head < boundary.size(); ++head) {
    const auto i = boundary[head];
    unsigned sum[3]{}, count = 0;
    neighbors(i,[&](unsigned j) {
      const auto *p = pixel(j);
      if (!masked[j] && p[3]) {
        for (unsigned channel = 0; channel < 3; ++channel)
          sum[channel] += p[channel];
        ++count;
      }
    });
    if (!count)
      continue;
    auto *p = pixel(i);
    for (unsigned channel = 0; channel < 3; ++channel)
      p[channel] = BYTE(sum[channel]/count);
    masked[i] = 0;
    neighbors(i,[&](unsigned j) {
      if (masked[j] == 1) {
        masked[j] = 2;
        boundary.push_back(j);
      }
    });
  }
}

inline void restore(const S &path,UINT width,UINT height,D3DLOCKED_RECT &rect,
                    const std::array<Atlas,2> &atlas, GlyphMesh *glyphs, std::vector<LegendFace> &faces,
                    bool originalInk, bool staticInk) {
  // These sprites already carry the direct texture render for their pose.
  if (originalInk && glyphs)
    return;
  const S prefix="Resources/Apparatus/Blender407/";
  if (path.compare(0,prefix.size(),prefix)!=0) return;
  const auto ext=path.substr(prefix.size());
  const auto it=std::find_if(std::begin(targets),std::end(targets),
    [&](const InkImage &image){return ext==image.name;});
  if (it==std::end(targets) || it->width!=width || it->height!=height) return;
  if (!atlas[0].size && !atlas[1].size) return;
  std::vector<Ink> projected(width*height);
  std::vector<BYTE> removed(width*height);
  const bool legendSurface = glyphs || ext.rfind("left-",0)==0;
  auto replaceLegend = [&](const Legend &label) {
    // Static panels keep their other printed placards. Only the existing
    // discharge legends and gauge titles are eligible on their background.
    return glyphs || label.onStaticPanel;
  };
  for (unsigned j=it->first;j<it->first+it->count;++j) {
    const auto &tri=triangles[j];
    const auto &tex=atlas[tri.atlas];
    if (!tex.size) continue;
    const auto &a=tri.v[0],&b=tri.v[1],&c=tri.v[2];
    const bool replace = legendSurface && tri.atlas==0;
    if (replace)
      for (const auto &label : legends)
        if (replaceLegend(label) && !((originalInk || staticInk) && label.left < 800) && std::max({a.u,b.u,c.u}) > label.left && std::min({a.u,b.u,c.u}) < label.right &&
            std::max({a.v,b.v,c.v}) > label.top && std::min({a.v,b.v,c.v}) < label.bottom)
          faces.push_back({&tri,&label});
    const float denominator=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
    if (std::abs(denominator)<.01f) continue;
    const int xmin=std::max(0,int(std::floor(std::min({a.x,b.x,c.x}))));
    const int ymin=std::max(0,int(std::floor(std::min({a.y,b.y,c.y}))));
    const int xmax=std::min(int(width),int(std::ceil(std::max({a.x,b.x,c.x}))));
    const int ymax=std::min(int(height),int(std::ceil(std::max({a.y,b.y,c.y}))));
    for (int y=ymin;y<ymax;++y)
      for (int x=xmin;x<xmax;++x) {
        const float dx=x+.5f-c.x,dy=y+.5f-c.y;
        const float w1=((b.y-c.y)*dx+(c.x-b.x)*dy)/denominator;
        const float w2=((c.y-a.y)*dx+(a.x-c.x)*dy)/denominator;
        const float w3=1-w1-w2;
        if (std::min({w1,w2,w3})<-.0001f) continue;
        const float u=w1*a.u+w2*b.u+w3*c.u, v=w1*a.v+w2*b.v+w3*c.v;
        if (const auto *label = replace ? legendAt(u,v) : nullptr; label && replaceLegend(*label)) {
          if ((originalInk || staticInk) && label->left < 800)
            continue;
          const auto *p=static_cast<const BYTE *>(rect.pBits)+y*rect.Pitch+4*x;
          // Only the old lettering lies below the white label paper level.
          if (p[3] && std::min({p[0],p[1],p[2]}) < 239)
            removed[y*width+x]=1;
          continue;
        }
        if (staticInk) {
          const auto *regions = tri.atlas==0 ? regions0 : regions1;
          const auto count = tri.atlas==0 ? std::size(regions0) : std::size(regions1);
          const auto *region = std::find_if(regions,regions+count,[&](const InkRegion &r) {
            return u>=r.left && u<r.right && v>=r.top && v<r.bottom;
          });
          if (region==regions+count || bakeStaticInk(*region,tri.atlas))
            continue;
        }
        const auto ink=sample(tex,u,v);
        auto &dest=projected[y*width+x];
        if (ink.a>dest.a) dest=ink;
      }
  }
  if (glyphs) {
    separateGlyphs(projected,width,height,rect,*glyphs);
    if (!glyphs->empty())
      for (unsigned y=0;y<height;++y) {
        const auto *row=static_cast<const BYTE *>(rect.pBits)+y*rect.Pitch;
        for (unsigned x=0;x<width;++x)
          if (row[4*x+3] && projected[y*width+x].a>=20)
            removed[y*width+x]=1;
      }
  }
  if (glyphs || !faces.empty())
    repairInk(width,rect,removed);
  if (glyphs) {
    return;
  }
  for (unsigned y=0;y<height;++y) {
    auto *row=static_cast<BYTE *>(rect.pBits)+y*rect.Pitch;
    for (unsigned x=0;x<width;++x) {
      const auto ink=projected[y*width+x];
      BYTE *p=row+4*x;
      if (!ink.a || !p[3]) continue;
      const auto color=mix(ink,{p[0],p[1],p[2],255},ink.a,255);
      p[0]=color.b;p[1]=color.g;p[2]=color.r;
    }
  }
}
}
