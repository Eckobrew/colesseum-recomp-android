// Colosseum P*DA layout: angular gunmetal hardware, dark scanline LCD, green cursor.
#include "mobile_theme.h"
#include <cstdio>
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
void mobile_theme_frame(ImVec2 p, ImVec2 size, float scale) {
  auto* draw = ImGui::GetWindowDrawList();
  const float x=p.x, y=p.y, w=size.x, h=size.y, metal=18*scale;
  draw->AddRectFilled(p,ImVec2(x+w,y+h),IM_COL32(2,19,6,255));
  for(float line=y+metal;line<y+h-metal;line+=3*scale)
    draw->AddLine(ImVec2(x+metal,line),ImVec2(x+w-metal,line),IM_COL32(29,58,28,180),scale);
  // Bevelled hardware surrounds the LCD, with the clipped corners of the P*DA.
  auto plate=[&](float top,float height) {
    ImVec2 points[]={{x,top+12*scale},{x+12*scale,top},{x+w-12*scale,top},
      {x+w,top+12*scale},{x+w,top+height},{x,top+height}};
    draw->AddConvexPolyFilled(points,6,IM_COL32(91,94,86,255));
    draw->AddPolyline(points,6,IM_COL32(162,164,150,255),ImDrawFlags_Closed,2*scale);
    for(float sx : {x+10*scale,x+w-10*scale}) {
      draw->AddCircleFilled(ImVec2(sx,top+height*.6f),3*scale,IM_COL32(38,40,35,255));
      draw->AddLine(ImVec2(sx-2*scale,top+height*.6f),ImVec2(sx+2*scale,top+height*.6f),
        IM_COL32(128,132,119,255),scale);
    }
    for(float vx=x+w*.52f;vx<x+w*.70f;vx+=9*scale)
      draw->AddRectFilled(ImVec2(vx,top+4*scale),ImVec2(vx+4*scale,top+9*scale),IM_COL32(31,34,29,255));
  };
  plate(y,metal); plate(y+h-metal,metal);
  draw->AddRect(p,ImVec2(x+w,y+h),IM_COL32(115,118,105,255),0,0,2*scale);
}
void mobile_theme_header(const char*, float scale) {
  auto* draw = ImGui::GetWindowDrawList();
  const ImVec2 p=ImGui::GetCursorScreenPos();
  const float width=ImGui::GetContentRegionAvail().x;
  draw->AddRectFilled(p,ImVec2(p.x+width,p.y+38*scale),IM_COL32(3,20,3,255));
  draw->AddRect(p,ImVec2(p.x+width,p.y+38*scale),IM_COL32(134,141,119,255),0,0,2*scale);
  ImGui::SetCursorScreenPos(ImVec2(p.x+8*scale,p.y+6*scale));
  ImGui::TextColored(ImVec4(.2f,.95f,.06f,1),"P*DA");
  ImGui::SetCursorScreenPos(ImVec2(p.x+width-105*scale,p.y+6*scale));
  ImGui::TextColored(ImVec4(1,.25f,.2f,1),"B"); ImGui::SameLine(); ImGui::TextUnformatted("Cancel");
  ImGui::SetCursorScreenPos(ImVec2(p.x,p.y+58*scale));
}
bool mobile_theme_action(const char* text,float width,float scale,bool selected) {
  const ImVec2 p=ImGui::GetCursorScreenPos();
  bool clicked=ImGui::InvisibleButton(text,ImVec2(width,48*scale),ImGuiButtonFlags_EnableNav);
  auto* draw=ImGui::GetWindowDrawList();
  if(selected||ImGui::IsItemHovered()||ImGui::IsItemFocused()) {
    const ImVec2 c(p.x+16*scale,p.y+24*scale);
    for(float radius : {12.f,8.f,3.f}) draw->AddCircle(c,radius*scale,IM_COL32(60,225,32,255),24,scale);
  }
  draw->AddText(ImVec2(p.x+40*scale,p.y+14*scale),IM_COL32(245,245,235,255),text);
  const float right=p.x+width-10*scale,cy=p.y+24*scale;
  draw->AddTriangleFilled(ImVec2(right-12*scale,cy),ImVec2(right,cy-9*scale),
    ImVec2(right,cy+9*scale),IM_COL32(60,230,20,255));
  return clicked;
}
extern "C" void colosseum_android_configure_imgui() {
  ImGuiIO& io = ImGui::GetIO();
  // Bake at phone resolution before the renderer creates its atlas texture.
  // The menu then scales in logical display units rather than enlarging a tiny font.
  for (const char* path : {"/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf",
                           "/system/fonts/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"}) {
    FILE* file = std::fopen(path, "rb");
    if (!file) continue;
    std::fclose(file);
    if (io.Fonts->AddFontFromFileTTF(path, 48.f)) return;
  }
  ImFontConfig config;
  config.SizePixels = 48.f;
  io.Fonts->AddFontDefault(&config);
}
