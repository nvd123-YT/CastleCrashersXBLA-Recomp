# castle_crashers - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(castle_crashers LANGUAGES CXX)

# MSVC STL mutex ABI hazard: with VS2026-era headers std::mutex is
# constexpr-constructed and assumes the matching msvcp140.dll layout;
# loading an older redist msvcp140 makes mtx_do_lock access-violate on
# the first lock (observed in CI: rexapp g_state_mutex). The classic
# constructor is ABI-compatible across redist versions - use it on
# Windows for both this project and the SDK-from-source CI build.
if (WIN32)
  add_compile_definitions(_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
endif ()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.15.0 REQUIRED CONFIG)
endif ()
# CC_SKIP_CODEGEN=ON compiles the committed generated/default sources without
# running `rexglue codegen` (no XEX needed). That is how CI builds this
# project on Windows/macOS/Linux runners that have no game files: the
# generated output is pinned to default.xex sha256
# 825e9c8cb951d62ce954901488c5b783349c98cc5c03bd08ea0739df3af5d9ad.
# Local developer builds should leave it OFF so codegen tracks the XEX.
option(CC_SKIP_CODEGEN "Use committed generated sources; do not run codegen" OFF)
if (CC_SKIP_CODEGEN)
  if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/sources.cmake")
    message(FATAL_ERROR "CC_SKIP_CODEGEN is ON but generated/default/sources.cmake is missing")
  endif ()
  # Same setup rexglue_project() performs, minus the codegen custom command.
  set_property(GLOBAL PROPERTY REXGLUE_PROJECT_NAME castle_crashers)
  if (NOT DEFINED REXGLUE_HOST_TARGET)
    set(REXGLUE_HOST_TARGET castle_crashers)
  endif ()
  rexglue_recomp_options(REXGLUE_RECOMP_OPTIONS REXGLUE_RECOMP_OPTIMIZED)
  include("${CMAKE_CURRENT_SOURCE_DIR}/generated/default/sources.cmake")
  set(REXGLUE_ENTRYPOINT_GENERATED_SOURCES ${GENERATED_SOURCES})
  set(REXGLUE_ENTRYPOINT_PREFIX ${GENERATED_PREFIX})
  set(REXGLUE_ENTRYPOINT_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated/default")
  set_source_files_properties(
    ${REXGLUE_ENTRYPOINT_GENERATED_SOURCES} PROPERTIES COMPILE_OPTIONS "${REXGLUE_RECOMP_OPTIONS}")
  add_custom_target(castle_crashers_codegen
    COMMENT "CC_SKIP_CODEGEN: using committed generated sources")
else ()
  rexglue_project(castle_crashers OUTPUT_DIR generated/default)
endif ()

# Host sources. src/main.cpp stays on the executable.
set(CASTLECRASHERS_HOST_SOURCES src/castle_crashers_hooks.cpp src/pause_menu.cpp src/launcher.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(castle_crashers_common OBJECT ${CASTLECRASHERS_HOST_SOURCES})
rexglue_setup_host_library(castle_crashers_common)

# Console subsystem on Windows too (not WIN32/GUI): the SDK entry macro
# defines both main() and wWinMain(); the GUI entry path dies instantly
# (0xC0000005) before any output in CI, while plain main(argc, argv) is
# the path that works on macOS/Linux. The game window is created by SDL
# either way; the console just carries the log.
add_executable(castle_crashers src/main.cpp)

rexglue_setup_target(castle_crashers)
target_link_libraries(castle_crashers PRIVATE castle_crashers_common)
