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

execute_process(
  COMMAND "${GIT_EXECUTABLE}" -C "${vitagl_source}" rev-parse HEAD
  OUTPUT_VARIABLE vitagl_commit
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

# The upstream Makefile builds in place. Each archive has its own build directory.
file(GLOB_RECURSE vitagl_sources CONFIGURE_DEPENDS LIST_DIRECTORIES false "${vitagl_source}/source/*")
function(add_project_vitagl target shark_log)
  set(build_dir "${PROJECT_BINARY_DIR}/${target}")
  set(archive "${build_dir}/libvitaGL.a")
  add_custom_command(
    OUTPUT "${archive}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${build_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${vitagl_source}/source" "${build_dir}/source"
    COMMAND "${CMAKE_COMMAND}" -E copy "${vitagl_source}/Makefile" "${build_dir}/Makefile"
    COMMAND "${CMAKE_COMMAND}" -E env "GIT_DIR=${vitagl_git_dir}" "PATH=$ENV{VITASDK}/bin:$ENV{PATH}"
      "${VITAGL_MAKE}" -C "${build_dir}" NO_DEBUG=1 NO_SPLASHSCREEN=1 HAVE_ACCURATE_MSAA=1
      HAVE_SHARK_LOG=${shark_log} libvitaGL.a
    DEPENDS "${PROJECT_SOURCE_DIR}/cmake/VitaGL.cmake" "${vitagl_source}/Makefile"
      "${vitagl_git_dir}/HEAD" ${vitagl_sources}
    VERBATIM
  )
  add_custom_target(build_${target} DEPENDS "${archive}")

  add_library(${target} INTERFACE)
  add_dependencies(${target} build_${target})
  target_include_directories(${target} SYSTEM INTERFACE "${vitagl_source}/source")
  target_link_libraries(${target} INTERFACE
    "${archive}"
    SceLibKernel_stub SceAppMgr_stub SceAppUtil_stub mathneon
    SceCommonDialog_stub SceGxm_stub SceDisplay_stub SceSysmodule_stub
    vitashark SceShaccCg_stub SceKernelDmacMgr_stub SceCtrl_stub
    toloader SceShaccCgExt taihen_stub SceIofilemgr_stub m
  )
endfunction()

add_project_vitagl(project_vitagl 0)
