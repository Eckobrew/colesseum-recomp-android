include(FetchContent)
# Official SoundTouch 2.3.3, pinned to its release commit. Float samples on all
# platforms; static linkage keeps Android packaging self-contained.
set(SOUNDSTRETCH OFF CACHE BOOL "" FORCE)
set(SOUNDTOUCH_DLL OFF CACHE BOOL "" FORCE)
set(INTEGER_SAMPLES OFF CACHE BOOL "" FORCE)
set(OPENMP OFF CACHE BOOL "" FORCE)
FetchContent_Declare(colosseum_soundtouch
  GIT_REPOSITORY https://codeberg.org/soundtouch/soundtouch.git
  GIT_TAG e83424d5928ab8513d2d082779c275765dee31b9)
FetchContent_MakeAvailable(colosseum_soundtouch)
