#include "touch_overlay.h"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <cassert>
namespace { bool menu=false; }
bool host_ui_menu_open() { return menu; }
void host_ui_set_menu(bool value) { menu=value; }
void finger(Uint32 type, SDL_FingerID id, float x, float y) {
  SDL_Event event{}; event.type=type; event.tfinger.touchID=1;
  event.tfinger.fingerID=id; event.tfinger.x=x; event.tfinger.y=y;
  assert(SDL_PushEvent(&event));
}
void frame(bool paused=false) {
  ImGui::NewFrame(); touch_overlay_draw(paused); ImGui::Render();
}
int main() {
  assert(SDL_Init(SDL_INIT_EVENTS|SDL_INIT_GAMEPAD));
  ImGui::CreateContext(); auto& io=ImGui::GetIO();
  io.IniFilename=nullptr; io.DisplaySize=ImVec2(1280,720); io.DeltaTime=1.f/60;
  unsigned char* pixels; int width,height;
  io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
  touch_overlay_init(1,.5f); frame();
  finger(SDL_EVENT_FINGER_DOWN,1,.89f,.68f); frame();
  assert(touch_overlay_read().buttons==0x100);
  finger(SDL_EVENT_FINGER_DOWN,2,.13f,.69f);
  finger(SDL_EVENT_FINGER_MOTION,2,.18f,.60f); frame();
  auto pad=touch_overlay_read(); assert(pad.buttons==0x100 && pad.stick_x>128 && pad.stick_y>128);
  finger(SDL_EVENT_FINGER_UP,1,.89f,.68f); frame();
  pad=touch_overlay_read(); assert(pad.buttons==0 && pad.stick_x>128);
  SDL_Event background{}; background.type=SDL_EVENT_WILL_ENTER_BACKGROUND;
  assert(SDL_PushEvent(&background)); frame();
  assert(touch_overlay_read().stick_x==128);
  finger(SDL_EVENT_FINGER_DOWN,3,.89f,.68f); frame(true);
  assert(touch_overlay_read().buttons==0);
  touch_overlay_configure(2,.5f); frame();
  finger(SDL_EVENT_FINGER_DOWN,4,.89f,.68f); frame();
  assert(touch_overlay_read().buttons==0);
  finger(SDL_EVENT_FINGER_DOWN,5,.48f,.12f); assert(menu);
  finger(SDL_EVENT_FINGER_DOWN,6,.48f,.12f); assert(menu); // Hidden control must not close the pause menu.
  ImGui::DestroyContext(); SDL_Quit();
}
