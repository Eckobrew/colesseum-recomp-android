include(FetchContent)
include(ExternalProject)
# libjpeg-turbo requires its own top-level build. Fetch only its source here.
FetchContent_Declare(colosseum_jpeg
  GIT_REPOSITORY https://github.com/libjpeg-turbo/libjpeg-turbo.git
  GIT_TAG f29eda648547b36aa594c4116c7764a6c8a079b9
  SOURCE_SUBDIR source-only)
FetchContent_MakeAvailable(colosseum_jpeg)
set(_jpeg_binary "${CMAKE_BINARY_DIR}/colosseum-jpeg-build")
set(_jpeg_args -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=ON -DWITH_JAVA=OFF)
if(CMAKE_TOOLCHAIN_FILE)
  list(APPEND _jpeg_args "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
else()
  list(APPEND _jpeg_args "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}")
endif()
if(ANDROID)
  list(APPEND _jpeg_args "-DANDROID_ABI=${ANDROID_ABI}" "-DANDROID_PLATFORM=${ANDROID_PLATFORM}"
    "-DANDROID_STL=${ANDROID_STL}" -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON)
endif()
ExternalProject_Add(colosseum_jpeg_build
  SOURCE_DIR "${colosseum_jpeg_SOURCE_DIR}" BINARY_DIR "${_jpeg_binary}"
  DOWNLOAD_COMMAND "" UPDATE_COMMAND "" INSTALL_COMMAND ""
  CMAKE_ARGS ${_jpeg_args}
  # One nested compiler plus the outer build's two other workers stays at 3.
  BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --target turbojpeg-static --parallel 1
  BUILD_BYPRODUCTS "${_jpeg_binary}/${CMAKE_STATIC_LIBRARY_PREFIX}turbojpeg${CMAKE_STATIC_LIBRARY_SUFFIX}")
add_library(colosseum_turbojpeg STATIC IMPORTED GLOBAL)
set_target_properties(colosseum_turbojpeg PROPERTIES
  IMPORTED_LOCATION "${_jpeg_binary}/${CMAKE_STATIC_LIBRARY_PREFIX}turbojpeg${CMAKE_STATIC_LIBRARY_SUFFIX}")
add_dependencies(colosseum_turbojpeg colosseum_jpeg_build)
add_library(colosseum_thp STATIC thp_video.cpp)
target_include_directories(colosseum_thp PUBLIC "${CMAKE_CURRENT_LIST_DIR}/..")
target_include_directories(colosseum_thp PRIVATE "${colosseum_jpeg_SOURCE_DIR}")
target_link_libraries(colosseum_thp PUBLIC colosseum_turbojpeg)
