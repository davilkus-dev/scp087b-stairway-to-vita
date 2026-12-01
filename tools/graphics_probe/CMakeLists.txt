add_executable(shader_baker.elf ../shader_baker/main.cpp)
add_executable(graphics_probe.elf main.cpp dxt_test.cpp)
foreach(target IN ITEMS shader_baker.elf graphics_probe.elf)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
  target_compile_options(${target} PRIVATE -Wall -Wextra)
  target_link_options(${target} PRIVATE -Wl,-q)
  target_link_libraries(${target} PRIVATE project_vitagl)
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
