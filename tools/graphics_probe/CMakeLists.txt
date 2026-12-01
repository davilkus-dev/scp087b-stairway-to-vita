set(vitagl_source "${PROJECT_SOURCE_DIR}/third_party/vitaGL")
if(NOT EXISTS "${vitagl_source}/Makefile")
  message(FATAL_ERROR "Initialise the pinned dependency: git submodule update --init third_party/vitaGL")
endif()

find_package(Git REQUIRED)
find_program(VITAGL_MAKE NAMES gmake make REQUIRED NO_CMAKE_FIND_ROOT_PATH)
execute_process(
  COMMAND "${GIT_EXECUTABLE}" -C "${vitagl_source}" rev-parse --absolute-git-dir
  OUTPUT_VARIABLE vitagl_git_dir
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

# The upstream Makefile builds in place. Keep its objects and archive under the CMake build tree.
set(vitagl_build "${CMAKE_CURRENT_BINARY_DIR}/vitagl")
set(vitagl_archive "${vitagl_build}/libvitaGL.a")
file(GLOB_RECURSE vitagl_sources CONFIGURE_DEPENDS LIST_DIRECTORIES false "${vitagl_source}/source/*")
add_custom_command(
  OUTPUT "${vitagl_archive}"
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${vitagl_build}"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${vitagl_source}/source" "${vitagl_build}/source"
  COMMAND "${CMAKE_COMMAND}" -E copy "${vitagl_source}/Makefile" "${vitagl_build}/Makefile"
  COMMAND "${CMAKE_COMMAND}" -E env "GIT_DIR=${vitagl_git_dir}" "PATH=$ENV{VITASDK}/bin:$ENV{PATH}"
    "${VITAGL_MAKE}" -C "${vitagl_build}" NO_DEBUG=1 NO_SPLASHSCREEN=1 HAVE_ACCURATE_MSAA=1 HAVE_SHARK_LOG=1 libvitaGL.a
  DEPENDS "${vitagl_source}/Makefile" "${vitagl_git_dir}/HEAD" ${vitagl_sources}
  VERBATIM
)
add_custom_target(build_probe_vitagl DEPENDS "${vitagl_archive}")

add_library(probe_vitagl INTERFACE)
add_dependencies(probe_vitagl build_probe_vitagl)
target_include_directories(probe_vitagl SYSTEM INTERFACE "${vitagl_source}/source")
target_link_libraries(probe_vitagl INTERFACE
  "${vitagl_archive}"
  SceLibKernel_stub SceAppMgr_stub SceAppUtil_stub mathneon
  SceCommonDialog_stub SceGxm_stub SceDisplay_stub SceSysmodule_stub
  vitashark SceShaccCg_stub SceKernelDmacMgr_stub SceCtrl_stub
  toloader SceShaccCgExt taihen_stub SceIofilemgr_stub m
)

add_executable(shader_baker.elf ../shader_baker/main.cpp)
add_executable(graphics_probe.elf main.cpp dxt_test.cpp)
foreach(target IN ITEMS shader_baker.elf graphics_probe.elf)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_options(${target} PRIVATE -Wall -Wextra)
  target_link_options(${target} PRIVATE -Wl,-q)
  target_link_libraries(${target} PRIVATE probe_vitagl)
endforeach()

function(package_probe target title_id app_name)
  # VitaSDK's macros append to these variables. Each utility needs its own
  # title ID and resource list, independent of the main game and the other utility.
  set(VITA_MAKE_FSELF_FLAGS "")
  set(VITA_MKSFOEX_FLAGS "")
  set(VITA_PACK_VPK_FLAGS "")
  set(resources "")
  vita_create_self(${target}.self ${target}.elf)
  vita_create_vpk(${target}.vpk ${title_id} ${target}.self
    VERSION 01.00 NAME "${app_name}" ${ARGN}
  )
endfunction()

package_probe(shader_baker DAVG00088 "Shader Baker" FILE
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.vert" triangle.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.frag" triangle.frag
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.vert" texture.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.frag" texture.frag
)
package_probe(graphics_probe DAVG00089 "Graphics Probe")
