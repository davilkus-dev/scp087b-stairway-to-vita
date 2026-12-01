add_executable(platform_probe.elf main.cpp audio_test.cpp clock_test.cpp)
# VitaSDK's SoLoud archive is built without RTTI. Match it when deriving audio sources.
target_compile_options(platform_probe.elf PRIVATE -Wall -Wextra -fno-rtti)
target_link_options(platform_probe.elf PRIVATE -Wl,-q)
target_link_libraries(platform_probe.elf PRIVATE
  soloud pthread m
  SceAudio_stub SceCtrl_stub SceDisplay_stub SceIofilemgr_stub
  SceKernelThreadMgr_stub SceLibKernel_stub ScePower_stub SceSysmem_stub
)

# The VitaSDK macros append flags to these variables in the caller's scope.
set(VITA_MAKE_FSELF_FLAGS "")
set(VITA_MKSFOEX_FLAGS "")
set(VITA_PACK_VPK_FLAGS "")
set(resources "")
vita_create_self(platform_probe.self platform_probe.elf)
vita_create_vpk(platform_probe.vpk DAVG00090 platform_probe.self
  VERSION 01.00 NAME "Platform Probe"
)
