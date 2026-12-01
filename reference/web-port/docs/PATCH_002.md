# Patch 002 — Block 2 player feel and atmosphere

Merge this patch's `scp087-web/` over the project **after Patch 001**. No deletions or dependency installation changes are needed. All models, textures and MP3 files are unchanged and omitted.

```sh
npm test
npm run build
npm run dev
```

Use Node.js 24. Start/click the scene or press a key to unlock audio and begin. WASD/arrows move; hold **left Shift** to run; Escape pauses/resumes. Touch has separate movement, look, sprint, interaction and pause controls. Standard gamepad: left/right sticks move/look, left bumper runs, A/right trigger interacts, Start pauses/resumes. No jump or manual crouch was added.

## Block 2 implemented

- Source sprint eligibility, 1.7 multiplier, 230 stamina, drain/recovery order, overload, exhaustion timers, forced slowing/stopping and automatic camera lowering/recovery.
- Walking/running bob, side motion, roll, zoom pulse, fog timer and ending-mode camera variants. Rendering now respects the original RenderWorld-before-MouseLook phase: last completed camera pose plus current tick's shake is drawn, then the camera is prepared for the next frame. This corrects Patch 001's immediate camera rendering.
- Footsteps/running footsteps at source volume 0.6, landing cooldowns and breathing pools/timing. Source non-short-circuit breathing random consumption and left-associative AND/OR/XOR are retained.
- Intro light/fire ramp, original black fog ranges and multiplicative `GFX/fog.jpg` vignette. The recurring match blackout has its source fire-off/on cues, darkness, timer reset and feedback override.
- Previous-frame feedback uses separate RGBA8 read/write targets and a scene depth buffer. Targets reset on resize/pause; there is no read/write feedback loop or Gaussian blur substitution.
- Short effects use a bounded 16 MiB decoded cache and capped voices. The 22 effects needed by this slice occupy approximately 9.2 MiB decoded; the full soundtrack is not decoded. Long music, ambience and future radio channels stream through HTML media elements routed into the Web Audio graph. Channels support loop, volume, seek, completion, pause and resume. Music selection waits for the previous channel to finish as the source does.
- Camera listener transforms, world-to-audio handedness and inverse-distance positional routing. Player footstep emitters follow the collider. Native emitter visual scale is retained only as metadata: source `Object::emitSound` passes position/velocity, not entity scale, to the sound system; scaling the ambient pivot does not set its audible radius.
- Pointer-lock entry discards its initial recenter delta instead of jumping the view; held Escape repeats do not repeatedly toggle pause.
- Keyboard/touch/gamepad action parity, right-trigger interaction, separate sprint/pause buttons, multi-touch cancellation and controller Start-button pause/resume. Full menu/scare-specific pause eligibility remains its later lifecycle task.

The slice still has seven fixed original room instances. It remains in the source's pre-proceed state until the actual opening events are implemented: intro music and player effects play, while normal ambient scheduling is enabled by `gameStarted` rather than inventing a floor trigger. Global ambient, deep-music and second-area music states are implemented and force-tested, ready for the later event system.

## Tests

- `npm test`: **28 passing tests**, including all Block 1 regressions. An independent native C++ translation produces the included 1,800-tick stamina/exhaustion oracle; the browser TypeScript matches its state trace. Additional tests cover source boolean quirks, random-call consumption, camera cycles/frame phase, footsteps, analog maximum speeds, intro/light/fog/zoom, blackout ticks, ambient emitter RNG order, low-16-bit Blitz RNG and listener/distance transforms.
- `npm run build`: strict TypeScript and Vite production build pass.
- Chromium software-GPU integration checks pass: real streamed MP3 playback advances, pause preserves stream time, decoded memory is bounded, framebuffers survive resize/blackout without GL errors, touch move/look/sprint/interact work simultaneously, cancellation clears input, and emulated gamepad sprint/pause/resume and automatic control switching work.
- Full unchanged-asset checks were also run during this patch: 62 GLBs, 74 PNGs, 132 MP3s and 222 compressed-format upload checks passed in Chromium.
- The current Playwright Firefox executable is absent in this session, so this patch makes no new Firefox execution claim. Previous asset results remain historical; physical Firefox/Safari/iOS/Android/controller verification is still in its planned release block.

`BROWSERS=chromium SKIP_ASSETS=1 npm run test:browser` runs the focused browser checks on a development system with Playwright Chromium installed. The default browser command still requests Chromium and Firefox and includes all asset checks. Gamepad hardware and the SDK are emulated in automation; actual touch events and browser Web Audio/WebGL APIs are exercised.

## Backlog and fidelity status

`docs/SCP087_Implementation_Backlog.md` now tracks checked implementation tasks. T013–T024 are checked, and previously implemented T001–T011 are checked retroactively. T012 remains unchecked because it explicitly requires original desktop executable comparison. Checked implementation rows do **not** claim native audiovisual or bit-exact equivalence; final native-reference approval remains separate and visible. Future task IDs/requirements remain in place.

The required shared random helper was introduced early to preserve Block 2 sound/blackout behavior. It uses Blitz's actual Park–Miller state transition and **low-16-bit output**, not a generic normalized Park–Miller stream. Full seed-identical map generation and generation/random-state integration remain Block 3: absent generation calls mean this development slice does not claim the same complete-run RNG trace as the original executable.

No native original EXE was run. Exact original screenshots, collision tolerances, FMOD/Web Audio perceptual differences, Doppler details, MP3 loop-gap behavior on actual mobile decoders and full device/browser parity are not certified by these internal tests. See T012 and the later fidelity/device gates. The approval gap is recorded rather than silently converting implementation checkboxes into a 1:1 claim.

## Source evidence

Original `game.bb`: sound pools 520–608; vignette/fog 659–684; intro ramp 858–891; music/fog 1007–1038; sprint/exhaustion 1040–1105; match timer and recovery 1109–1122; camera/footstep behavior 1139–1207; ambient/landing 1227–1269; feedback strengths 1283–1300; render/mouse-camera phase at 1283 and 1850–1868. `dreamfilter.bb`: previous-frame overlay and framebuffer copy.

Engine references: `bbruntime/bbmath.cpp` (RNG), `compiler/parser.cpp` (equal-precedence left-associative boolean operations), `blitz3d/object.cpp` (sound emitters), `blitz3d/listener.cpp`, `gxruntime/gxaudio.cpp` at https://github.com/blitz-research/blitz3d . The oracle generator is included as `tests/fixtures/block2-oracle.cpp`; regenerate its CSV with a native C++ compiler if needed. Neither the browser nor normal test execution requires that compiler or WASM.
