#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

// Menu lettering is heavier than the dialogue font. Preserve its game glyphs,
// embolden their coverage and add a dark edge in the native font texture.
inline void menu_font_style(std::vector<uint8_t>& rgba,uint32_t width,uint32_t height,uint32_t scale) {
  if(!width||!height||rgba.size()!=size_t(width)*height*4)return;
  std::vector<uint8_t> alpha(size_t(width)*height),scratch(alpha.size()),ink(alpha.size()),edge(alpha.size());
  for(size_t i=0;i<alpha.size();i++)alpha[i]=rgba[i*4+3];
  auto expand=[&](const std::vector<uint8_t>& source,std::vector<uint8_t>& out,int radius) {
    for(int y=0;y<int(height);y++)for(int x=0;x<int(width);x++) {
      uint8_t value=0;for(int dx=std::max(0,x-radius);dx<=std::min(int(width)-1,x+radius);dx++)value=std::max(value,source[size_t(y)*width+dx]);
      scratch[size_t(y)*width+x]=value;
    }
    for(int y=0;y<int(height);y++)for(int x=0;x<int(width);x++) {
      uint8_t value=0;for(int dy=std::max(0,y-radius);dy<=std::min(int(height)-1,y+radius);dy++)value=std::max(value,scratch[size_t(dy)*width+x]);
      out[size_t(y)*width+x]=value;
    }
  };
  expand(alpha,ink,std::max(1,int(scale*0.45f+0.5f)));
  expand(ink,edge,std::max(1,int(scale*0.75f+0.5f)));
  for(size_t i=0;i<alpha.size();i++) {
    rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=ink[i];rgba[i*4+3]=edge[i];
  }
}
