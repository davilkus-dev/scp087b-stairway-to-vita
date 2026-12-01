if(NOT EXISTS "${INPUT}" OR IS_DIRECTORY "${INPUT}")
  message(FATAL_ERROR
    "Boot shader missing at ${INPUT}. Copy probe.bin from Shader Baker into scratch/probe.bin, "
    "or configure with -DVITA_BOOT_SHADER=/path/to/probe.bin.")
endif()

file(SIZE "${INPUT}" _size)
file(READ "${INPUT}" _magic LIMIT 4 HEX)
if(NOT _magic STREQUAL "56425031" OR _size LESS_EQUAL 12 OR _size GREATER 1048588)
  message(FATAL_ERROR "Invalid Shader Baker output at ${INPUT}. Use the baked triangle probe.bin.")
endif()
configure_file("${INPUT}" "${OUTPUT}" COPYONLY)
# A fresh dependency can contain identical bytes. Satisfy Ninja's output timestamp in that case.
file(TOUCH "${OUTPUT}")
