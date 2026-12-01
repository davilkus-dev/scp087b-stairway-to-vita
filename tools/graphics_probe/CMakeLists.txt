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

package_probe(shader_baker DAVG00088 "Shader Baker"
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.vert" triangle.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/triangle.frag" triangle.frag
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.vert" texture.vert
  "${CMAKE_CURRENT_SOURCE_DIR}/texture.frag" texture.frag
)
package_probe(graphics_probe DAVG00089 "Graphics Probe")
