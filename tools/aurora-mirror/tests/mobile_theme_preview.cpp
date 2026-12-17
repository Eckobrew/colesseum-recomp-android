// Render the production theme with SDL's software renderer; no game or emulator.
#include "mobile_theme.h"
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>

void check(bool ok) { if (!ok) throw std::runtime_error(SDL_GetError()); }
int main(int argc, char** argv) {
  try {
    check(SDL_Init(SDL_INIT_EVENTS));
    SDL_Surface* surface = SDL_CreateSurface(1560, 720, SDL_PIXELFORMAT_RGBA8888);
    check(surface != nullptr);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    check(renderer != nullptr);
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1560,720);
    io.DeltaTime = 1.f/60.f;
    colosseum_android_configure_imgui();
    check(ImGui_ImplSDLRenderer3_Init(renderer));
    // Let ImGui settle its scrollbars before capturing the second frame.
    for (int frame=0; frame<2; ++frame) {
      ImGui_ImplSDLRenderer3_NewFrame();
      ImGui::NewFrame();
      const float scale = 2.f;
      const float font_scale = 16.f * scale / ImGui::GetFontSize();
      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(8*scale,16*scale));
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(8*scale,8*scale));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(12*scale,12*scale));
      ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,32*scale);
      mobile_theme_push(scale);
      ImGui::SetNextWindowPos(ImVec2(780,360),ImGuiCond_Always,ImVec2(.5f,.5f));
      ImGui::SetNextWindowSize(ImVec2(1528,706),ImGuiCond_Always);
      ImGui::Begin("Paused",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|
                    ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
      ImGui::SetWindowFontScale(font_scale);
      mobile_theme_frame(ImGui::GetWindowPos(),ImGui::GetWindowSize(),scale);
      mobile_theme_header("PAUSED / SETTINGS",scale);
      const float nav=470;
      mobile_theme_action("Resume",nav,scale);
      mobile_theme_action("Display",nav,scale,true);
      mobile_theme_action("Sound",nav,scale);
      mobile_theme_action("Controls",nav,scale);
      mobile_theme_action("Save settings",nav,scale);
      mobile_theme_action("Quit",nav,scale);
      ImVec2 p(624,166),size(886,476);
      mobile_theme_panel(p,size,scale);
      ImGui::SetCursorScreenPos({p.x+42,p.y+52});
      mobile_theme_choice("Aspect ratio","Auto (screen)",size.x-84,scale);
      mobile_theme_choice("Frame rate","Native",size.x-84,scale);
      mobile_theme_choice("HD text","On",size.x-84,scale);
      ImGui::SetCursorScreenPos({p.x+42,p.y+330});
      ImGui::TextUnformatted("Auto widens the view to your screen.");
      ImGui::SetCursorScreenPos({p.x+42,p.y+374});
      ImGui::TextUnformatted("Game speed stays normal.");
      ImGui::End();
      mobile_theme_pop();
      ImGui::PopStyleVar(4);
      ImGui::Render();
      check(SDL_SetRenderDrawColor(renderer,14,22,17,255));
      check(SDL_RenderClear(renderer));
      ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(),renderer);
      check(SDL_RenderPresent(renderer));
    }
    const char* destination=argc>1?argv[1]:"mobile-theme-preview.bmp";
    check(SDL_SaveBMP(surface,destination));
    std::printf("Rendered UI theme preview: %s\n",destination);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    SDL_Quit();
    return 0;
  } catch (const std::exception& error) { std::fprintf(stderr,"%s\n",error.what()); return 1; }
}
