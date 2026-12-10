# libaltrove: the native engine (see docs/ARCHITECTURE.md).
# Android builds it through the plugin's Gradle file (Oboe comes from Prefab); host builds
# (tests, offline tools) include it from packages/altrove_engine/CMakeLists.txt.
cmake_minimum_required(VERSION 3.10)

project(altrove_engine_library VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ALTROVE_CORE_SOURCES
  core/json.cpp
  wa/param.cpp
  wa/fft.cpp
  wa/periodic_wave.cpp
  wa/compressor.cpp
  wa/convolver_engine.cpp
  wa/nodes.cpp
  wa/context.cpp
  world/state.cpp
  world/world.cpp
  world/world_envs.cpp
  world/world_lofi.cpp
  world/lofi_bank.cpp
  engine/engine.cpp
  engine/worker.cpp
  io/oboe_output.cpp
)
list(TRANSFORM ALTROVE_CORE_SOURCES PREPEND "${CMAKE_CURRENT_LIST_DIR}/")

add_library(altrove_core STATIC ${ALTROVE_CORE_SOURCES})
find_package(Threads REQUIRED)
target_link_libraries(altrove_core PUBLIC Threads::Threads)
target_include_directories(altrove_core PUBLIC "${CMAKE_CURRENT_LIST_DIR}")
set_target_properties(altrove_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if (MSVC)
  target_compile_options(altrove_core PRIVATE /W4 /wd4244 /wd4267 /wd4305 /fp:precise /utf-8)
else()
  # No -ffast-math: NaN checks and JS-exact arithmetic depend on IEEE semantics.
  target_compile_options(altrove_core PRIVATE -Wall -Wextra -O2 -fno-fast-math)
endif()

if (ANDROID AND NOT ALTROVE_HOST)
  find_package(oboe REQUIRED CONFIG)
  target_link_libraries(altrove_core PUBLIC oboe::oboe log)
  target_compile_definitions(altrove_core PUBLIC ALTROVE_WITH_OBOE)
endif()

if (NOT ALTROVE_HOST)
  add_library(altrove_engine SHARED "${CMAKE_CURRENT_LIST_DIR}/bridge/api.cpp")
  target_link_libraries(altrove_engine PRIVATE altrove_core)
  set_target_properties(altrove_engine PROPERTIES OUTPUT_NAME "altrove_engine")
  target_compile_definitions(altrove_engine PUBLIC DART_SHARED_LIB)
  if (ANDROID)
    # Support Android 15 16k page size
    target_link_options(altrove_engine PRIVATE "-Wl,-z,max-page-size=16384")
  endif()
endif()
