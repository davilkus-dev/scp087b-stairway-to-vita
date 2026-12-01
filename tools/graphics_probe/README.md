# Vita graphics probe

This developer build covers the M0 shader binary test (S-5), the offscreen MSAA and frame
history test (S-1), and the non-power-of-two DXT texture test (S-2). Both VPKs link the same
pinned vitaGL archive, built with `NO_SPLASHSCREEN=1` and `HAVE_ACCURATE_MSAA=1`. The app IDs are
`DAVG00088` for Shader Baker and `DAVG00089` for Graphics Probe.

## Build in WSL

Use the project's VitaSDK and the vitaGL dependencies listed in [STACK.md](../../docs/STACK.md).
GNU Make builds the pinned vitaGL archive into the CMake build directory.
Update `main` first so the checkout contains the probe targets and the vitaGL submodule.
Run these commands from the repository root.

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
git switch main &&
git pull --ff-only origin main &&
git submodule update --init third_party/vitaGL &&
cmake --preset vita-debug -B build/vita-graphics-probe -DVITA_GRAPHICS_PROBE=ON &&
cmake --build build/vita-graphics-probe --target shader_baker.vpk-vpk graphics_probe.vpk-vpk --parallel
```

Copy `shader_baker.vpk` and `graphics_probe.vpk` from
`build/vita-graphics-probe/tools/graphics_probe/` to the Vita and install both with VitaShell.

## Run on hardware

1. Install both updated VPKs. With the shader compiler available, run **Shader Baker** again.
   A green screen confirms it wrote both `probe.bin` and `texture.bin` under
   `ux0:data/DAVG00087-shaders/`. Fully close the baker.
2. Run **Graphics Probe** with `libshacccg.suprx` unavailable, as described in D-101. A moving
   cyan triangle on a dark background passes **S-5**. Re-bake when the shader source or vitaGL
   build changes.
3. Press **Cross** once for **S-1 frame history**. The moving triangle on the left is the current
   frame. The one on the right is the previous frame. Tap **Square** to freeze the right pane.
   The cyan pause icon at the top right stays visible while the right triangle is frozen and
   the left triangle keeps moving. Tap **Square** again to resume. The pause icon disappears
   and the right triangle catches up on the next update.
4. Press **Cross** again for **S-1 MSAA**. The same stationary triangle is shown twice at native
   pixel scale. Left is **1×**. Right is **4×**. Compare the diagonal edges. Look for smoother
   coverage on the right and check that both triangles are upright.
5. Press **Cross** again for **S-2**. In each panel, expect red and green at the top and blue
   and yellow at the bottom, with a white border. Compare the left and right panels in each
   row. The DXT5 panels should also have a dark vertical stripe where the texture is transparent.
6. Press **Cross** again to return to the single triangle. Close Graphics Probe and restore
   the compiler file's original name when done.

| S-2 panel | Left control | Right test |
| --- | --- | --- |
| Top row | DXT1 at 1024×512 | DXT1 at 960×540 |
| Bottom row | DXT5 at 1024×512 | DXT5 at 960×540 |

A pass means each right panel matches the border, colors and layout of its left control, with
the alpha stripe present in both DXT5 panels. S-2 tests base-level sampling with nearest
filtering. Mipmaps and linear filtering require their own checks before choosing the final asset
format. The MSAA comparison measures visual coverage. Frame cost requires a separate benchmark.

If either app shows a solid red screen or a result differs from the description, copy
`baker.log` and `probe.log` from `ux0:data/DAVG00087-shaders/`. Record the console model,
firmware and failing step. A photo of the screen helps distinguish panel corruption from a
missing texture.

Shader Baker publishes the two programs as a pair after both have compiled and both temporary
files have been written. If an interrupted bake leaves `E:\data\DAVG00087-shaders\bake-pending`,
keep the directory and run Shader Baker again with the compiler available before copying or
using the exports. A green screen confirms that both new files are ready. If recovery fails,
keep the files in the pending directory and check `baker.log`.
