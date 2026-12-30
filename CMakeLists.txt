cmake_minimum_required(VERSION 3.28)
project(StashBreakdown LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the shipped .asi must not need the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "" FORCE)
add_compile_options(/W4 /permissive- /utf-8)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

include(cmake/deps.cmake)

add_library(sb_mod STATIC
  src/core/money.cpp
  src/core/rows.cpp
  src/core/shape_path.cpp
  src/game/safe_mem.cpp
  src/game/image.cpp
  src/game/hookset.cpp
  src/game/widgets.cpp
  src/game/money_texts.cpp
  src/game/loot.cpp
  src/game/paint.cpp
  src/game/stash_hud.cpp
  src/game/icon_probe.cpp
  src/game/text_notes.cpp
  src/game/hud_scan.cpp
  src/game/mod.cpp
  src/plugin/log.cpp
  src/plugin/config.cpp)
target_include_directories(sb_mod PUBLIC src)
target_link_libraries(sb_mod PUBLIC minhook user32)

add_library(StashBreakdown SHARED src/plugin/dllmain.cpp)
target_link_libraries(StashBreakdown PRIVATE sb_mod)
set_target_properties(StashBreakdown PROPERTIES SUFFIX ".asi" PREFIX "")

enable_testing()
add_executable(sb_tests tests/image_test.cpp tests/hookset_test.cpp tests/addresses_test.cpp
  tests/shape_path_test.cpp tests/money_test.cpp tests/rows_test.cpp tests/config_test.cpp
  tests/money_texts_test.cpp tests/text_notes_test.cpp tests/hud_scan_test.cpp tests/loot_test.cpp tests/paint_test.cpp tests/stash_hud_test.cpp)
target_link_libraries(sb_tests PRIVATE sb_mod GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(sb_tests DISCOVERY_MODE PRE_TEST)
