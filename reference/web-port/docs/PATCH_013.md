# Patch 013 — single-player compatibility/performance candidate

Merge scp087-web over Patch 012. Changed files only; no original assets or dependency changes. Run `npm ci`, `npm test`, `npm run build`. Upload the contents of dist. Multiplayer backend is still intentionally absent.

## Implemented

- TV remote controls and TV-specific UI policy, alongside standard gamepads on desktop/mobile/TV.
- Touch look supports drag or a persisted right-joystick setting. Independent pointer ownership, resize/orientation cleanup, disconnect pause, deliberate controller switching and haptic cancellation.
- Native PNG texture uploads on devices with no BC/ETC extension. Only the selected texture representation is requested. Existing compressed uploads remain preferred. PNGs were already shipped; no transcoders/WASM/new images.
- A 1.2M-pixel phone/tablet and 2.1M-pixel desktop/TV render budget, bounded by GPU renderbuffer dimensions. This reduces framebuffer allocation without changing aspect/FOV or the fixed simulation clock.
- Conservative static-room clip/frustum culling, shared mesh buffers and locale-change resource disposal. Culling never gates event updates, collision, audio, enemy AI or RNG.
- WebGL context reconstruction from CPU state instead of page reload; user/platform pause remains owned independently.
- Audio channels now use Web Audio buffer sources instead of HTML audio elements, avoiding the documented OS/system-player issue. Pause/seek/loop/locale transport and stop-before-decode behavior have logic tests. No audio assets were re-encoded.

## Controls on TV

The TV remote emits one key at a time. Up cycles stopped / walking / sprinting automatically; Down stops movement. Left/Right turn. Tap/hold OK interacts. Hold OK for 600ms to enter/leave vertical-look mode; in that mode Up/Down aim vertically and locomotion stops. Gamepads retain ordinary dual-stick movement/look, A/RT interaction, LB sprint and Start pause.

Back during play opens pause. Back again from pause opens the platform-exit confirmation. Back from the main menu also opens confirmation. Confirming uses SDK EXIT. There is no browser Quit button. TV hides the shop and developer-game links and never initializes purchases or requests the developer catalog. Fullscreen is requested from a start gesture and remains accessible in settings. Menus have large TV focus outlines and four-arrow navigation.

## Verification and honest limits

See reports/block13-validation.json and block13-performance.json. Full logic/source fixtures and SDK/DOM/main-state tests pass. All 18 source-generated scheduler/waypoint routes match earlier RNG/actions/timers/audio-path hashes and ending milestones exactly, across three seeds, three starts and both locales. This is not a continuous collision/input/native-executable playthrough.

The host CPU benchmark is not GPU/device FPS. Runtime diagnostics expose metrics.summary and scene.renderStats; frame history is bounded to 120 samples. The render cap and 60Hz simulation remain independent.

**Not release-certified on every device.** Chromium execution was attempted; its launch is blocked by sandbox Unix-socket permissions. Safari/Firefox GPU rendering, physical TV remotes/controllers, Android/iOS/iPadOS interruptions/thermals and live SDK moderation still require device checks. Native executable parity T012/T109 also remains open.

**Audio memory gate remains open.** A decoded long stereo music track can be approximately 95 MiB at 48kHz, beyond the 16MiB cache budget because active buffers are separately retained. Concurrent active/pending buffers add to that peak. This patch does not misrepresent cache size as a bound on total memory. Before low-memory/mobile release, validate those peaks and, if necessary, implement preprocessed MP3 segment scheduling with verified seamless transitions. No untested codec segmentation, sample-rate downgrade or silent dropping of narrative channels was introduced to claim a smaller budget.

Chapter-specific mesh/audio staging beyond current selected-locale/on-demand requests remains an optimization acceptance item. The whole future game must not be declared device-approved merely because emulation passes.

This is the single-player candidate to test before networking, not a claim that all physical Block 13 gates are closed. See DEVICE_ACCEPTANCE.md for the requirements and test matrix.
