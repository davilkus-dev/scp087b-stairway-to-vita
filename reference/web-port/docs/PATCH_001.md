# Patch 001 — Block 1 playable staircase

Apply over the original `SCP087_WebGL_Starter.zip` project. Extract beside the existing `scp087-web` directory and merge/overwrite the supplied paths. Alternatively copy the contents of this patch's `scp087-web/` directory into your repository root. No files need deletion. No dependency changes; no texture/model/audio files are included because those assets are unchanged.

```sh
npm test
npm run build
npm run dev
```

Node.js 24 is recommended for native TypeScript logic-test imports. Use `?platform=local` for the production preview, as before. WASD and arrow keys move; click the canvas to capture the mouse; Escape releases it. Touch controls and standard gamepad sticks drive movement/look. The player cannot sprint/jump: sprint/stamina belongs to Block 2, and the original has no jump action.

## Implemented

- Independent fixed 60 Hz simulation and existing 60 FPS browser render gate, bounded catch-up and pause reset.
- Original entry room plus six repeated original staircase instances. Two GLB mesh resources are shared across seven instances. Start door and wall label use original source transforms and assets.
- Static GLB scene hierarchy, accessor strides/types, primitive materials, original compressed textures, optional ETC alpha plane and source tint. UVs are retained from the conversion. This block's rooms need opaque ambient-lit materials; advanced event materials remain later work.
- Gameplay in original left-handed coordinates; reflected GLB Z for collision, right-handed rendering, alternating `(0,-2*n,0)` / `(8,-2*n,-7)` placement and 180-degree odd-room turn.
- Source spawn `(-2.5,-1,-0.5)`, yaw -90, camera offset +0.58, clip range 0.001-10. Projection uses Blitz's actual width/height frustum rule: 90-degree horizontal FOV at zoom 1.
- Player ellipsoid 0.2/0.72/0.2. Continuous face/edge/vertex sweeps, collision groups, wall/corner sliding, ground and ceiling contacts, no ray-only ground replacement.
- Source ordered backward/forward/left/right movement with 0.016/0.02/0.012 increments; opposing forward/back keys intentionally leave a net forward increment. No keyboard diagonal normalization.
- Gravity -0.004 per tick; source-style previous-world contact reading and accumulated movement before collision resolution.
- Five-sample mouse smoothing, sensitivity 0.75 from original options, invert-Y support and +/-70 pitch limits. Movement precedes mouse-look update as in the Basic loop.
- Native TypeScript logic modules; separate SDK JavaScript bridge remains intact. The audio subsystem is initialized but footsteps/music are Block 2.

## Internal verification

`npm test`: 16 passing tests. Includes independent source-transliterated movement checks across 600 ticks, source-line/constant fixtures, actual original X vertices vs GLB Z conversion, 30/60/120/144 Hz traces, pause/catch-up, walk/back/strafe/diagonal/opposing input, look smoothing/clamps, gravity/landing, ceiling/wall/corner/edge sweeps, collision categories and a three-flight route across even/odd source rooms.

`npm run build`: strict TypeScript and production Vite build pass.

`npm run test:browser`: Chromium software GPU checks cover textured scene rendering with no GL error, actual keyboard movement/grounding, lifecycle/SDK stub, audio/font loading, touch events and simulated gamepads. Asset tests verify all 62 GLBs, 74 PNGs, 132 MP3s and 222 supported compressed-family uploads. Headless Firefox asset decode/structure checks pass; its WebGL context is unavailable in this Linux environment. This is not a claim of physical device testing.

The fixtures retain relevant original Basic excerpts and original X vertex data with source hashes, so logic/source checks are repeatable without bundling the entire source archive in every patch. Test tolerances account for single-precision stores and collision separation.

## Fidelity status — implementation versus native approval

T001-T011 have implementations and internal checks. **T012's desktop executable reference recording/side-by-side approval is still pending.** No original executable was run here. Do not mark native 1:1 behavior or visual parity as approved yet. This is the complete Block 1 implementation slice, not a claim that its final external acceptance gate was observed.

The swept-ellipsoid solver is a new implementation, not the Blitz collision engine. Native collision epsilon/contact ordering, x87 floating-point behavior and integer rounding at ties require executable comparison for final equivalence. Internal numeric fixtures currently use single-precision stores and nearest-even integer conversion consistent with the compiler's FISTP emission. The original camera implementation was checked directly; it is not a guessed modern-engine FOV.

Source references: original `game.bb` collision/radius declarations at 397-433 and 644-652; initialization at 474-492 and 801-832; movement/gravity at 1124-1269; look at 1886-1941; room placement at 2042-2055; original `options.ini` sensitivity. Engine evidence: https://github.com/blitz-research/blitz3d/blob/master/blitz3d/camera.cpp and https://github.com/blitz-research/blitz3d/blob/master/compiler/codegen_x86/codegen_x86.cpp .

The initial ambient/fog rendering is a useful quiet-room baseline. Full original intro light ramp, camera bob/roll/zoom, vignette/feedback, footsteps, stamina and periodic blackout are explicitly Block 2 or later tasks and are not silently approximated as completed here. Procedural generation/sign randomness starts in Block 3; this slice intentionally uses fixed adjoining rooms.

## Patch policy

This ZIP contains only added/modified project files relative to the delivered starter, plus this report and a machine-readable changed-file manifest. Unchanged assets/dependencies/build output are omitted. The working directory remains complete. Later patches will compare against this patch's resulting file hashes. Apply patches in order and run the included tests after each merge.
