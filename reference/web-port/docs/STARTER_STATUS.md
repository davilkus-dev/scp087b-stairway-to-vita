# Current project status — Patch 013 single-player candidate

Mobile/gamepad/TV controls, TV feature restrictions, PNG capability support, frame budgeting/culling, locale GPU cleanup, context reconstruction and Web Audio transport are implemented and internally tested. The full source-oracle suite and exact 18-route generated scheduler regression pass.

Do not claim universal compatibility or final release approval: physical Safari/Firefox/mobile/TV/controller execution and GPU/FPS/thermal/audio-memory budgets remain open. The longest decoded stereo track can require about 95 MiB at 48 kHz outside the 16 MiB cache budget. T012/T109/native comparison and the stated Block 13 external/performance rows remain unchecked. No multiplayer backend was added.

Read PATCH_013.md and DEVICE_ACCEPTANCE.md before publishing. Hold further networking work until the single-player candidate's open gates are resolved.
