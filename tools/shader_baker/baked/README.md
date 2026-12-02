# Boot triangle bake

`probe.bin` is the Shader Baker export that the owner tested on a Vita Slim with the
shader compiler unavailable. Its vitaGL commit is
`a226645aa83088ec6824b3e2c695c9bdf5b51217`, pinned by `third_party/vitaGL`.
The supplied export was baked with `NO_DEBUG=1 NO_SPLASHSCREEN=1 HAVE_ACCURATE_MSAA=1
HAVE_SHARK_LOG=1`. [VitaGL.cmake](../../../cmake/VitaGL.cmake) uses the same source pin
and rendering flags for both archives. Only the baker archive enables `HAVE_SHARK_LOG`.
This flag controls compiler diagnostics. It does not change the stored program format.

SHA-256 of the supplied export:
`bb70f68ab9aa21083114c467cb870d08b7b31d9be28b9872e82d1ec3207f5e0f`.

When updating the vitaGL pin, build flags or triangle sources, re-bake with the updated
Shader Baker, replace `probe.bin` and update `probe.json` and this record. Verify that the game loads the
replacement on hardware with the compiler unavailable. The package step verifies the
binary envelope and checksum. For the checked-in binary it also compares the actual
submodule HEAD and binary SHA-256 to [probe.json](probe.json). The rendering flags are
reviewed alongside each pin or flag change.

## Game programs (M3 step 3.1)

`<program>.bin` for every program of `src/engine/render/shader_programs.h` and `manifest.json` are written by the
production Shader Baker and committed here together by the maintainer; `tools/check_shaders.py` (run by the game
build) compares them with the sources and the vitaGL pin and stops the build if anything is stale or missing.
Format and procedure: [../README.md](../README.md), design: D-133. They are not covered by `probe.json`: the manifest
records the vitaGL commit and the SHA-256 of every file. A vitaGL pin or build-flag change needs a full re-bake of
this set as well as of `probe.bin`.
