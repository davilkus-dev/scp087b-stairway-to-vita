add_executable(aniso_probe.elf main.cpp)
target_include_directories(aniso_probe.elf PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_compile_options(aniso_probe.elf PRIVATE -Wall -Wextra)
target_link_options(aniso_probe.elf PRIVATE -Wl,-q
  # Two GXM calls of vitaGL go through the probe, to follow the control words (main.cpp, the hooks).
  -Wl,--wrap=sceGxmSetFragmentTexture -Wl,--wrap=sceGxmDraw)
# The game's pinned vitaGL, in the archive that also keeps the compiler's messages (Shader Baker's, D-101).
if(NOT TARGET baker_vitagl)
  add_project_vitagl(baker_vitagl 1)
endif()
target_link_libraries(aniso_probe.elf PRIVATE baker_vitagl ScePower_stub)

# The hardware variants run on the game's own baked programs, so they need no shader compiler.
package_probe(aniso_probe DAVG00092 "Anisotropy Probe"
  "${PROJECT_SOURCE_DIR}/tools/shader_baker/baked/world_ffp.bin" shaders/world_ffp.bin
  "${PROJECT_SOURCE_DIR}/tools/shader_baker/baked/ui_2d.bin" shaders/ui_2d.bin
  # Sources of the game's world shader: the probe compiles them with more lookups, to price D-174.
  "${PROJECT_SOURCE_DIR}/src/engine/render/shaders/world_ffp.vert" shaders/world_ffp.vert
  "${PROJECT_SOURCE_DIR}/src/engine/render/shaders/world_ffp.frag" shaders/world_ffp.frag
)
