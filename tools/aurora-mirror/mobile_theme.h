#pragma once
#include <imgui.h>
void mobile_theme_push(float scale);
void mobile_theme_pop();
void mobile_theme_frame(ImVec2 position, ImVec2 size, float scale);
void mobile_theme_header(const char* title, float scale);
extern "C" void colosseum_android_configure_imgui();

bool mobile_theme_action(const char* text, float width, float scale, bool selected=false);

void mobile_theme_panel(ImVec2 position, ImVec2 size, float scale);
bool mobile_theme_choice(const char* label,const char* value,float width,float scale);
