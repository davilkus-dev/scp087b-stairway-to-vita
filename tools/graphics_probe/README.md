# Vita graphics probe

This developer build covers the M0 shader binary test (S-5), the offscreen MSAA and frame
history test (S-1), and the non-power-of-two DXT texture test (S-2). Both VPKs link the same
pinned vitaGL archive, built with `NO_SPLASHSCREEN=1` and `HAVE_ACCURATE_MSAA=1`. The app IDs are
`DAVG00088` for Shader Baker and `DAVG00089` for Graphics Probe.

## Build and deploy

Close the target app and enable VitaShell USB mode on the SD2Vita. In the repository, run:

```bash
./deploy.sh --target shader_baker --debug --drive E:
./deploy.sh --target graphics_probe --debug --drive E:
```

On Windows use `.\deploy.cmd` with the same arguments. Follow the deployer's output before
launching. For probes installed before ownership markers were added, follow the one-time
[probe upgrade instructions](../../docs/DEPLOYMENT.md#windows-and-developer-apps).

## Run on hardware

1. Install both updated VPKs. With the shader compiler available, run **Shader Baker** again
   ([its README](../shader_baker/README.md): since M3 step 3.1 it bakes the game's shader set too).
   The list shows a green mark per program and the line `PASS: WROTE ALL PROGRAMS AND MANIFEST.JSON`; it
   wrote `probe.bin` and `texture.bin` under `ux0:data/DAVG00087-shaders/`. Press Cross to leave the baker.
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

Shader Baker publishes all its files (the two probe programs, the game's programs and `manifest.json`) together
after every program has compiled and every temporary file has been written. If an interrupted bake leaves
`E:\data\DAVG00087-shaders\bake-pending`, keep the directory and run Shader Baker again with the compiler
available before copying or using the exports. The final `PASS` line confirms that the new files are ready. If
recovery fails, keep the files in the pending directory and check `baker.log`.
