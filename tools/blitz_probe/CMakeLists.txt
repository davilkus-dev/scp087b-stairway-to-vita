add_executable(blitz_probe.elf main.cpp run_vectors.cpp)
target_compile_definitions(blitz_probe.elf PRIVATE BLITZ_PROBE_TITLEID="${BLITZ_PROBE_TITLEID}")
target_compile_options(blitz_probe.elf PRIVATE -Wall -Wextra)
target_link_options(blitz_probe.elf PRIVATE -Wl,-q)
target_link_libraries(blitz_probe.elf PRIVATE blitz_primitives m
  SceCtrl_stub SceDisplay_stub SceIofilemgr_stub SceKernelThreadMgr_stub
  SceLibKernel_stub SceSysmem_stub
)

package_probe(blitz_probe "${BLITZ_PROBE_TITLEID}" "Blitz Self Test")
