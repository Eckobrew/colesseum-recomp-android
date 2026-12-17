// colosseum-standalone's window handling and pause menu (see host_ui.h).
#include "host_ui.h"

#include "audio_out.h"
#ifdef __ANDROID__
#include "touch_overlay.h"
#include "mobile_theme.h"
#include "android_bridge.h"
#endif

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" {
void aurora_native_set_overlay(void (*draw)(bool imgui_frame),
                               void (*snap)(uint8_t* rgb, uint32_t width, uint32_t height));
void aurora_native_request_quit();
}

namespace {

std::atomic<bool> g_menu_open{false};
std::atomic<bool> g_backgrounded{false};
std::atomic<bool> g_toggle_fullscreen{false};
std::atomic<bool> g_save_requested{false};
std::atomic<int> g_saved_state{0};  // 0 none, 1 saved, -1 failed
std::atomic<bool> g_fullscreen{false};
std::atomic<int> g_window_width{1280}, g_window_height{960};
std::atomic<int> g_volume{100};
std::atomic<bool> g_pause_on_focus_loss{false};
std::atomic<int> g_aspect{2};  // 0 4:3, 1 16:9, 2 auto
std::atomic<bool> g_hd_text{false};
std::atomic<bool> g_stretch_movies{false};
std::atomic<int> g_frame_rate{0}, g_display_rate{60};
constexpr const char* kFrameRates[] = {"native", "60", "120", "display"};
std::atomic<float> g_window_aspect{4.0f / 3.0f};
constexpr const char* kAspectNames[] = {"4:3", "16:9", "auto"};
bool g_start_fullscreen = false;  // render thread from here down

SDL_Window* game_window() {
  int count = 0;
  SDL_Window** windows = SDL_GetWindows(&count);
  SDL_Window* window = windows && count > 0 ? windows[0] : nullptr;
  SDL_free(windows);
  return window;
}

// Render thread, inside SDL's event pump.
bool SDLCALL event_watch(void*, SDL_Event* event) {
  switch (event->type) {
  case SDL_EVENT_KEY_DOWN:
    if (event->key.repeat)
      break;
    if ((event->key.scancode == SDL_SCANCODE_ESCAPE || event->key.scancode == SDL_SCANCODE_AC_BACK))
      g_menu_open = !g_menu_open;
    else if (event->key.scancode == SDL_SCANCODE_F11 ||
             ((event->key.scancode == SDL_SCANCODE_RETURN || event->key.scancode == SDL_SCANCODE_KP_ENTER) &&
              (event->key.mod & SDL_KMOD_ALT)))
      g_toggle_fullscreen = true;
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    if (event->gbutton.button == SDL_GAMEPAD_BUTTON_BACK)
      g_menu_open = !g_menu_open;
    else if (event->gbutton.button == SDL_GAMEPAD_BUTTON_EAST && g_menu_open)
      g_menu_open = false;  // B backs out of the menu
    break;
  case SDL_EVENT_WILL_ENTER_BACKGROUND:
    g_backgrounded = true;
    g_menu_open = true;
    g_save_requested = true;
    break;
  case SDL_EVENT_DID_ENTER_FOREGROUND:
    g_backgrounded = false;
    break;
  case SDL_EVENT_QUIT:
    aurora_native_request_quit();
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    if (g_pause_on_focus_loss)
      g_menu_open = true;
    break;
  default:
    break;
  }
  return true;
}

// What the menu drew in its last frame, for snapshots (render thread).
struct DrawCopy {
  std::vector<ImDrawVert> vertices;
  std::vector<ImDrawIdx> indices;
  std::vector<ImDrawCmd> commands;
  ImVec2 display{};
  bool valid = false;
} g_copy;

void copy_draw_list(const ImDrawList* list) {
  g_copy.vertices.assign(list->VtxBuffer.Data, list->VtxBuffer.Data + list->VtxBuffer.Size);
  g_copy.indices.assign(list->IdxBuffer.Data, list->IdxBuffer.Data + list->IdxBuffer.Size);
  g_copy.commands.assign(list->CmdBuffer.Data, list->CmdBuffer.Data + list->CmdBuffer.Size);
  g_copy.display = ImGui::GetIO().DisplaySize;
  g_copy.valid = true;
}


#ifdef __ANDROID__
void draw_mobile_menu(bool just_opened) {
  auto& io=ImGui::GetIO();
  // The P*DA is a fixed composition, scaled to the available landscape canvas.
  const float scale=io.DisplaySize.y/360.f;
  static int page=0;
  mobile_theme_push(scale);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(6*scale,7*scale));
  ImGui::SetNextWindowPos({0,0},ImGuiCond_Always);
  ImGui::SetNextWindowSize(io.DisplaySize,ImGuiCond_Always);
  if(just_opened)ImGui::SetNextWindowFocus();
  ImGui::Begin("PDA",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|
    ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar);
  ImGui::SetWindowFontScale(16.f*scale/ImGui::GetFontSize());
  mobile_theme_frame({0,0},io.DisplaySize,scale);
  mobile_theme_header("PDA",scale);
  const ImVec2 nav_start=ImGui::GetCursorScreenPos();
  ImGui::SetCursorScreenPos({io.DisplaySize.x-110*scale,24*scale});
  if(ImGui::InvisibleButton("Cancel",{100*scale,28*scale},ImGuiButtonFlags_EnableNav))g_menu_open=false;
  ImGui::SetCursorScreenPos(nav_start);
  const float nav=io.DisplaySize.x*.35f-36*scale;
  if(mobile_theme_action("Resume",nav,scale))g_menu_open=false;
  if(just_opened)ImGui::SetItemDefaultFocus();
  if(mobile_theme_action("Display",nav,scale,page==0))page=0;
  if(mobile_theme_action("Sound",nav,scale,page==1))page=1;
  if(mobile_theme_action("Controls",nav,scale,page==2))page=2;
  if(mobile_theme_action("Save settings",nav,scale)){g_saved_state=0;g_save_requested=true;}
  if(mobile_theme_action("Quit",nav,scale)){g_menu_open=false;aurora_native_request_quit();}
  ImVec2 panel(io.DisplaySize.x*.40f,83*scale);
  ImVec2 size(io.DisplaySize.x-panel.x-25*scale,238*scale);
  mobile_theme_panel(panel,size,scale);
  ImGui::SetCursorScreenPos({panel.x+21*scale,panel.y+26*scale});
  auto* draw=ImGui::GetWindowDrawList();
  draw->PushClipRect({panel.x+8*scale,panel.y+14*scale},
                     {panel.x+size.x-8*scale,panel.y+size.y-11*scale},true);
  ImGui::PushTextWrapPos(panel.x+size.x-21*scale);
  const float width=size.x-42*scale;
  bool changed=false;
  if(page==0) {
    const char* aspects[]={"4:3","16:9","Auto (screen)"};int aspect=g_aspect;
    if(mobile_theme_choice("Aspect ratio",aspects[std::clamp(aspect,0,2)],width,scale)){g_aspect=(aspect+1)%3;changed=true;}
    const char* rates[]={"Native","60","120","Display"};int rate=g_frame_rate;
    if(mobile_theme_choice("Frame rate",rates[std::clamp(rate,0,3)],width,scale)){g_frame_rate=(rate+1)%4;changed=true;}
    if(mobile_theme_choice("HD text",g_hd_text?"On":"Off",width,scale)){g_hd_text=!g_hd_text;changed=true;}
    if(mobile_theme_choice("Movies",g_stretch_movies?"Stretch to screen":"Original (4:3)",width,scale)){g_stretch_movies=!g_stretch_movies;changed=true;}
    ImGui::TextWrapped(g_stretch_movies?"Movie stretch fills the screen and changes proportions.":"Auto widens gameplay. Movies keep their original proportions.");
  } else if(page==1) {
    char value[24];std::snprintf(value,sizeof(value),"%d%%",g_volume.load());
    if(mobile_theme_choice("Volume",value,width,scale)){
      g_volume=(g_volume+10)%110;audio_out_set_volume(float(g_volume)/100.f);changed=true;
    }
    if(mobile_theme_choice("Pause on focus loss",g_pause_on_focus_loss?"On":"Off",width,scale)){
      g_pause_on_focus_loss=!g_pause_on_focus_loss;changed=true;
    }
    ImGui::TextWrapped("Tap a setting or press A to change it.");
  } else {
    const char* modes[]={"Auto","On","Off"};int mode=touch_overlay_mode();float alpha=touch_overlay_opacity();
    if(mobile_theme_choice("Touch controls",modes[std::clamp(mode,0,2)],width,scale)){
      touch_overlay_configure((mode+1)%3,alpha);changed=true;
    }
    char value[24];std::snprintf(value,sizeof(value),"%d%%",int(alpha*100+.5f));
    if(mobile_theme_choice("Opacity",value,width,scale)){
      touch_overlay_configure(mode,alpha>=.95f?.15f:std::min(1.f,alpha+.10f));changed=true;
    }
    if(!android_bridge_disc_is_bundled()&&mobile_theme_choice("Disc image","Choose",width,scale))android_bridge_request_iso();
    ImGui::TextWrapped("Auto hides touch controls when a gamepad is connected.");
  }
  if(changed){g_saved_state=0;g_save_requested=true;}
  ImGui::PopTextWrapPos();draw->PopClipRect();
  ImGui::SetCursorScreenPos({30*scale,327*scale});
  const int saved=g_saved_state;
  ImGui::TextUnformatted(saved>0?"Settings saved":saved<0?"Could not save settings":"A: change    B: resume");
  copy_draw_list(ImGui::GetWindowDrawList());
  ImGui::End();ImGui::PopStyleVar(2);mobile_theme_pop();
}
#endif

void draw_menu(bool just_opened) {
#ifdef __ANDROID__
  draw_mobile_menu(just_opened);
#else
  ImGuiIO& io = ImGui::GetIO();
  const float scale = std::max(1.0f, io.DisplaySize.y / 600.0f);
  ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 150));
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always,
                          ImVec2(0.5f, 0.5f));
  if (just_opened)
    ImGui::SetNextWindowFocus();
  ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
  flags |= ImGuiWindowFlags_AlwaysAutoResize;
  ImGui::Begin("Paused", nullptr, flags);
  ImGui::SetWindowFontScale(scale);
  const float width = 260.0f * scale;
  if (ImGui::Button("Resume", ImVec2(width, 0)))
    g_menu_open = false;
  if (just_opened)
    ImGui::SetItemDefaultFocus();
  bool fullscreen = g_fullscreen;
  if (ImGui::Checkbox("Fullscreen  (F11, Alt+Enter)", &fullscreen))
    g_toggle_fullscreen = true;
  int volume = g_volume;
  ImGui::SetNextItemWidth(width * 0.7f);
  if (ImGui::SliderInt("Volume", &volume, 0, 100, "%d%%")) {
    g_volume = volume;
    audio_out_set_volume(float(volume) / 100.0f);
  }
  bool focus = g_pause_on_focus_loss;
  const char* focus_label = "Pause when the window loses focus";
  if (ImGui::Checkbox(focus_label, &focus))
    g_pause_on_focus_loss = focus;
  // Hor+ widescreen: 16:9, or the window's own shape (21:9 on an ultrawide).
  int aspect = g_aspect;
  ImGui::SetNextItemWidth(width * 0.7f);
  const char* aspect_options = "4:3\0" "16:9\0" "Auto (window)\0";
  if (ImGui::Combo("Aspect ratio", &aspect, aspect_options))
    g_aspect = aspect;
  int rate = g_frame_rate;
  ImGui::SetNextItemWidth(width * 0.7f);
  if (ImGui::Combo("Frame rate", &rate, "Native\0" "60\0" "120\0" "Display (up to 240)\0"))
    g_frame_rate = rate;
  ImGui::TextDisabled("Guest timing stays 59.94 Hz");
  bool hd_text = g_hd_text;
  if (ImGui::Checkbox("HD text", &hd_text))
    g_hd_text = hd_text;
  if (ImGui::Button("Save settings", ImVec2(width, 0))) {
    g_saved_state = 0;
    g_save_requested = true;
  }
  if (const int saved = g_saved_state; saved != 0) {
    ImGui::SameLine();
    ImGui::TextUnformatted(saved > 0 ? "Saved" : "Could not save");
  }
  if (ImGui::Button("Quit", ImVec2(width, 0))) {
    g_menu_open = false;
    aurora_native_request_quit();
  }
  ImGui::Spacing();
  ImGui::TextDisabled("Esc / Back: resume");
  copy_draw_list(ImGui::GetWindowDrawList());
  ImGui::End();
#endif
}

// Render thread, before each present.
void overlay_draw(bool imgui_frame) {
  static bool first = true, was_open = false;
  SDL_Window* window = game_window();
  if (first && window) {
    first = false;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // nothing of ours to remember; keep Aurora's folder as it is
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    if (g_start_fullscreen)
      SDL_SetWindowFullscreen(window, true);
  }
  if (window && g_toggle_fullscreen.exchange(false))
    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
  if (window) {
    int pw = 0, ph = 0;
    if (SDL_GetWindowSizeInPixels(window, &pw, &ph) && pw > 0 && ph > 0)
      g_window_aspect = float(pw) / float(ph);
    if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)))
      if (mode->refresh_rate > 0)
        g_display_rate = int(std::round(mode->refresh_rate));
    const SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    g_fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    if (!(flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED))) {
      int w = 0, h = 0;
      if (SDL_GetWindowSize(window, &w, &h) && w >= 320 && h >= 240) {
        g_window_width = w;
        g_window_height = h;
      }
    }
  }
#ifdef __ANDROID__
  if (imgui_frame) touch_overlay_draw(g_menu_open);
  if (android_bridge_has_iso()) g_save_requested = true;
#endif
  g_copy.valid = false;
  const bool open = g_menu_open;
  if (open && imgui_frame)
    draw_menu(!was_open);
  was_open = open && imgui_frame;
}

// Paints the menu as ImGui drew it over a snapshot of the game image (which
// the window shows letterboxed): the overlay itself is drawn after the
// renderer's readback point. Render thread.
void overlay_snap(uint8_t* rgb, uint32_t width, uint32_t height) {
  if (!g_copy.valid || g_copy.display.x <= 0 || g_copy.display.y <= 0)
    return;
  const float s = std::min(g_copy.display.x / float(width), g_copy.display.y / float(height));
  const float ox = (g_copy.display.x - float(width) * s) * 0.5f;
  const float oy = (g_copy.display.y - float(height) * s) * 0.5f;
  for (uint32_t i = 0; i < width * height * 3; ++i)  // the background dim, alpha 150
    rgb[i] = uint8_t(rgb[i] * (255 - 150) / 255);
  unsigned char* tex = nullptr;
  int tw = 0, th = 0;
  ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&tex, &tw, &th);
  if (!tex)
    return;
  for (const ImDrawCmd& cmd : g_copy.commands) {
    if (cmd.UserCallback || cmd.ElemCount == 0)
      continue;
    const float cx0 = std::max(0.0f, (cmd.ClipRect.x - ox) / s), cy0 = std::max(0.0f, (cmd.ClipRect.y - oy) / s);
    const float cx1 = std::min(float(width), (cmd.ClipRect.z - ox) / s);
    const float cy1 = std::min(float(height), (cmd.ClipRect.w - oy) / s);
    for (uint32_t e = 0; e + 2 < cmd.ElemCount; e += 3) {
      const ImDrawVert* v[3];
      float x[3], y[3];
      for (int k = 0; k < 3; ++k) {
        v[k] = &g_copy.vertices[cmd.VtxOffset + g_copy.indices[cmd.IdxOffset + e + k]];
        x[k] = (v[k]->pos.x - ox) / s;
        y[k] = (v[k]->pos.y - oy) / s;
      }
      const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
      if (std::fabs(area) < 1e-6f)
        continue;
      const int px0 = int(std::max(cx0, std::floor(std::min({x[0], x[1], x[2]}))));
      const int py0 = int(std::max(cy0, std::floor(std::min({y[0], y[1], y[2]}))));
      const int px1 = int(std::min(cx1, std::ceil(std::max({x[0], x[1], x[2]}))));
      const int py1 = int(std::min(cy1, std::ceil(std::max({y[0], y[1], y[2]}))));
      for (int py = py0; py < py1; ++py) {
        for (int px = px0; px < px1; ++px) {
          const float fx = px + 0.5f, fy = py + 0.5f;
          const float w0 = ((x[1] - fx) * (y[2] - fy) - (x[2] - fx) * (y[1] - fy)) / area;
          const float w1 = ((x[2] - fx) * (y[0] - fy) - (x[0] - fx) * (y[2] - fy)) / area;
          const float w2 = 1.0f - w0 - w1;
          if (w0 < 0 || w1 < 0 || w2 < 0)
            continue;
          const float u = w0 * v[0]->uv.x + w1 * v[1]->uv.x + w2 * v[2]->uv.x;
          const float t = w0 * v[0]->uv.y + w1 * v[1]->uv.y + w2 * v[2]->uv.y;
          const int tx = std::clamp(int(u * tw), 0, tw - 1), ty = std::clamp(int(t * th), 0, th - 1);
          const unsigned char* texel = tex + (size_t(ty) * tw + tx) * 4;
          float color[4];
          for (int c = 0; c < 4; ++c)
            color[c] = (w0 * ((v[0]->col >> (8 * c)) & 0xFF) + w1 * ((v[1]->col >> (8 * c)) & 0xFF) +
                        w2 * ((v[2]->col >> (8 * c)) & 0xFF)) *
                       texel[c] / 255.0f;
          const float a = color[3] / 255.0f;
          uint8_t* dst = rgb + (size_t(py) * width + px) * 3;
          for (int c = 0; c < 3; ++c)
            dst[c] = uint8_t(std::clamp(dst[c] * (1.0f - a) + color[c] * a, 0.0f, 255.0f));
        }
      }
    }
  }
}

}  // namespace

void host_ui_init(const HostSettings& settings) {
#ifdef __ANDROID__
  touch_overlay_configure(settings.touch_controls, settings.touch_opacity);
#endif
  g_start_fullscreen = settings.fullscreen;
  g_fullscreen = settings.fullscreen;
  g_window_width = settings.window_width;
  g_window_height = settings.window_height;
  g_volume = settings.volume;
  g_pause_on_focus_loss = settings.pause_on_focus_loss;
  g_stretch_movies = settings.stretch_movies;
  g_aspect = settings.aspect == "4:3" ? 0 : settings.aspect == "16:9" ? 1 : 2;
  g_hd_text = settings.hd_text;
  g_frame_rate = settings.frame_rate == "60" ? 1 : settings.frame_rate == "120" ? 2 : settings.frame_rate == "display" ? 3 : 0;
  if (settings.window_height > 0)
    g_window_aspect = float(settings.window_width) / float(settings.window_height);
  aurora_native_set_overlay(overlay_draw, overlay_snap);
}

void host_ui_start() {
  SDL_AddEventWatch(event_watch, nullptr);
#ifdef __ANDROID__
  touch_overlay_init(touch_overlay_mode(), touch_overlay_opacity());
#endif
}

bool host_ui_menu_open() { return g_menu_open || g_backgrounded; }
bool host_ui_backgrounded() { return g_backgrounded; }
void host_ui_set_menu(bool open) { g_menu_open = open; }
bool host_ui_take_save_request() { return g_save_requested.exchange(false); }
void host_ui_saved(bool ok) { g_saved_state = ok ? 1 : -1; }

void host_ui_store(HostSettings* settings) {
#ifdef __ANDROID__
  settings->touch_controls=touch_overlay_mode(); settings->touch_opacity=touch_overlay_opacity();
  const std::string selected = android_bridge_take_iso();
  if (!selected.empty()) settings->iso = selected;
#endif
  settings->fullscreen = g_fullscreen;
  settings->window_width = g_window_width;
  settings->window_height = g_window_height;
  settings->volume = g_volume;
  settings->pause_on_focus_loss = g_pause_on_focus_loss;
  settings->stretch_movies = g_stretch_movies;
  settings->aspect = kAspectNames[std::clamp(g_aspect.load(), 0, 2)];
  settings->hd_text = g_hd_text;
  settings->frame_rate = kFrameRates[std::clamp(g_frame_rate.load(), 0, 3)];
}

int host_ui_frame_rate() {
  const int choice = g_frame_rate;
  return choice == 0 ? 0 : choice == 2 ? 120 : choice == 3 ? std::clamp(g_display_rate.load(), 60, 240) : 60;
}
int host_ui_aspect() { return g_aspect; }
bool host_ui_hd_text() { return g_hd_text; }
float host_ui_window_aspect() { return g_window_aspect; }

bool host_ui_stretch_movies() { return g_stretch_movies; }

void host_ui_apply_native_settings(const HostSettings& s) {
  g_volume=std::clamp(s.volume,0,100);audio_out_set_volume(float(g_volume)/100.f);
  g_aspect=s.aspect=="4:3"?0:s.aspect=="16:9"?1:2;
  g_frame_rate=s.frame_rate=="60"?1:s.frame_rate=="120"?2:s.frame_rate=="display"?3:0;
  g_hd_text=s.hd_text;g_stretch_movies=s.stretch_movies;g_pause_on_focus_loss=s.pause_on_focus_loss;
#ifdef __ANDROID__
  touch_overlay_configure(s.touch_controls,s.touch_opacity);
#endif
}
