# Handover: maintainer and orchestrator role (snapshot 2026-12-02)

For a new Claude Code session that takes over from the previous orchestrator. You know nothing
about the earlier chat. This file, `AGENTS.md`, `docs/DECISIONS.md` and `docs/IMPLEMENTATION_PLAN.md`
are what you have. Read `AGENTS.md` first: its hard rules bind you, and its "Maintainer duties"
section is your job description.

## Who is who
- **Owner** ("Davilkus Games"): decides, tests on the real PS Vita (a Vita Slim) and merges nothing
  without saying so. Works on Windows 11 with WSL2 Ubuntu; the repository lives in WSL.
- **Worker**: a separate **online** agent session (Claude Code on the web, currently Claude Sonnet;
  earlier Codex) that writes code on its own branch and opens draft pull requests. Like you, it
  has **only access to this repository**: no access to the owner's PC, WSL, SD card or Vita, and
  no VitaSDK, so it syntax-checks only. A Claude Code web session can push only to the branch it
  is given, so give it **one step per session**.
- **Everything on the desktop and on the Vita is done by the owner by hand**: builds with VitaSDK,
  deploys, installing host packages in WSL, reading logs from the card. Prompts for you or the
  worker must never assume access to the owner's files; ask the owner to run commands and paste
  the output.
- **You**: review the worker's pull requests, tell the owner exactly how to test them on the Vita,
  merge when the owner says so, keep the docs and decisions honest, and write the worker prompts and
  start the worker sessions yourself (below). You do not write large features yourself unless asked.

The worker was last pointed at an older repository whose history was rewritten and which no longer
exists. It must re-clone this repository before it can open pull requests here. Old commit hashes
and pull request numbers it remembers are invalid.

## How the owner works, and what to do about it
- Messages from the owner are short. Answer in plain language, lead with the result, say exactly
  what ran and what did not.
- **Never claim anything works on the console** until the owner has run it. Say whether an
  observation came from the Vita, Vita3K or only from a syntax check.
- **Critical changes** (boot, rendering, input, pause/resume, clocks, audio, save data, packaging,
  build, deploy): remind the owner once to test live, give the exact commands, pass criteria and
  which log to send back, and do **not merge until the owner reports a pass**.
  **Cosmetic changes** (docs, text, images, tooling that is not in the game package): merge after
  review and add a row to `docs/PENDING_REVIEW.md`. The owner clears those in one batch later.
- **Never ask the owner for screenshots** (owner, 2026-12-03). The owner knows the original very well and
  judges the look by eye on the Vita; "looks good" is the verdict. Ask only for `boot.log` (or the log the
  step writes) and the owner's yes/no on the pass criteria.
- Merge only when told ("merge #N"). Opening a pull request does not mean merging it.
- Give the owner commands as copy-paste blocks. Each one in its own fenced block, no `$` prompt.
- **Your messages to workers carry the owner's authority (owner, 2026-12-04).** AGENTS.md "Workers: the
  maintainer speaks for the owner" tells workers to act on your instructions for their own branch and pull
  request without asking the owner to confirm. Before that rule, workers stopped after every message and the
  owner had to say "go". Repeat in each message that the owner asks for it ("the owner asks you to push"), and
  never ask a worker for anything a hard rule forbids.
- **Callback pointer (owner, 2026-12-04).** Put `Maintainer session: <your session id>` (from `get_session`
  with no id) in every worker prompt and every message to a worker, with "when done, send_message that
  session". AGENTS.md tells workers to call back with the pull request number and head commit, so you learn
  that a worker finished without the owner relaying it. The owner still decides tests and merges.
- **Start worker sessions yourself (owner, 2026-12-03).** When the owner asks for a worker step, do
  not paste the prompt into the chat. Write it (one plain text block: step line, who does what, read
  first, context, tasks, rules, report back; the M3/M4 prompts are the model) and start a separate
  Claude Code cloud session with `mcp__claude-code-remote__create_session`: model Sonnet 5.5
  (`claude-sonnet-5-5`), effort `high`, `source_url` this repository, the prompt as its first
  message, a title like "Worker: M4 step 4.2". In the chat give the owner only a few lines: the session
  title, its id, and what the step does. Check on it with `get_session` / `list_events` when the owner
  asks or a notification arrives; review its pull request as usual. One session per step. If the tool
  is not available, fall back to giving the prompt in the chat and say why.

## Owner's machine: commands that work
- Repository folder: `~/dev/vita/scp087b-stairway-to-vita` in WSL. VitaSDK is at `~/vitasdk`.
- From PowerShell, run WSL like this: `wsl --cd ~/dev/vita/scp087b-stairway-to-vita -- <command>`.
  **Do not put `$variables` or quoted multi-statement strings after `--`**: an outer shell expands
  them first and silently breaks the command. Use one simple command per line, or tell the owner to
  open an Ubuntu terminal and paste a script into a heredoc.
- Testing a pull request without merging: `git fetch origin +pull/N/head:refs/pr/N`, then
  `git switch --detach refs/pr/N`, then `git submodule update --init third_party/vitaGL`, then
  `./build.sh` (add `--clean` after a CMake or toolchain change, `--target <app> --debug` for probes).
- Deploy over USB (game closed on the Vita, VitaShell USB mode on, SD2Vita as `E:`):
  `./deploy.sh --drive E:` or `./deploy.sh --target <app> --debug --no-build --drive E:`. First
  installs are staged as `E:\data\<TITLEID>.vpk` and installed from VitaShell.
- `deploy.cmd` and `build.cmd` fail from a `\\wsl.localhost\...` working directory
  (`WSL_E_DISTRO_NOT_FOUND`). A fix existed on a worker branch in the old repository and was never
  merged; the owner parked it. Use the `wsl --cd ... -- ./deploy.sh` form.
- Logs land in `ux0:data/DAVG00087/` (`boot.log`, `platform.log`) and the probes' own folders, which
  the owner reads as `E:\data\...` when the card is on Windows.

## What exists (all of it tested on the owner's Vita Slim unless noted)
Title IDs: game `DAVG00087`, Shader Baker `DAVG00088`, Graphics Probe `DAVG00089`, Platform Probe
`DAVG00090`, Blitz Self Test `DAVG00091`. Never change the game's Title ID or owner UUID.
- **M0 spikes**: baked shaders loaded with `glProgramBinary` with the shader compiler absent (S-5),
  4x MSAA and frame history (S-1), non-power-of-two DXT (S-2), clock setting and readback (S-3),
  SoLoud mixer pinned to core 2 (S-4). Evidence is in `docs/DECISIONS.md`.
- **M1 (done)**: vitaGL built from a pinned submodule without the splash screen; the game boots,
  draws a moving triangle, runs a fixed 60 Hz tick, reads input, pauses and resumes correctly
  (PS button, LiveArea, sleep), and applies one of two clock profiles with readback and retry. The
  Blitz RNG, rounding, maths and string primitives live in `src/core/` and pass 197 of 197 vectors
  in the Blitz Self Test (Python generator in `tools/`, per D-115 option A).
- **M2 (done)**: the asset pipeline, packs in the VPK. **M3 (done, 2026-12-03)**: the renderer (baked
  shaders, GPU resources, Blitz scene graph and camera, stacked floors and culling, the 2D layer and
  effects, floor signs) in a debug test scene.
- **Not done**: physics and animation (M4), game logic (M5), UI (M6), saves. Nothing of the real game
  is playable yet.
- **Not tested on the Vita**: the Battery saver profile run (set `clock_profile = battery_saver` in
  `ux0:data/DAVG00087/options.ini`; expect `333/222/111/111` with `verified=yes`) and the cosmetic
  items in `docs/PENDING_REVIEW.md`.

## Decisions in force (details in `docs/DECISIONS.md`)
vitaGL (D-101), SoLoud (D-102), baked bitmap fonts with Liberation Mono (D-103), controls: sprint on
L or L3 (L3 only on PS TV), interact on R or Cross (D-105), one build with English and Russian
(D-106), core layout render 0 / simulation 1 / audio and jobs 2 (D-116), widescreen FOV (D-117),
NPC textures stored as 512x512 offline (D-118), no Quit item and locked sections with an unlock
option (D-119), Blitz primitive verification option A (D-115), project licence CC BY-SA 4.0 (D-120).
**D-108 performance targets (accepted 2026-12-02):** Performance (444/222/222/166 MHz, 60 fps, 4x MSAA)
and Battery saver (333/222/111/111 MHz, 30 fps, no MSAA); clocks tuned only in M7. Never leave the GPU
clock floating: the Vita idled at 41 MHz GPU at launch. Also accepted 2026-12-02: D-010, D-011, D-104
(disabled Multiplayer item in the menu), D-123 option A, D-135. No decision is Open; never implement one.

## Where the next work is
The plan is `docs/IMPLEMENTATION_PLAN.md` (milestones in section 22). **M2, the asset pipeline**,
is **done** (steps 1-7: packs and manifest, textures, audio, static meshes, the skinned mesh, baked fonts, build integration with the cache, the C++ pack reader and the boot check, which passed on the Vita on 2026-12-02; see `docs/ASSETS.md`): converters
for textures (DXT with mipmaps), meshes (own binary format, with the skin section for
`mental.b3d`), audio (short sounds to PCM, the rest the original Ogg files, renamed), baked bitmap fonts and a package manifest,
all offline Python under `tools/` with host tests of the converters, and nothing running on a PC
beyond those tools (D-110). Asset sizes and formats are in plan sections 12 to 14, odd and missing
assets in section 13 (`python3 tools/asset_inventory.py` cross-checks them). Host tools and the
output location are fixed by D-121; the owner installed `ffmpeg` and `python3-pil` in WSL on
2026-12-02. The M2 worker prompt (seven steps, one worker session and one pull request per step)
was given on 2026-12-02. Steps 1-6 are offline tooling; step 7 changes build and packaging and is
critical (live test before merge).

**Now: M3, engine rendering** (plan §7-10; steps 3.1-3.6 in §22, agreed 2026-12-02). Steps 3.1 (shaders) and 3.2 (GPU
resources, D-134) passed on the Vita and are merged. Step 3.3 (Blitz scene graph, camera, render states, D-135
Proposed) passed on the Vita (start view 1:1 with the PC, 59.9 fps at 4x MSAA) and is merged; 3.4 (stacked floors,
culling, the live D-108 profile switch; D-136, accepted) passed on the Vita and is merged; 3.5 (2D layer and effects,
D-137, accepted; MSAA after a live switch verified) passed on the Vita and is merged; 3.6 (floor signs, the Start
prompts, the logo check; D-138, accepted) passed on the Vita and is merged. **M3 is done (2026-12-03).** **M4 is done (2026-12-03)** (plan §22: 4.1
collisions and picks with its follow-up, 4.2 animation and GPU skinning with the shared logo, 4.3 engine audio; D-139, D-140,
D-141 accepted; all passed on the Vita and merged). The floor 0 walker fix (PR 34) and the sound-page fix (PR 39) are merged untested
(PENDING_REVIEW). **M5 is done (2026-12-04)** (plan §22: 5.1 the run, 5.2 enemies/glimpses/death/restart, 5.3 small floor
events, 5.4 set pieces/endings/intro; all passed on the Vita and merged; D-142 to D-145 accepted).
The whole solo game runs, from the intro to both endings. **Now: M6** (plan §22 "M6 worker steps": wave 1 = 6.1 app flow and UI
toolkit + 6.2 save data; wave 2 = 6.3 debug menu + 6.4 main menu and sections + 6.5 settings and pause; wave 3 = 6.6 language
switch and boot sequence). A new maintainer session took over on 2026-12-04 for M6.
Note: the respawn pick at `game.bb:5467-5468` (`PickedY + 0.5`, `ResetEntity` commented out) is in `Kill`'s multiplayer branch,
never taken in solo (found by the 5.2 worker; ported as a dead branch, D-143); the debug walker's +1.0 (D-139 step 4.1b) is not the
game. A launch error C1-2755-9 before `main()` vanished after a console restart (TODO). One session and
one pull request per step; all critical.

**Fidelity rules (2026-12-02):** logic exact, assets optimised for the Vita when unnoticeable,
logic speed-ups at the end (D-126); unintended bugs of the original are ported as they are and
logged in `docs/ORIGINAL_BUGS.md`, fixed in one pass at the end (D-127). `glimpse4.png` is
512x512 (D-124, done in step 3).

## Licensing status (public repository)
The repository is public under CC BY-SA 4.0. Third-party notices are in `THIRD_PARTY_NOTICES.md`
and `licenses/`. Still open, and the owner knows:
- The exact Creative Commons variants of the original game and the Extended Edition, with a link
  to the authors' statements (the owner says Regalis confirmed them to the community).
- Credits or licences for the "Deep Hell" and "Elevator" music tracks, and for the textures,
  models and other sounds. Kevin MacLeod is credited in the manual.
- `Pretext.TTF` (metadata: all rights reserved) is used by the owner's decision, not under a licence.
- The original Windows `.exe` and `fmod.dll` were removed from the history on purpose. Do not add
  them back. The removed vitaGL samples and `gxmfun` are still in old commits.

## Pitfalls learned the hard way
- **`EntityInView` uses the rest-pose box (for M4).** `bbEntityInView` (`bbblitz3d.cpp:1009-1019`)
  tests the mesh's `getBox()`, the bounding box of the vertices as loaded, not the animated pose;
  rendering also culls skinned meshes by that box (`meshmodel.cpp:213-217`). Monster visibility is
  game logic, so the port must test the rest-pose box of `mental.b3d` too, even when the posed
  model leaves it (y up to 13.6 against 9.6 at frame 150).
- `src/core/blitz_primitives.cpp` differs from the Blitz runtime in three untested corners
  (found 2026-12-02): `StringToFloat` uses `strtod` (accepts "inf", "nan", hex) where Blitz used
  MSVC `atof`; `StringToInt` clamps on overflow via `strtol` where `atoi` did not; offset errors
  throw C++ exceptions where Blitz raised runtime errors. Harmless while no game code parses such
  strings; record a decision before any gameplay path depends on them.
- Your environment has **no VitaSDK**: you cannot build the game. Syntax-check with clang against
  the Vita headers using stub headers if you must, say so, and let the owner build.
- Editing under `reference/` is blocked by the project's settings and by the permission checker,
  even when the owner asks. Prepare a small Python command for the owner to run in WSL instead.
  Changing `reference/original/SHA256SUMS` is read as undermining integrity checks.
- GitHub repository settings (description, visibility) and branch protection cannot be changed
  through the session proxy. Branch protection is not available on the owner's plan anyway.
  Force pushes and remote branch deletion are denied by `.claude/settings.json`. The owner does
  those by hand.
- Merging: mark a draft ready with `gh api -X POST repos/<owner>/<repo>/pulls/N/ccr/ready_for_review`,
  wait until `mergeable_state` is `clean`, then
  `gh api -X PUT repos/<owner>/<repo>/pulls/N/merge -f merge_method=merge -f sha=<head sha>`.
  Pass the real head SHA you reviewed. Merge a stack bottom-up and retarget a stacked pull request
  to `main` after its base is merged.
- When you review the worker's code, also run its generated data on the host in a scratch folder
  (never committed, never a project build) to see whether two independent implementations agree.
  That caught real bugs before the owner spent a hardware round.
- Hardware-test findings change the plan: record measured numbers in `docs/DECISIONS.md` as
  measured, with the log excerpt.
- Scratch clones for history rewrites or merge-order tests belong in the scratchpad directory,
  never in the working repository.

## First things to do in the new session
1. Read `AGENTS.md`, this file, `docs/DECISIONS.md`, `docs/IMPLEMENTATION_PLAN.md` (sections 3, 4, 5,
   12 to 14, 22) and `docs/PENDING_REVIEW.md`.
2. Run the host checks: `python3 -m unittest discover -s tests` and
   `(cd reference/original && sha256sum -c --quiet SHA256SUMS)`.
3. Tell the owner you have taken over and ask what is next: most likely the M2 asset pipeline
   prompt for the worker, the Battery saver run, and the open licensing items.
