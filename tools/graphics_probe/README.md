# Vita graphics probe

This developer build covers the M0 shader binary test (S-5) and the offscreen MSAA and frame
history test (S-1). Both VPKs link the same pinned vitaGL archive, built with
`NO_SPLASHSCREEN=1` and `HAVE_ACCURATE_MSAA=1`. The app IDs are `DAVG00088` for Shader Baker and
`DAVG00089` for Graphics Probe.

## Build in WSL

Use the project's VitaSDK and the vitaGL dependencies listed in [STACK.md](../../docs/STACK.md).
GNU Make builds the pinned vitaGL archive into the CMake build directory.

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
git submodule update --init third_party/vitaGL
cmake --preset vita-debug -DVITA_GRAPHICS_PROBE=ON
cmake --build --preset vita-debug --parallel
```

Copy `build/vita-debug/tools/graphics_probe/shader_baker.vpk` and `graphics_probe.vpk` from
the same directory to the Vita and install both with VitaShell.

## Run on hardware

1. With the shader compiler available, run **Shader Baker**. A green screen indicates a
   successful export. It writes `probe.bin` and `baker.log` under `ux0:data/DAVG00087-shaders/`.
   Close the baker before launching the graphics probe.
2. Run **Graphics Probe** with `libshacccg.suprx` unavailable, as described in D-101. A moving
   cyan triangle on a dark background passes **S-5**. Run the baker again whenever you update
   the probe's shader source or vitaGL build.
3. Press **Cross** to switch to **S-1**. The left pane shows the 960×544 offscreen scene
   rendered with 4× MSAA. The right pane shows the previous frame from a separate history
   texture. Press **Square** to freeze the right pane while the left continues moving, then
   press **Square** again to resume history updates. **Cross** returns to the single triangle.

For S-1, check that both panes show upright triangles and that freezing only stops the right
pane. A red screen indicates a setup or file error. Copy `baker.log` and `probe.log` from
`ux0:data/DAVG00087-shaders/` if either app fails. Record the console model and firmware, and
whether each stage passed. These visual tests do not measure the cost of the blits.
