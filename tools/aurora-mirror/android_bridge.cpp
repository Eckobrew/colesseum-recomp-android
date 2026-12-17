#include "android_bridge.h"
#include <SDL3/SDL.h>
#include <jni.h>
#include <android/log.h>
#include <unistd.h>
#include <cstdio>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <utility>
#include <atomic>
#include "host_ui.h"
namespace {
std::mutex mutex;
std::condition_variable cv;
bool pending = false;
std::string selection;
std::atomic_bool bundled_disc = false;
JNIEnv* env() { return static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv()); }
jobject activity() { return static_cast<jobject>(SDL_GetAndroidActivity()); }
std::string string_call(const char* name) {
  JNIEnv* e = env(); jobject a = activity(); if (!a) return {};
  jclass c = e->GetObjectClass(a);
  auto v = static_cast<jstring>(e->CallObjectMethod(a, e->GetMethodID(c, name, "()Ljava/lang/String;")));
  if (e->ExceptionCheck()) {
    e->ExceptionDescribe(); e->ExceptionClear();
    e->DeleteLocalRef(c); e->DeleteLocalRef(a);
    return "error: Could not prepare bundled game data. Check free storage and standalone.log.";
  }
  std::string result;
  if (v) { const char* text = e->GetStringUTFChars(v, nullptr); result = text; e->ReleaseStringUTFChars(v, text); e->DeleteLocalRef(v); }
  e->DeleteLocalRef(c); e->DeleteLocalRef(a); return result;
}
}
extern "C" JNIEXPORT void JNICALL Java_com_colosseum_recomp_ColosseumActivity_nativeDiscSelected(JNIEnv* e, jclass, jstring uri) {
  std::lock_guard lock(mutex);
  selection.clear();
  if (uri) { const char* text = e->GetStringUTFChars(uri, nullptr); selection = text; e->ReleaseStringUTFChars(uri, text); }
  pending = false; cv.notify_all();
}
void android_bridge_request_iso() {
  { std::lock_guard lock(mutex); if (pending) return; pending = true; selection.clear(); }
  JNIEnv* e = env(); jobject a = activity();
  if (!a) { std::lock_guard lock(mutex); pending = false; cv.notify_all(); return; }
  jclass c = e->GetObjectClass(a);
  e->CallVoidMethod(a, e->GetMethodID(c, "pickIsoUri", "()V"));
  if (e->ExceptionCheck()) {
    e->ExceptionDescribe(); e->ExceptionClear();
    std::lock_guard lock(mutex); pending = false; cv.notify_all();
  }
  e->DeleteLocalRef(c); e->DeleteLocalRef(a);
}
std::string android_bridge_pick_iso() {
  android_bridge_request_iso();
  std::unique_lock lock(mutex); cv.wait(lock, [] { return !pending; });
  return std::exchange(selection, {});
}
std::string android_bridge_take_iso() { std::lock_guard lock(mutex); return std::exchange(selection, {}); }
bool android_bridge_has_iso() { std::lock_guard lock(mutex); return !selection.empty(); }
std::string android_bridge_prepare_bundled_disc() {
  auto result = string_call("prepareBundledDisc");
  bundled_disc = !result.empty() && !result.starts_with("error:");
  return result;
}
bool android_bridge_disc_is_bundled() { return bundled_disc.load(); }
extern "C" JNIEXPORT void JNICALL Java_com_colosseum_recomp_ColosseumActivity_nativeTogglePause(JNIEnv*, jclass) {
  host_ui_set_menu(!host_ui_menu_open());
}
void android_bridge_finish_startup() {
  JNIEnv* e = env(); jobject a = activity(); if (!a) return;
  jclass c = e->GetObjectClass(a);
  e->CallVoidMethod(a, e->GetMethodID(c, "finishStartup", "()V"));
  if (e->ExceptionCheck()) { e->ExceptionDescribe(); e->ExceptionClear(); }
  e->DeleteLocalRef(c); e->DeleteLocalRef(a);
}
void android_bridge_startup_progress(const char* message, int percent) {
  JNIEnv* e = env(); jobject a = activity(); if (!a) return;
  jclass c = e->GetObjectClass(a); jstring text = e->NewStringUTF(message);
  e->CallVoidMethod(a, e->GetMethodID(c, "updateStartup", "(Ljava/lang/String;I)V"), text, percent);
  if (e->ExceptionCheck()) { e->ExceptionDescribe(); e->ExceptionClear(); }
  e->DeleteLocalRef(text); e->DeleteLocalRef(c); e->DeleteLocalRef(a);
}
std::string android_bridge_external_files_dir() { return string_call("getExternalFilesPath"); }
extern "C" FILE* colosseum_android_fopen_uri(const char* uri, const char* mode) {
  JNIEnv* e = env(); jobject a = activity(); if (!a) return nullptr;
  jclass c = e->GetObjectClass(a); jstring u = e->NewStringUTF(uri);
  int fd = e->CallIntMethod(a, e->GetMethodID(c, "openUriFd", "(Ljava/lang/String;)I"), u);
  e->DeleteLocalRef(u); e->DeleteLocalRef(c); e->DeleteLocalRef(a);
  if (fd < 0) return nullptr;
  // Disc access needs seeking; some cloud-backed document providers supply pipes.
  if (lseek(fd, 0, SEEK_CUR) < 0) { close(fd); return nullptr; }
  FILE* f = fdopen(fd, mode); if (!f) close(fd); return f;
}
bool android_bridge_uri_readable(const std::string& uri) {
  FILE* f = colosseum_android_fopen_uri(uri.c_str(), "rb"); if (!f) return false; fclose(f); return true;
}
void android_bridge_init_logging() {
  int descriptors[2]; if (pipe(descriptors)) return;
  fflush(nullptr); dup2(descriptors[1], STDOUT_FILENO); dup2(descriptors[1], STDERR_FILENO); close(descriptors[1]);
  setvbuf(stdout, nullptr, _IOLBF, 0); setvbuf(stderr, nullptr, _IOLBF, 0);
  const std::string log = android_bridge_external_files_dir() + "/standalone.log";
  std::thread([fd=descriptors[0], log] {
    FILE* input = fdopen(fd, "r"); FILE* output = fopen(log.c_str(), "a"); char line[2048];
    if (input) { while (fgets(line, sizeof(line), input)) { __android_log_write(ANDROID_LOG_INFO, "ColosseumRecomp", line); if (output) { fputs(line, output); fflush(output); } } fclose(input); }
    else close(fd);
    if (output) fclose(output);
  }).detach();
}
