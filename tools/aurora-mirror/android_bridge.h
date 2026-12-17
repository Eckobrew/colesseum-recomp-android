#pragma once
#include <string>
#include <cstdint>
void android_bridge_init_logging();
std::string android_bridge_external_files_dir();
std::string android_bridge_pick_iso();
bool android_bridge_uri_readable(const std::string& uri);
void android_bridge_request_iso();
std::string android_bridge_take_iso();

bool android_bridge_has_iso();

std::string android_bridge_prepare_bundled_disc();

bool android_bridge_disc_is_bundled();

void android_bridge_finish_startup();

void android_bridge_startup_progress(const char* message, int percent);
// Implemented by the tracked Aurora Android patch.
extern "C" uint32_t colosseum_aurora_pending_pipelines();
extern "C" void colosseum_aurora_flush_pipeline_cache();
