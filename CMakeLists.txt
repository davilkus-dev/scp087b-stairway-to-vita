cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "Set VITASDK to your VitaSDK installation (e.g. ~/vitasdk).")
endif()
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE FILEPATH "Vita toolchain")
endif()
project(vita_game LANGUAGES C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
include(cmake/Game.cmake)
string(LENGTH "${VITA_TITLEID}" id_length)
if(NOT id_length EQUAL 9 OR NOT VITA_TITLEID MATCHES "^[A-Z0-9]+$")
  message(FATAL_ERROR "Title ID must be 9 uppercase alphanumeric characters")
endif()
if(NOT VITA_VERSION MATCHES "^[0-9][0-9]\\.[0-9][0-9]$")
  message(FATAL_ERROR "Version must be NN.NN")
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()
option(GAME_UNSAFE "Request extended homebrew permissions" OFF)
add_executable(game.elf src/main.cpp src/debugScreen.c)
target_include_directories(game.elf PRIVATE include)
target_compile_options(game.elf PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_options(game.elf PRIVATE -Wl,-q)
target_link_libraries(game.elf PRIVATE SceDisplay_stub SceLibKernel_stub SceCtrl_stub ScePower_stub stdc++ pthread m)
# Do not force clock frequencies or disable ASLR. Use SDK defaults for ARM ABI/CPU/FPU.
if(GAME_UNSAFE)
  vita_create_self(eboot.bin game.elf UNSAFE)
else()
  vita_create_self(eboot.bin game.elf)
endif()
# Build identity marker; deployed package ownership is verified before replacing anything.
configure_file(cmake/owner.txt.in "${CMAKE_CURRENT_BINARY_DIR}/dg_owner.txt" @ONLY)
configure_file(cmake/permissions.txt.in "${CMAKE_CURRENT_BINARY_DIR}/dg_permissions.txt" @ONLY)
# Collect all game resources, preserving paths. Avoid spaces/semicolons in paths with SDK macro.
file(GLOB_RECURSE assets CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "assets/*")
set(resources)
foreach(path IN LISTS assets)
  if(path MATCHES "(^|/)\\.")
    continue()
  endif()
  if(path MATCHES "[ ;=]")
    message(FATAL_ERROR "Use asset paths without spaces, semicolons or equals: ${path}")
  endif()
  list(APPEND resources "${CMAKE_CURRENT_SOURCE_DIR}/${path}" "${path}")
endforeach()
# Upstream macro uses a string of flags; project/build paths must not contain spaces.
vita_create_vpk(game.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME "${VITA_APP_NAME}"
  FILE
    sce_sys/icon0.png sce_sys/icon0.png
    sce_sys/pic0.png sce_sys/pic0.png
    sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
    sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
    sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
    "${CMAKE_CURRENT_BINARY_DIR}/dg_owner.txt" dg_owner.txt
    "${CMAKE_CURRENT_BINARY_DIR}/dg_permissions.txt" dg_permissions.txt
    ${resources}
)
