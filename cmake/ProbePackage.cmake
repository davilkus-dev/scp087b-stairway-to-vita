# Registered in the probe allow-list in tools/deploy.py.
set(BLITZ_PROBE_TITLEID "DAVG00091")

function(package_probe target title_id app_name)
  # VitaSDK's macros append to these variables. Each utility needs its own
  # title ID and resource list, independent of the main game and the other utility.
  set(VITA_MAKE_FSELF_FLAGS "")
  set(VITA_MKSFOEX_FLAGS "")
  set(VITA_PACK_VPK_FLAGS "")
  set(resources "")
  set(VITA_TITLEID "${title_id}")
  set(GAME_UNSAFE OFF)
  set(markers "${CMAKE_CURRENT_BINARY_DIR}/${target}-markers")
  configure_file("${PROJECT_SOURCE_DIR}/cmake/owner.txt.in" "${markers}/dg_owner.txt" @ONLY)
  configure_file("${PROJECT_SOURCE_DIR}/cmake/permissions.txt.in" "${markers}/dg_permissions.txt" @ONLY)
  vita_create_self(${target}.self ${target}.elf)
  vita_create_vpk(${target}.vpk ${title_id} ${target}.self
    VERSION 01.00 NAME "${app_name}" FILE
      "${markers}/dg_owner.txt" dg_owner.txt
      "${markers}/dg_permissions.txt" dg_permissions.txt
      ${ARGN}
  )
endfunction()
