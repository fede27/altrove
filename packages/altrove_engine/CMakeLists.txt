# Host build of the native engine: unit tests and offline tools.
#   cmake -S packages/altrove_engine -B build/host -G "Visual Studio 17 2022"
#   cmake --build build/host --config Release && build/host/Release/altrove_tests.exe
cmake_minimum_required(VERSION 3.16)
project(altrove_host LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ALTROVE_HOST ON)
add_subdirectory(src)

add_executable(altrove_tests
  tests/test_main.cpp
  tests/test_rng.cpp
  tests/test_fft.cpp
  tests/test_param.cpp
  tests/test_nodes.cpp
  tests/test_graph.cpp
  tests/test_chrome_golden.cpp
  tests/test_world.cpp
  tests/test_bank.cpp
  tests/test_lofi.cpp
)
target_link_libraries(altrove_tests PRIVATE altrove_core)
target_compile_definitions(altrove_tests PRIVATE ALTROVE_GOLDEN_DIR="${CMAKE_CURRENT_LIST_DIR}/../../test_data/golden" ALTROVE_TOOLS_DIR="${CMAKE_CURRENT_LIST_DIR}/../../tools")
if (MSVC)
  target_compile_options(altrove_tests PRIVATE /utf-8 /fp:precise)
endif()

add_executable(altrove_bench tools/bench.cpp)
target_link_libraries(altrove_bench PRIVATE altrove_core)
if (MSVC)
  target_compile_options(altrove_bench PRIVATE /utf-8)
endif()

add_executable(altrove_render tools/render.cpp)
target_link_libraries(altrove_render PRIVATE altrove_core)
if (MSVC)
  target_compile_options(altrove_render PRIVATE /utf-8)
endif()
