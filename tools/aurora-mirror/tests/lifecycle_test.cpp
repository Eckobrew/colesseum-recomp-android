#include "host_ui.h"
#include <SDL3/SDL.h>
#include <cassert>
#include <cstdint>
namespace { bool quit_requested = false; }
extern "C" void aurora_native_set_overlay(void (*)(bool), void (*)(uint8_t*, uint32_t, uint32_t)) {}
extern "C" void aurora_native_request_quit() { quit_requested = true; }
void audio_out_set_volume(float) {}
void event(Uint32 type) {
  SDL_Event value{};
  value.type = type;
  assert(SDL_PushEvent(&value));
}
int main() {
  assert(SDL_Init(SDL_INIT_EVENTS));
  host_ui_init(HostSettings{});
  host_ui_start();
  assert(!host_ui_menu_open() && !host_ui_backgrounded());
  event(SDL_EVENT_WILL_ENTER_BACKGROUND);
  assert(host_ui_backgrounded() && host_ui_menu_open());
  assert(host_ui_take_save_request());
  host_ui_set_menu(false);
  assert(host_ui_menu_open()); // Cannot resume guest execution while backgrounded.
  event(SDL_EVENT_DID_ENTER_FOREGROUND);
  assert(!host_ui_backgrounded() && !host_ui_menu_open());
  event(SDL_EVENT_WILL_ENTER_BACKGROUND);
  event(SDL_EVENT_DID_ENTER_FOREGROUND);
  assert(host_ui_menu_open()); // Ordinary resume retains the pause menu.
  event(SDL_EVENT_QUIT);
  assert(quit_requested);
  SDL_Quit();
}
