cmake_minimum_required(VERSION 3.24)
project(Inheritors VERSION 0.1 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The game's simulation: plain C, no SDL, so it builds and tests anywhere.
option(INH_BUILD_APP "Build the SDL app" ON)
if(ANDROID OR EMSCRIPTEN)
  set(tests_default OFF)
else()
  set(tests_default ON)
endif()
option(INH_BUILD_TESTS "Build the simulation tests" ${tests_default})

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set(INH_WARNINGS -Wall -Wextra -Wno-unused-parameter)
endif()

add_library(inh_core STATIC
  src/core/actions.c
  src/core/ai.c
  src/core/council.c
  src/core/data.c
  src/core/dynasty.c
  src/core/economy.c
  src/core/events.c
  src/core/game.c
  src/core/hex.c
  src/core/mapgen.c
  src/core/people_data.c
  src/core/rng.c
  src/core/terrain.c
  src/core/war.c
  src/core/units.c
  src/core/diplomacy.c
  src/core/court.c
  src/core/schemes.c
  src/core/clans.c
  src/core/weave.c
  src/core/contracts.c
  src/core/weaveplay.c
  src/core/undying.c
  src/core/mystery.c
)
target_include_directories(inh_core PUBLIC src/core)
target_compile_options(inh_core PRIVATE ${INH_WARNINGS})
if(NOT MSVC)
  target_link_libraries(inh_core PUBLIC m)
endif()

if(INH_BUILD_TESTS)
  enable_testing()
  add_executable(test_core tests/test_core.c tests/test_economy.c tests/test_dynasty.c tests/test_rivals.c tests/test_council.c tests/test_war.c tests/test_diplomacy.c tests/test_court.c tests/test_schemes.c tests/test_clans.c tests/test_weave.c tests/test_undying.c tests/test_balance.c tests/test_contracts.c tests/test_weaveplay.c tests/test_calendar.c)
  target_link_libraries(test_core PRIVATE inh_core)
  target_compile_options(test_core PRIVATE ${INH_WARNINGS})
  add_test(NAME core COMMAND test_core)
endif()

if(NOT INH_BUILD_APP)
  return()
endif()

# SDL3 and SDL3_ttf, built from source at pinned versions. To build from a
# local checkout instead, pass -DFETCHCONTENT_SOURCE_DIR_SDL3=... and
# -DFETCHCONTENT_SOURCE_DIR_SDL3_TTF=...
include(cmake/Deps.cmake)

set(APP_SOURCES
  src/app/main.c
  src/app/mapview.c
  src/app/portrait.c
  src/app/screens.c
  src/app/feel.c
  src/app/clock.c
  src/app/sfx.c
  src/app/ui.c
)

if(ANDROID)
  # SDLActivity loads the game from libmain.so.
  add_library(main SHARED ${APP_SOURCES})
  set(APP main)
else()
  add_executable(inheritors ${APP_SOURCES})
  set(APP inheritors)
endif()
target_include_directories(${APP} PRIVATE third_party/clay)
target_compile_options(${APP} PRIVATE ${INH_WARNINGS})
target_link_libraries(${APP} PRIVATE inh_core SDL3_ttf::SDL3_ttf SDL3::SDL3)

if(EMSCRIPTEN)
  set_target_properties(${APP} PROPERTIES SUFFIX ".html" OUTPUT_NAME "index")
  target_link_options(${APP} PRIVATE
    -sALLOW_MEMORY_GROWTH=1
    # Screens keep people lists on the stack: the 64 KB default is too little.
    -sSTACK_SIZE=1048576
    -lidbfs.js
    -sEXPORTED_RUNTIME_METHODS=UTF8ToString
    "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets"
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
  )
  set_property(TARGET ${APP} APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
  # What the page needs beside the build: the service worker, the manifest
  # and the icons, so the game installs and plays offline.
  add_custom_command(TARGET ${APP} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/web/sw.js"
      "${CMAKE_CURRENT_SOURCE_DIR}/web/manifest.webmanifest"
      "${CMAKE_CURRENT_SOURCE_DIR}/web/icon.svg"
      "${CMAKE_CURRENT_SOURCE_DIR}/web/icon-192.png"
      "${CMAKE_CURRENT_SOURCE_DIR}/web/icon-512.png"
      "$<TARGET_FILE_DIR:${APP}>")
elseif(NOT ANDROID)
  # Desktop: the assets sit next to the executable.
  add_custom_command(TARGET ${APP} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:${APP}>/assets")
endif()
