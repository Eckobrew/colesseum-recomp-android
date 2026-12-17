#include "menu_font_style.h"
#include "native_text.h"
#include <cassert>
int main() {
  std::vector<uint8_t> pixels(25*25*4);
  pixels[(12*25+12)*4+3]=255;
  menu_font_style(pixels,25,25,2);
  assert(pixels[(12*25+12)*4]==255); // solid, white face
  assert(pixels[(12*25+14)*4]==0&&pixels[(12*25+14)*4+3]==255); // dark outline
  assert(pixels[0]==0&&pixels[3]==0); // never paints the background
  std::vector<uint8_t> blank(25*25*4);menu_font_style(blank,25,25,3);
  for(auto byte:blank)assert(byte==0);
  // A disposable I4 game glyph, with no system font loaded and HD text off.
  std::vector<uint8_t> ram(8192);for(int y=2;y<8;y++)for(int x=2;x<6;x++)ram[1024+y*4+x/2]|=(x&1)?15:240;
  native_text_set_guest_ram(ram.data(),ram.size());native_text_set_enabled(false);
  const u32 words[]={20u|(20u<<9)|(5u<<18),8u|(10u<<6),0u,u32('A'),4u};
  AuroraTextGlyph glyph{};assert(native_text_rasterize(words,2,&glyph));
  bool white=false,black=false;
  for(unsigned i=0;i<glyph.width*glyph.height;i++) {
    const auto* p=glyph.rgba+i*4;
    white|=p[0]>200&&p[3]>200;black|=p[0]==0&&p[3]>200;
  }
  assert(white&&black);
  int32_t offset=0;assert(native_text_place_slot('A',5,10,&offset)==0&&offset==0);
  u32 ordinary[5];std::copy(std::begin(words),std::end(words),ordinary);ordinary[0]&=~(7u<<18);
  assert(native_text_rasterize(ordinary,2,&glyph));
  // Switching from styled labels to ordinary text must keep a complete
  // replacement atlas rather than falling back and discarding its contents.
  bool ink=false;
  for(unsigned i=0;i<glyph.width*glyph.height;i++) {
    const auto* p=glyph.rgba+i*4;ink|=p[3]>200;
    assert(p[0]==p[3]); // ordinary letters never acquire the styled dark edge
  }
  assert(ink);
  ordinary[2]=32;assert(native_text_rasterize(ordinary,2,&glyph));assert(glyph.atlas==1024);
  assert(native_text_rasterize(words,2,&glyph));assert(glyph.atlas==0);
}
