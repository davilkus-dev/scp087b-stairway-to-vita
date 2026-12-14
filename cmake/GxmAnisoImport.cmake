# Import stub for sceGxmTextureSetAnisoMode (NID 0xE719CBD4), which VitaSDK's libSceGxm_stub.a lacks (D-172, 2026-12-14).
#
# vita-libs-gen of the pinned VitaSDK (D-147) turns cmake/gxm_aniso_imports.yml into one stub object in the section
# .vitalink.fstubs.SceGxm, exactly the layout of the SDK's own stubs; vita-elf-create then resolves it against the same module and
# library NIDs as every other libSceGxm function. The archive is built into the build directory and linked by its full path, so the
# global VitaSDK is not changed and its libSceGxm_stub.a is not shadowed. The strong (not weak) stub is used on purpose: if the
# console does not know the NID the application does not start, which is the clear signal that D-172 item 6 describes.
set(_aniso_yml "${PROJECT_SOURCE_DIR}/cmake/gxm_aniso_imports.yml")
set(_aniso_dir "${PROJECT_BINARY_DIR}/gxm_aniso_import")
set(_aniso_archive "${_aniso_dir}/libSceGxm_stub.a")
find_program(GXM_ANISO_MAKE NAMES gmake make REQUIRED NO_CMAKE_FIND_ROOT_PATH)
add_custom_command(
  OUTPUT "${_aniso_archive}"
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_aniso_dir}"
  COMMAND "${VITA_LIBS_GEN}" "${_aniso_yml}" "${_aniso_dir}"
  COMMAND "${CMAKE_COMMAND}" -E env "VITASDK=$ENV{VITASDK}" "PATH=$ENV{VITASDK}/bin:$ENV{PATH}"
    "${GXM_ANISO_MAKE}" -C "${_aniso_dir}" libSceGxm_stub.a
  DEPENDS "${_aniso_yml}" "${PROJECT_SOURCE_DIR}/cmake/GxmAnisoImport.cmake"
  COMMENT "Generating the sceGxmTextureSetAnisoMode import stub (D-172)"
  VERBATIM
)
add_custom_target(build_gxm_aniso_import DEPENDS "${_aniso_archive}")
add_library(gxm_aniso_import INTERFACE)
add_dependencies(gxm_aniso_import build_gxm_aniso_import)
target_link_libraries(gxm_aniso_import INTERFACE "${_aniso_archive}")
