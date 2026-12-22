add_executable(shader_baker.elf ../shader_baker/main.cpp)
add_executable(graphics_probe.elf main.cpp dxt_test.cpp)
foreach(target IN ITEMS shader_baker.elf graphics_probe.elf)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
  target_compile_options(${target} PRIVATE -Wall -Wextra)
  target_link_options(${target} PRIVATE -Wl,-q)
endforeach()

# Only Shader Baker compiles programs and consumes the compiler's diagnostics.
add_project_vitagl(baker_vitagl 1)
target_link_libraries(shader_baker.elf PRIVATE baker_vitagl)
target_link_libraries(graphics_probe.elf PRIVATE project_vitagl)
# The manifest records the pinned vitaGL commit that built the baker (D-133).
target_compile_definitions(shader_baker.elf PRIVATE "VITAGL_COMMIT=\"${vitagl_commit}\"")

# The game's shader sources, packaged at app0:shaders/. This list, the table in
# src/engine/render/shader_programs.h and the files in the folder must agree
# (tools/check_shaders.py and tests/test_shaders.py check it).
set(GAME_SHADER_SOURCES
  fullscreen.vert
  fx_blur.frag
  fx_fade.frag
  fx_fade.vert
  post_final.frag
  sign_text.frag
  sign_text.vert
  ui_2d.frag
  ui_2d.vert
  ui_text.frag
  world_ffp.frag
  world_ffp.vert
  world_ffp_bump.frag
  world_ffp_bump.vert
  world_ffp_lm.frag
  world_ffp_lm.vert
  world_skinned.vert
)
set(BAKER_SHADER_FILES)
foreach(name IN LISTS GAME_SHADER_SOURCES)
  list(APPEND BAKER_SHADER_FILES "${PROJECT_SOURCE_DIR}/src/engine/render/shaders/${name}" "shaders/${name}")
endforeach()

package_probe(shader_baker DAVG00088 "Shader Baker"
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.vert" triangle.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.frag" triangle.frag
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.vert" texture.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.frag" texture.frag
  ${BAKER_SHADER_FILES}
)
package_probe(graphics_probe DAVG00089 "Graphics Probe")
