cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "Set VITASDK to your VitaSDK installation (e.g. export VITASDK=$HOME/vitasdk).")
endif()
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE FILEPATH "Vita toolchain")
endif()

project(scp087b_vita LANGUAGES C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

# --- Identity -------------------------------------------------------------------------------
include(cmake/Game.cmake)
string(LENGTH "${VITA_TITLEID}" _titleid_length)
if(NOT _titleid_length EQUAL 9 OR NOT VITA_TITLEID MATCHES "^[A-Z0-9]+$")
  message(FATAL_ERROR "VITA_TITLEID must be 9 uppercase alphanumeric characters: ${VITA_TITLEID}")
endif()
if(NOT VITA_VERSION MATCHES "^[0-9][0-9]\\.[0-9][0-9]$")
  message(FATAL_ERROR "VITA_VERSION must be NN.NN: ${VITA_VERSION}")
endif()
if(NOT GAME_OWNER MATCHES "^[0-9a-fA-F-]+$")
  message(FATAL_ERROR "GAME_OWNER must be a UUID: ${GAME_OWNER}")
endif()
foreach(_title_var VITA_APP_NAME VITA_APP_NAME_RU VITA_SHORT_TITLE VITA_SHORT_TITLE_RU)
  string(LENGTH "${${_title_var}}" _title_bytes) # CMake counts bytes, as param.sfo does
  if(_title_var MATCHES "SHORT")
    set(_title_max 51)
  else()
    set(_title_max 127)
  endif()
  if(_title_bytes EQUAL 0 OR _title_bytes GREATER _title_max OR "${${_title_var}}" MATCHES "[\"\\]")
    message(FATAL_ERROR "${_title_var} must be 1-${_title_max} bytes without quotes/backslashes: ${${_title_var}}")
  endif()
endforeach()

# --- Toolchain settings ---------------------------------------------------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(GAME_UNSAFE "Request extended (unsafe) homebrew permissions. Needs a concrete reason." OFF)

include(cmake/VitaGL.cmake)

# Use the same primitive object code in the game and the D-115 verification probe.
add_library(blitz_primitives STATIC src/core/blitz_primitives.cpp)
target_include_directories(blitz_primitives PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_compile_options(blitz_primitives PRIVATE -Wall -Wextra -ffp-contract=off)

# --- Game executable ------------------------------------------------------------------------
# List every source explicitly; no globbing.
set(GAME_SOURCES
  src/main.cpp
  # M6 step 6.1 (D-150): the app flow and the placeholder screens (src/app), the menu toolkit (src/engine/ui). A later step
  # adds the file of each screen it builds with one line here (docs/ARCHITECTURE.md "How to add a screen").
  src/app/app_draw.cpp
  src/app/app_flow.cpp
  src/app/return_report.cpp
  src/app/menu_flicker.cpp
  # M6 step 6.6 (D-154): the boot sequence, its checks and the game set (loaded at the first Play, language switch)
  src/app/boot_checks.cpp
  src/app/boot_sequence.cpp
  src/app/game_set.cpp
  src/app/screen_registry.cpp
  src/app/screens/autosave_notice_screen.cpp
  src/app/screens/calibration_screen.cpp
  src/app/screens/controls_screen.cpp
  src/app/screens/credits_screen.cpp
  # M6 step 6.3 (D-153): the debug menu, one file per group of pages
  src/app/screens/debug_events_screen.cpp
  src/app/screens/debug_menu_screen.cpp
  src/app/screens/debug_run_screen.cpp
  src/app/screens/debug_views_screen.cpp
  src/app/screens/main_menu_screen.cpp
  src/app/screens/manual_screen.cpp
  src/app/screens/pause_menu_screen.cpp
  src/app/screens/section_select_screen.cpp
  src/app/screens/settings_screen.cpp
  src/engine/ui/page.cpp
  src/engine/ui/screen.cpp
  src/engine/ui/ui_renderer.cpp
  src/core/fixed_tick.cpp
  src/core/run_save.cpp
  src/core/save_data.cpp
  src/core/string_table.cpp
  src/debug/anim_view.cpp
  src/debug/debug_overlay.cpp
  src/debug/fly_path.cpp
  src/debug/overlay_test.cpp
  src/debug/render_test.cpp
  src/debug/walk_mode.cpp
  src/engine/anim/anim_instance.cpp
  src/engine/anim/skin_model.cpp
  src/engine/assets/font_entry.cpp
  src/engine/assets/string_file.cpp
  src/engine/assets/mesh_entry.cpp
  src/engine/assets/pack.cpp
  src/engine/assets/pack_loader.cpp
  src/engine/assets/texture_entry.cpp
  src/engine/collision/collision.cpp
  src/engine/collision/mesh_collider.cpp
  src/engine/collision/world.cpp
  src/engine/draw2d/canvas_text.cpp
  src/engine/render/boot_renderer.cpp
  src/engine/render/boot_screens.cpp
  src/engine/render/video_surface.cpp
  src/engine/render/draw2d.cpp
  src/engine/render/font.cpp
  src/engine/render/gpu_memory.cpp
  # M7 step 7.3 (D-157): the MEM: log with low-water marks and the CDRAM spill check
  src/engine/render/memory_monitor.cpp
  src/engine/render/spill_check.cpp
  src/engine/render/loading_screen.cpp
  src/engine/render/mesh.cpp
  src/engine/render/painter.cpp
  src/engine/render/resource_set.cpp
  src/engine/render/scene_renderer.cpp
  src/engine/render/shader_registry.cpp
  src/engine/render/texture.cpp
  src/engine/scene/brush.cpp
  src/engine/scene/camera.cpp
  src/engine/scene/frustum.cpp
  src/engine/scene/scene.cpp
  src/engine/scene/view_cull.cpp
  src/game/floor_placement.cpp
  src/game/floor_sign.cpp
  src/game/floor_stack.cpp
  # M5 step 5.1 (D-142): the run, the generation, the player's loop; events/ holds one pair of files per floor event
  src/game/act.cpp
  src/game/death.cpp
  src/game/debug_events.cpp
  src/game/debug_rules.cpp
  src/game/event_floors.cpp
  src/game/enemies.cpp
  src/game/generation.cpp
  src/game/glimpses.cpp
  src/game/objects.cpp
  src/game/progress.cpp
  src/game/save_notice.cpp
  src/game/resources.cpp
  src/game/run.cpp
  src/game/run_overlay.cpp
  src/game/run_snapshot.cpp
  src/game/sounds.cpp
  src/game/teleport.cpp
  src/game/update_floors.cpp
  src/game/events/act_173.cpp
  src/game/events/act_173_2.cpp
  src/game/events/act_attention.cpp
  src/game/events/act_behind.cpp
  src/game/events/act_bigstairsroom.cpp
  src/game/events/act_blur.cpp
  src/game/events/act_breath.cpp
  src/game/events/act_brokenroom.cpp
  src/game/events/act_cell.cpp
  src/game/events/act_cell_2.cpp
  src/game/events/act_charge173.cpp
  src/game/events/act_corner_trap.cpp
  src/game/events/act_elevator.cpp
  src/game/events/act_elevator_start.cpp
  src/game/events/act_ending.cpp
  src/game/events/act_ending_2.cpp
  src/game/events/act_flash.cpp
  src/game/events/act_goright.cpp
  src/game/events/act_hallwaytrap.cpp
  src/game/events/act_illusions.cpp
  src/game/events/act_illusions_2.cpp
  src/game/events/act_light.cpp
  src/game/events/act_lights.cpp
  src/game/events/act_lock.cpp
  src/game/events/act_maze.cpp
  src/game/events/act_mental_trap.cpp
  src/game/events/act_proceed.cpp
  src/game/events/act_radio2.cpp
  src/game/events/act_radio3.cpp
  src/game/events/act_radio4.cpp
  src/game/events/act_random_sound.cpp
  src/game/events/act_roar.cpp
  src/game/events/act_run.cpp
  src/game/events/act_run_2.cpp
  src/game/events/act_run_3.cpp
  src/game/events/act_run_4.cpp
  src/game/events/act_spider.cpp
  src/game/events/act_steps.cpp
  src/game/events/act_sudden_attack.cpp
  src/game/events/act_transition.cpp
  src/game/events/act_trap.cpp
  src/game/events/act_trick1.cpp
  src/game/events/act_trick2.cpp
  src/game/events/act_trick3.cpp
  src/game/events/act_turnaround.cpp
  src/game/events/act_unknown.cpp
  src/game/events/act_wait.cpp
  src/game/events/event_host.cpp
  src/game/events/event_debug.cpp
  src/game/events/floor_env.cpp
  src/game/events/small_events_host.cpp
  src/platform/app_util.cpp
  src/platform/clock_profile.cpp
  src/platform/data_folder.cpp
  src/platform/file_reader.cpp
  src/platform/io_watch.cpp
  src/platform/gpu_transfer.cpp
  src/platform/log.cpp
  src/platform/memory_info.cpp
  src/platform/message_dialog.cpp
  src/platform/runtime.cpp
  src/platform/save_data.cpp
  src/platform/system_settings.cpp
  src/platform/touch.cpp
  src/platform/video_player.cpp
  # M4 step 4.3, engine audio (D-141): SoLoud only in mixer_soloud.cpp; the debug page is src/debug/sound_test.cpp
  src/debug/sound_test.cpp
  src/engine/audio/audio.cpp
  src/engine/audio/mixer_soloud.cpp
  src/engine/audio/sound_bank.cpp
  # D-187: the streamed sounds' read-ahead (RAM only on the mixer thread)
  src/engine/audio/stream_cache.cpp
  src/engine/audio/sound_scene.cpp
  src/platform/thread.cpp
)

add_executable(game.elf ${GAME_SOURCES})

# M6 step 6.1 (plan 16): the build stops when a key is missing in either language of the string tables, when their
# placeholders differ, or when a character is not baked in the font that draws it (tools/check_strings.py). Runs before the game is
# compiled and again whenever a string file, the checker or the font rules change.
find_program(STRINGS_PYTHON NAMES python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(_strings_stamp "${CMAKE_CURRENT_BINARY_DIR}/strings.checked")
add_custom_command(
  OUTPUT "${_strings_stamp}"
  COMMAND "${STRINGS_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_strings.py" --stamp "${_strings_stamp}"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/strings/en.txt" "${CMAKE_CURRENT_SOURCE_DIR}/assets/strings/ru.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_strings.py" "${CMAKE_CURRENT_SOURCE_DIR}/tools/assets/fonts.py"
  COMMENT "Checking the string tables (en.txt, ru.txt)"
  VERBATIM
)
add_custom_target(check_strings DEPENDS "${_strings_stamp}")
add_dependencies(game.elf check_strings)
# The collision, animation and game-logic ports must round exactly like the original's 32-bit float code (D-139): no fused multiply-add contraction
# (the Cortex-A9's VFPv3 has no FMA, so this only states it; a different target would not silently change the results).
foreach(src IN LISTS GAME_SOURCES)
  if(src MATCHES "^src/engine/collision/" OR src MATCHES "^src/engine/anim/" OR src MATCHES "^src/engine/scene/scene\\.cpp$" OR src MATCHES "^src/game/")
    set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  endif()
endforeach()
# The VitaSDK soloud archive is built without RTTI; the one file that derives SoLoud classes matches it (as the S-4
# probe does, tools/platform_probe/CMakeLists.txt).
set_source_files_properties(src/engine/audio/mixer_soloud.cpp PROPERTIES COMPILE_OPTIONS -fno-rtti)
target_include_directories(game.elf PRIVATE src)
target_compile_options(game.elf PRIVATE -Wall -Wextra -Wno-unused-parameter)
# -q keeps relocations for vita-elf-create (the VitaSDK toolchain adds it too; kept explicit).
target_link_options(game.elf PRIVATE -Wl,-q)

# SceTouch_stub: platform/touch.cpp (the front touch screen of the menus, M6 step 6.1; a VitaSDK stub like SceCtrl_stub).
# SceIofilemgr_stub: platform/file_reader.cpp (sceIoOpen / sceIoRead); SceSysmem_stub: platform/memory_info.cpp
# (sceKernelGetFreeMemorySize); SceAppUtil_stub: platform/app_util.cpp, system_settings.cpp (the enter button, M3 step 3.5),
# save_data.cpp (the save data, M6 step 6.2); SceCommonDialog_stub (platform/message_dialog.cpp) comes with vitaGL. All are
# VitaSDK stubs, as the other Sce*_stub libraries.
# M6 step 6.6: SceAvPlayer_stub (platform/video_player.cpp: the intro video through the system's player; SceSysmodule_stub and SceGxm_stub come
# with vitaGL and are named here because video_player.cpp calls them itself).
# M4 step 4.3: soloud and SceAudio_stub, the VitaSDK package named in docs/STACK.md (nothing vendored); m for SoLoud's maths.
# ORDER MATTERS (static link): libsoloud.a (soloud_thread.o) and libstdc++.a need pthread_* symbols, and the linker resolves a
# symbol only from archives that come AFTER the one asking for it. So `pthread` comes after `soloud`, and
# SceKernelThreadMgr_stub after `pthread` (VitaSDK's pthread uses it). The platform probe links `soloud pthread m` the same way.
target_link_libraries(game.elf PRIVATE blitz_primitives project_vitagl
  ScePower_stub SceProcessmgr_stub SceIofilemgr_stub SceSysmem_stub SceAppUtil_stub SceTouch_stub
  SceAvPlayer_stub SceSysmodule_stub SceGxm_stub
  soloud SceAudio_stub pthread SceKernelThreadMgr_stub m)
# SDK defaults for ARM ABI/CPU/FPU. Do not force clock frequencies or disable ASLR here.

if(GAME_UNSAFE)
  vita_create_self(eboot.bin game.elf UNSAFE)
else()
  vita_create_self(eboot.bin game.elf)
endif()

# --- Package --------------------------------------------------------------------------------
# Ownership/permission markers; tools/deploy.py checks them before replacing an installed app.
configure_file(cmake/owner.txt.in "${CMAKE_CURRENT_BINARY_DIR}/dg_owner.txt" @ONLY)
configure_file(cmake/permissions.txt.in "${CMAKE_CURRENT_BINARY_DIR}/dg_permissions.txt" @ONLY)

# Everything under assets/ is packed with its relative path (app0:/assets/...), except hidden
# files, README.md notes, assets/sfx/ and assets/music/ (inputs of the asset packs, D-190). The VitaSDK macro
# builds a flag string, so paths must not contain spaces, semicolons or '='.
file(GLOB_RECURSE _asset_files CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "assets/*")
set(GAME_RESOURCES)
foreach(path IN LISTS _asset_files)
  if(path MATCHES "(^|/)\\." OR path MATCHES "(^|/)README\\.md$" OR path MATCHES "^assets/(sfx|music)/")
    continue()
  endif()
  if(path MATCHES "[ ;=]")
    message(FATAL_ERROR "Asset paths must not contain spaces, ';' or '=': ${path}")
  endif()
  list(APPEND GAME_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${path}" "${path}")
endforeach()

# Stage the proven developer-baked program as a regular VPK entry.
set(_default_boot_shader "${CMAKE_CURRENT_SOURCE_DIR}/tools/shader_baker/baked/probe.bin")
# Migrate the old default in already-configured worktrees if the local copy is gone.
if(VITA_BOOT_SHADER STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/scratch/probe.bin" AND NOT EXISTS "${VITA_BOOT_SHADER}")
  unset(VITA_BOOT_SHADER CACHE)
endif()
set(VITA_BOOT_SHADER "${_default_boot_shader}" CACHE FILEPATH
  "Triangle program exported by the project's Shader Baker")
set(_boot_shader "${CMAKE_CURRENT_BINARY_DIR}/boot-triangle.bin")
find_program(BUILD_PYTHON NAMES python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(_stage_shader "${CMAKE_CURRENT_SOURCE_DIR}/tools/stage_boot_shader.py")
# Record the input path and current pin in the build rule. Run provenance checks before
# packaging the checked-in binary; local experiments may supply an explicit override.
set(_boot_shader_record_args)
set(_boot_shader_record_deps)
if(VITA_BOOT_SHADER STREQUAL _default_boot_shader)
  set(_boot_shader_record_deps "${CMAKE_CURRENT_SOURCE_DIR}/tools/shader_baker/baked/probe.json")
  set(_boot_shader_record_args "${_boot_shader_record_deps}" "${vitagl_commit}")
endif()
add_custom_command(
  OUTPUT "${_boot_shader}"
  COMMAND "${BUILD_PYTHON}" "${_stage_shader}" "${VITA_BOOT_SHADER}" "${_boot_shader}"
    ${_boot_shader_record_args}
  DEPENDS "${VITA_BOOT_SHADER}" "${_stage_shader}" ${_boot_shader_record_deps}
  VERBATIM
)
list(APPEND GAME_RESOURCES "${_boot_shader}" assets/shaders/boot-triangle.bin)

# --- Baked game shaders (M3 step 3.1, D-133) --------------------------------------------------
# tools/check_shaders.py compares tools/shader_baker/baked/manifest.json with the shader sources, the
# program table (src/engine/render/shader_programs.h) and the pinned vitaGL commit, validates every
# binary and stages them as app0:assets/shaders/<program>.bin. A stale or missing bake stops the game
# package build with a message that names the program (D-015: no fallback, never ship a stale binary).
# The probe VPKs do not depend on this step. The program list comes from the table, so it exists
# before anything is baked; baked inputs that exist are build dependencies, the others are reported
# by the tool when the step runs.
set(_check_shaders "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_shaders.py")
execute_process(
  COMMAND "${BUILD_PYTHON}" "${_check_shaders}" --list
  OUTPUT_VARIABLE _shader_programs
  OUTPUT_STRIP_TRAILING_WHITESPACE
  RESULT_VARIABLE _shader_list_result
)
execute_process(
  COMMAND "${BUILD_PYTHON}" "${_check_shaders}" --list-files
  OUTPUT_VARIABLE _shader_sources
  OUTPUT_STRIP_TRAILING_WHITESPACE
  RESULT_VARIABLE _shader_files_result
)
if(NOT _shader_list_result EQUAL 0 OR NOT _shader_files_result EQUAL 0 OR _shader_programs STREQUAL "")
  message(FATAL_ERROR "tools/check_shaders.py could not read src/engine/render/shader_programs.h")
endif()
string(REPLACE "\n" ";" _shader_programs "${_shader_programs}")
string(REPLACE "\n" ";" _shader_sources "${_shader_sources}")
set(_baked_shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/tools/shader_baker/baked")
set(GAME_SHADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(_staged_shaders)
set(_baked_shader_inputs)
foreach(program IN LISTS _shader_programs)
  list(APPEND _staged_shaders "${GAME_SHADER_DIR}/${program}.bin")
  list(APPEND GAME_RESOURCES "${GAME_SHADER_DIR}/${program}.bin" "assets/shaders/${program}.bin")
  if(EXISTS "${_baked_shader_dir}/${program}.bin")
    list(APPEND _baked_shader_inputs "${_baked_shader_dir}/${program}.bin")
  endif()
endforeach()
if(EXISTS "${_baked_shader_dir}/manifest.json")
  list(APPEND _baked_shader_inputs "${_baked_shader_dir}/manifest.json")
endif()
add_custom_command(
  OUTPUT ${_staged_shaders}
  COMMAND "${BUILD_PYTHON}" "${_check_shaders}" --stage "${GAME_SHADER_DIR}" --vitagl-commit "${vitagl_commit}"
  DEPENDS "${_check_shaders}" "${_stage_shader}" "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/render/shader_programs.h"
    ${_shader_sources} ${_baked_shader_inputs} "${vitagl_git_dir}/HEAD"
  COMMENT "Checking the baked shaders against their sources and the vitaGL pin"
  VERBATIM
)

# --- Converted assets (D-121, M2 step 7) ------------------------------------------------------
# tools/assets converts reference/original into four packs inside the build tree and the VPK
# gets them as app0:assets/<name>.pak. Nothing converted is committed to assets/. The command runs
# on every build of the game VPK. Its own cache (SHA-256 of every input file plus tool versions,
# tools/assets/cache.py) turns a build with nothing changed into a quick check that leaves the packs
# untouched, so the VPK is not repackaged either. A rebuild converts everything. manifest.json is
# host-only: it is a byproduct but is not packaged. The probe VPKs do not depend on this target.
set(GAME_ASSET_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets")
set(_pack_files)
foreach(pack menu.pak game.pak en.pak ru.pak)
  list(APPEND _pack_files "${GAME_ASSET_DIR}/${pack}")
  list(APPEND GAME_RESOURCES "${GAME_ASSET_DIR}/${pack}" "assets/${pack}")
endforeach()
add_custom_target(game_assets
  COMMAND "${BUILD_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/assets" build --out "${GAME_ASSET_DIR}"
  BYPRODUCTS ${_pack_files} "${GAME_ASSET_DIR}/manifest.json"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  COMMENT "Converting and packing assets (tools/assets, cached)"
  USES_TERMINAL VERBATIM
)

# Extra param.sfo entries.
# VitaSDK's vita_create_vpk runs separate_arguments() on VITA_MKSFOEX_FLAGS without a mode, which
# splits on every space and keeps quote characters (checked in $VITASDK/share/vita.cmake, line
# 406, 2026-12-01; this corrects the D-002 note). A value with spaces would therefore be cut into
# several arguments and the last piece would become the output file name. So spaces inside values
# are written as %20 here and turned back into spaces by a wrapper around vita-mksfoex.
# Index 08 = Russian (SceSystemParamLang).
function(sfo_value result value)
  string(REPLACE " " "%20" encoded "${value}")
  set(${result} "${encoded}" PARENT_SCOPE)
endfunction()
sfo_value(_stitle "${VITA_SHORT_TITLE}")
sfo_value(_title_ru "${VITA_APP_NAME_RU}")
sfo_value(_stitle_ru "${VITA_SHORT_TITLE_RU}")
# The macro stores the flags in the CMake cache and reads them back on every configure. Drop the
# cached copy first, otherwise each reconfigure appends the same entries again (old titles stay).
unset(VITA_MKSFOEX_FLAGS CACHE)
# ATTRIBUTE replaces the packaging tool's default (0x8000 = no communication zone), so that bit
# is kept and 0x200000 (health warning) is added.
set(VITA_MKSFOEX_FLAGS "-s STITLE=${_stitle} -s TITLE_08=${_title_ru} -s STITLE_08=${_stitle_ru} -d ATTRIBUTE=0x208000")

# vita-mksfoex wrapper that restores the spaces (see above). It shadows the toolchain's cache
# variable only inside this project; the real tool path is read from the cache, never from the
# wrapper, so reconfiguring cannot wrap it twice.
set(_real_mksfoex "${VITA_MKSFOEX}")
set(_mksfoex_wrapper "${CMAKE_CURRENT_BINARY_DIR}/vita-mksfoex-wrapper.sh")
file(WRITE "${_mksfoex_wrapper}"
"#!/bin/sh
# Generated by CMakeLists.txt. Turns %20 back into spaces, then runs the real tool.
for arg do
  set -- \"$@\" \"$(printf '%s' \"$arg\" | sed 's/%20/ /g')\"
  shift
done
exec \"${_real_mksfoex}\" \"$@\"
")
file(CHMOD "${_mksfoex_wrapper}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(VITA_MKSFOEX "${_mksfoex_wrapper}")

# Manual pages (tools/make_manual.py) and update history, packaged with their relative paths.
file(GLOB_RECURSE _sce_sys_extra CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
  "sce_sys/manual/*.png" "sce_sys/changeinfo/*.xml")
set(SCE_SYS_EXTRA)
foreach(path IN LISTS _sce_sys_extra)
  list(APPEND SCE_SYS_EXTRA "${CMAKE_CURRENT_SOURCE_DIR}/${path}" "${path}")
endforeach()

vita_create_vpk(game.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME "${VITA_APP_NAME}"
  FILE
    sce_sys/icon0.png sce_sys/icon0.png
    sce_sys/pic0.png sce_sys/pic0.png
    sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
    sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
    sce_sys/livearea/contents/logo_en_1.png sce_sys/livearea/contents/logo_en_1.png
    sce_sys/livearea/contents/logo_en_2.png sce_sys/livearea/contents/logo_en_2.png
    sce_sys/livearea/contents/logo_ru_1.png sce_sys/livearea/contents/logo_ru_1.png
    sce_sys/livearea/contents/logo_ru_2.png sce_sys/livearea/contents/logo_ru_2.png
    sce_sys/livearea/contents/screenshot_0.png sce_sys/livearea/contents/screenshot_0.png
    sce_sys/livearea/contents/screenshot_1.png sce_sys/livearea/contents/screenshot_1.png
    sce_sys/livearea/contents/screenshot_2.png sce_sys/livearea/contents/screenshot_2.png
    sce_sys/livearea/contents/screenshot_3.png sce_sys/livearea/contents/screenshot_3.png
    sce_sys/livearea/contents/screenshot_4.png sce_sys/livearea/contents/screenshot_4.png
    ${SCE_SYS_EXTRA}
    sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
    "${CMAKE_CURRENT_BINARY_DIR}/dg_owner.txt" dg_owner.txt
    "${CMAKE_CURRENT_BINARY_DIR}/dg_permissions.txt" dg_permissions.txt
    ${GAME_RESOURCES}
)

# The VPK step needs the packs first (the byproducts above already order it; this states it).
if(NOT TARGET game.vpk-vpk)
  message(FATAL_ERROR "vita_create_vpk(game.vpk) did not create target game.vpk-vpk (build.sh builds it by name).")
endif()
add_dependencies(game.vpk-vpk game_assets)

include(cmake/ProbePackage.cmake)
option(VITA_GRAPHICS_PROBE "Build the developer-only shader baker and graphics probe VPKs" OFF)
if(VITA_GRAPHICS_PROBE)
  add_subdirectory(tools/graphics_probe)
endif()

option(VITA_PLATFORM_PROBE "Build the developer-only clocks and audio probe VPK" OFF)
if(VITA_PLATFORM_PROBE)
  add_subdirectory(tools/platform_probe)
endif()

option(VITA_BLITZ_PROBE "Build the developer-only Blitz primitive self-test VPK" OFF)
if(VITA_BLITZ_PROBE)
  add_subdirectory(tools/blitz_probe)
endif()
