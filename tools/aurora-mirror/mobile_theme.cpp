// Colosseum P*DA layout: angular gunmetal hardware, dark scanline LCD, green cursor.
#include "mobile_theme.h"
#include <cstdio>
#include <cmath>
#if defined(IMGUI_ENABLE_FREETYPE) && defined(__ANDROID__)
#include <misc/freetype/imgui_freetype.h>
#endif
#include <iterator>

namespace {
struct Color { ImGuiCol slot; ImVec4 value; };
const Color colors[] = {
  {ImGuiCol_WindowBg, {0.008f, 0.07f, 0.016f, 1.f}},
  {ImGuiCol_PopupBg, {.025f, .09f, .045f, 1.f}},
  {ImGuiCol_Text, {.90f, .96f, .89f, 1.f}},
  {ImGuiCol_TextDisabled, {.48f, .66f, .51f, 1.f}},
  {ImGuiCol_Border, {.52f, .66f, .55f, 1.f}},
  {ImGuiCol_FrameBg, {.035f, .14f, .065f, 1.f}},
  {ImGuiCol_FrameBgHovered, {.065f, .23f, .10f, 1.f}},
  {ImGuiCol_FrameBgActive, {.09f, .31f, .13f, 1.f}},
  {ImGuiCol_Button, {.045f, .19f, .08f, 1.f}},
  {ImGuiCol_ButtonHovered, {.10f, .33f, .13f, 1.f}},
  {ImGuiCol_ButtonActive, {.17f, .43f, .16f, 1.f}},
  {ImGuiCol_Header, {.08f, .27f, .105f, 1.f}},
  {ImGuiCol_HeaderHovered, {.12f, .37f, .14f, 1.f}},
  {ImGuiCol_HeaderActive, {.18f, .47f, .17f, 1.f}},
  {ImGuiCol_CheckMark, {.2f, .95f, .06f, 1.f}},
  {ImGuiCol_SliderGrab, {.40f, .89f, .25f, 1.f}},
  {ImGuiCol_SliderGrabActive, {.66f, 1.f, .34f, 1.f}},
  {ImGuiCol_ScrollbarBg, {.015f, .045f, .025f, 1.f}},
  {ImGuiCol_ScrollbarGrab, {.31f, .47f, .34f, 1.f}},
  {ImGuiCol_ScrollbarGrabHovered, {.44f, .63f, .45f, 1.f}},
  {ImGuiCol_ScrollbarGrabActive, {.60f, .85f, .48f, 1.f}},
  {ImGuiCol_Separator, {.24f, .43f, .29f, 1.f}},
  {ImGuiCol_NavHighlight, {.2f, .95f, .06f, 1.f}},
};
}

void mobile_theme_push(float scale) {
  for (const auto& color : colors) ImGui::PushStyleColor(color.slot, color.value);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 2.f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 24.f * scale);
}
void mobile_theme_pop() {
  ImGui::PopStyleVar(7);
  ImGui::PopStyleColor(int(std::size(colors)));
}

namespace {
void plate(ImDrawList* d, ImVec2 p, ImVec2 size,float s) {
  float x=p.x,y=p.y,w=size.x,h=size.y,c=7*s;
  ImVec2 v[]={{x+c,y},{x+w-c,y},{x+w,y+c},{x+w,y+h-c},{x+w-c,y+h},{x+c,y+h},{x,y+h-c},{x,y+c}};
  d->AddConvexPolyFilled(v,8,IM_COL32(94,98,93,255));
  d->AddPolyline(v,8,IM_COL32(24,28,25,255),ImDrawFlags_Closed,4*s);
  d->AddPolyline(v,8,IM_COL32(168,174,159,255),ImDrawFlags_Closed,1.2f*s);
  for(float yy=y+3*s;yy<y+h-3*s;yy+=2*s)
    d->AddLine({x+c,yy},{x+w-c,yy},IM_COL32(190,198,180,22),s*.5f);
  for(float xx:{x+6*s,x+w-6*s}) {
    d->AddCircleFilled({xx,y+h*.5f},2.7f*s,IM_COL32(32,36,32,255),12);
    d->AddLine({xx-1.5f*s,y+h*.5f-s},{xx+1.5f*s,y+h*.5f+s},IM_COL32(157,163,149,255),s);
  }
}
}
void mobile_theme_panel(ImVec2 p, ImVec2 size,float s) {
  auto* d=ImGui::GetWindowDrawList();plate(d,p,size,s);
  d->AddRectFilled({p.x+7*s,p.y+13*s},{p.x+size.x-7*s,p.y+size.y-11*s},IM_COL32(0,23,21,255));
  d->AddRect({p.x+7*s,p.y+13*s},{p.x+size.x-7*s,p.y+size.y-11*s},IM_COL32(21,39,31,255),0,0,2*s);
  plate(d,{p.x-3*s,p.y-4*s},{38*s,15*s},s);
  for(int i=0;i<6;i++) {
    float xx=p.x+size.x-62*s+i*7*s;
    d->AddLine({xx,p.y-2*s},{xx,p.y+8*s},IM_COL32(199,207,189,255),2*s);
    d->AddLine({xx+2*s,p.y-2*s},{xx+2*s,p.y+8*s},IM_COL32(32,38,32,255),s);
  }
}
void mobile_theme_frame(ImVec2 p, ImVec2 size,float s) {
  auto* d=ImGui::GetWindowDrawList();float x=p.x,y=p.y,w=size.x,h=size.y;
  d->AddRectFilled(p,{x+w,y+h},IM_COL32(1,18,5,255));
  for(float yy=y;yy<y+h;yy+=3*s)
    d->AddLine({x,yy},{x+w,yy},IM_COL32(28,58,28,190),s*.65f);
  for(float yy:{y,y+h-18*s}) {
    d->AddRectFilled({x,yy},{x+w,yy+18*s},IM_COL32(18,21,18,255));
    for(int i=0;i<4;i++)d->AddLine({x,yy+2*s+i*4*s},{x+w,yy+2*s+i*4*s},IM_COL32(69,76,66,255),s);
    plate(d,{x+w*.32f,yy},{w*.68f,18*s},s);
    for(int row=0;row<2;row++)for(int i=0;i<12;i++)
      d->AddCircleFilled({x+w*.46f+i*8*s+row*3*s,yy+5*s+row*8*s},2.3f*s,IM_COL32(28,33,28,255),10);
  }
  plate(d,{x,y+18*s},{w,41*s},s);
  d->AddRectFilled({x+25*s,y+24*s},{x+w-8*s,y+51*s},IM_COL32(0,14,0,255));
  d->AddRect({x+25*s,y+24*s},{x+w-8*s,y+51*s},IM_COL32(148,160,135,255),0,0,s);
}
void mobile_theme_header(const char*,float s) {
  auto* d=ImGui::GetWindowDrawList();auto p=ImGui::GetWindowPos();auto size=ImGui::GetWindowSize();
  const ImU32 green=IM_COL32(38,238,22,255);
  d->AddText({p.x+33*s,p.y+28*s},green,"P");
  ImVec2 star[10];
  for(int i=0;i<10;i++) {
    float angle=-1.5707963f+i*3.14159265f/5.f,r=(i%2?3.f:7.f)*s;
    star[i]={p.x+50*s+std::cos(angle)*r,p.y+37*s+std::sin(angle)*r};
  }
  d->AddConcavePolyFilled(star,10,green);
  d->AddText({p.x+59*s,p.y+28*s},green,"DA");
  ImVec2 b(p.x+size.x-94*s,p.y+37*s);
  d->AddCircleFilled(b,9*s,IM_COL32(171,32,20,255));
  d->AddCircle(b,9*s,IM_COL32(184,175,149,255),20,s);
  d->AddText({b.x-5*s,b.y-8*s},IM_COL32_WHITE,"B");
  d->AddText({b.x+14*s,b.y-8*s},IM_COL32_WHITE,"Cancel");
  ImGui::SetCursorScreenPos({p.x+24*s,p.y+83*s});
}
bool mobile_theme_action(const char* text,float width,float s,bool selected) {
  auto p=ImGui::GetCursorScreenPos();
  bool clicked=ImGui::InvisibleButton(text,{width,34*s},ImGuiButtonFlags_EnableNav);
  auto* d=ImGui::GetWindowDrawList();
  if(selected||ImGui::IsItemHovered()||ImGui::IsItemFocused()) {
    ImVec2 c(p.x+10*s,p.y+17*s);
    for(float r:{11.f,8.f,3.f})d->AddCircle(c,r*s,IM_COL32(69,204,46,255),24,s);
    d->AddLine({c.x-13*s,c.y},{c.x+13*s,c.y},IM_COL32(69,204,46,255),s);
  }
  d->AddText({p.x+31*s+s,p.y+7*s+s},IM_COL32(0,0,0,255),text);
  d->AddText({p.x+31*s,p.y+7*s},IM_COL32(245,247,235,255),text);
  float xx=p.x+31*s+ImGui::CalcTextSize(text).x+17*s,cy=p.y+17*s;
  d->AddTriangleFilled({xx-6*s,cy},{xx+6*s,cy-7*s},{xx+6*s,cy+7*s},IM_COL32(43,228,17,255));
  ImGui::SetCursorScreenPos({p.x,p.y+41*s});
  return clicked;
}
bool mobile_theme_choice(const char* label,const char* value,float width,float s) {
  auto p=ImGui::GetCursorScreenPos();
  bool clicked=ImGui::InvisibleButton(label,{width,32*s},ImGuiButtonFlags_EnableNav);
  auto* d=ImGui::GetWindowDrawList();
  if(ImGui::IsItemHovered()||ImGui::IsItemFocused())d->AddRectFilled(p,{p.x+width,p.y+30*s},IM_COL32(10,65,36,255));
  d->AddText({p.x+4*s,p.y+9*s},IM_COL32(59,218,51,255),label);
  float xx=p.x+width-ImGui::CalcTextSize(value).x-23*s;
  d->AddText({xx,p.y+9*s},IM_COL32(247,247,235,255),value);
  float right=p.x+width-9*s;
  d->AddTriangleFilled({right+4*s,p.y+18*s},{right-4*s,p.y+13*s},{right-4*s,p.y+23*s},IM_COL32(60,218,30,255));
  ImGui::SetCursorScreenPos({p.x,p.y+37*s});
  return clicked;
}
extern "C" void colosseum_android_configure_imgui() {
  ImGuiIO& io = ImGui::GetIO();
  // Bake at phone resolution before the renderer creates its atlas texture.
  // The menu then scales in logical display units rather than enlarging a tiny font.
  for (const char* path : {"/system/fonts/Roboto-Bold.ttf", "/system/fonts/RobotoCondensed-Bold.ttf", "/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf",
                           "/system/fonts/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"}) {
    FILE* file = std::fopen(path, "rb");
    if (!file) continue;
    std::fclose(file);
    ImFontConfig font_config;
#if defined(IMGUI_ENABLE_FREETYPE) && defined(__ANDROID__)
    // Modern Android exposes variable/regular Roboto, not a separate bold file.
    // Match the P*DA lettering without bundling a Nintendo or system font.
    font_config.FontBuilderFlags=ImGuiFreeTypeBuilderFlags_Bold;
#endif
    if (io.Fonts->AddFontFromFileTTF(path, 48.f, &font_config)) return;
  }
  ImFontConfig config;
  config.SizePixels = 48.f;
  io.Fonts->AddFontDefault(&config);
}
