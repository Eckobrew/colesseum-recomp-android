#include "touch_overlay.h"
#include "host_ui.h"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cfloat>
#include <map>
#include <mutex>
namespace {
std::mutex mutex;
struct Finger { float x, y; int control; };
std::map<std::pair<SDL_TouchID, SDL_FingerID>, Finger> fingers;
std::atomic<int> mode{0};
std::atomic<float> opacity{0.55f};
std::atomic<bool> active{false};
PadInput state;
struct Control { const char* label; float x, y, r; uint16_t bit; };
const Control controls[] = {
  {"",.13f,.69f,.125f,0}, {"C",.70f,.78f,.075f,0},
  {"A",.89f,.68f,.075f,0x100}, {"B",.80f,.80f,.058f,0x200},
  {"X",.95f,.51f,.055f,0x400}, {"Y",.82f,.50f,.055f,0x800},
  {"L",.09f,.12f,.065f,0x40}, {"R",.91f,.12f,.065f,0x20},
  {"Z",.77f,.17f,.055f,0x10}, {"Start",.60f,.13f,.055f,0x1000},
  {"Up",.32f,.66f,.042f,0x8}, {"Down",.32f,.86f,.042f,0x4},
  {"Left",.265f,.76f,.042f,0x1}, {"Right",.375f,.76f,.042f,0x2},
  {"P*DA",.48f,.12f,.055f,0}
};
float width=1280, height=720;
bool SDLCALL watch(void*, SDL_Event* e) {
  std::lock_guard lock(mutex);
  if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_WINDOW_FOCUS_LOST) { fingers.clear(); state = {}; return true; }
  if (e->type != SDL_EVENT_FINGER_DOWN && e->type != SDL_EVENT_FINGER_MOTION && e->type != SDL_EVENT_FINGER_UP && e->type != SDL_EVENT_FINGER_CANCELED) return true;
  const auto key = std::make_pair(e->tfinger.touchID, e->tfinger.fingerID);
  if (e->type == SDL_EVENT_FINGER_UP || e->type == SDL_EVENT_FINGER_CANCELED) fingers.erase(key);
  else if (e->type == SDL_EVENT_FINGER_DOWN) {
    // The pause button remains reachable with physical controllers or controls hidden.
    for (int i=int(std::size(controls))-1;i>=0;--i) {
      if (i != 14 && !active) continue;
      const auto& c=controls[i];
      float dx=(e->tfinger.x-c.x)*width, dy=(e->tfinger.y-c.y)*height;
      if (dx*dx+dy*dy <= c.r*c.r*height*height) {
        if (i==14) host_ui_set_menu(true);
        else fingers[key]={e->tfinger.x,e->tfinger.y,i};
        break;
      }
    }
  } else if (auto it=fingers.find(key);it!=fingers.end()) { it->second.x=e->tfinger.x; it->second.y=e->tfinger.y; }
  return true;
}
}
void touch_overlay_init(int m,float a) { touch_overlay_configure(m,a); SDL_AddEventWatch(watch,nullptr); }
void touch_overlay_configure(int m,float a) { mode=std::clamp(m,0,2); opacity=std::clamp(a,.15f,1.f); }
int touch_overlay_mode() { return mode; }
float touch_overlay_opacity() { return opacity; }
PadInput touch_overlay_read() { std::lock_guard lock(mutex); return state; }
void touch_overlay_draw(bool paused) {
  int count=0; auto* pads=SDL_GetGamepads(&count); SDL_free(pads);
  const bool show=!paused && mode!=2 && (mode==1 || count==0);
  active=show;
  std::lock_guard lock(mutex);
  auto& io=ImGui::GetIO(); width=io.DisplaySize.x; height=io.DisplaySize.y;
  state={}; if (!show) fingers.clear();
  for (const auto& [id,f]:fingers) {
    const auto& c=controls[f.control];
    if (f.control<2) {
      float x=(f.x-c.x)*width/(c.r*height), y=(c.y-f.y)/c.r;
      float length=std::sqrt(x*x+y*y);
      if (length<.15f) x=y=0; else { x/=std::max(1.f,length); y/=std::max(1.f,length); }
      auto axis=[](float a) { return uint8_t(std::clamp(int(128+a*100),0,255)); };
      if (f.control==0) { state.stick_x=axis(x); state.stick_y=axis(y); }
      else { state.c_x=axis(x); state.c_y=axis(y); }
    } else {
      // Sliding outside a button releases it; a stick retains its captured finger.
      const float dx=(f.x-c.x)*width, dy=(f.y-c.y)*height;
      if(dx*dx+dy*dy>c.r*c.r*height*height*1.8f) continue;
      state.buttons|=c.bit;
      if(c.bit==0x40) state.trigger_l=255;
      if(c.bit==0x20) state.trigger_r=255;
    }
  }
  auto* draw=ImGui::GetForegroundDrawList();
  for (int i=0;i<int(std::size(controls));++i) {
    if (i!=14 && !show) continue;
    if (paused) continue;
    const auto& c=controls[i]; ImVec2 center(c.x*width,c.y*height);
    const int alpha=int(opacity*255);
    // GameCube colours with a quieter neutral shell for the remaining controls.
    ImU32 color=i==2 ? IM_COL32(50,190,100,alpha) : i==3 ? IM_COL32(220,60,65,alpha) : i==1 ? IM_COL32(220,190,45,alpha) : i==8 ? IM_COL32(100,78,150,alpha) : i==14 ? IM_COL32(17,55,27,alpha) : IM_COL32(90,94,96,alpha);
    if(i==4||i==5||i==6||i==7||i==14) {
      draw->AddRectFilled({center.x-c.r*height,center.y-c.r*height*.57f},
        {center.x+c.r*height,center.y+c.r*height*.57f},color,c.r*height*.5f);
    } else draw->AddCircleFilled(center,c.r*height,color);
    if(i<4||i==8||i==9)draw->AddCircle(center,c.r*height,IM_COL32(190,194,188,alpha),0,std::max(1.0f,height*.002f));
    ImFont* font = ImGui::GetFont();
    float font_size = std::max(13.0f, height * .04f);
    const char* label=i==10?"^":i==11?"v":i==12?"<":i==13?">":c.label;
    ImVec2 text = font->CalcTextSizeA(font_size, FLT_MAX, 0, label);
    if (text.x > c.r * height * 1.8f) {
      font_size *= c.r * height * 1.8f / text.x;
      text = font->CalcTextSizeA(font_size, FLT_MAX, 0, label);
    }
    draw->AddText(font, font_size, ImVec2(center.x-text.x/2,center.y-text.y/2),
                  IM_COL32(255,255,255,alpha), label);
    if(i<2) {
      float x=((i==0?state.stick_x:state.c_x)-128)/100.f;
      float y=((i==0?state.stick_y:state.c_y)-128)/100.f;
      draw->AddCircleFilled(ImVec2(center.x+x*c.r*height,center.y-y*c.r*height),c.r*height*.28f,IM_COL32(240,240,240,alpha));
    }
  }
}
