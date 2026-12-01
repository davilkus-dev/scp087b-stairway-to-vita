add_executable(platform_probe.elf main.cpp audio_test.cpp clock_test.cpp)
# VitaSDK's SoLoud archive is built without RTTI. Match it when deriving audio sources.
target_compile_options(platform_probe.elf PRIVATE -Wall -Wextra -fno-rtti)
target_link_options(platform_probe.elf PRIVATE -Wl,-q)
target_link_libraries(platform_probe.elf PRIVATE
  soloud pthread m
  SceAudio_stub SceCtrl_stub SceDisplay_stub SceIofilemgr_stub
  SceKernelThreadMgr_stub SceLibKernel_stub ScePower_stub SceSysmem_stub
)

package_probe(platform_probe DAVG00090 "Platform Probe")
