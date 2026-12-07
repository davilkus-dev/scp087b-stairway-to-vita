# Handover: maintainer (orchestrator) — state and how-to (snapshot 2026-12-04)

For a new maintainer session that knows nothing of earlier chats. Rules, roles, models and your duties are in
`AGENTS.md` (read it first; nothing here overrides it). This file holds the state, the owner's workflow, the commands
and the pitfalls. Then read `docs/DECISIONS.md` (index first), `docs/IMPLEMENTATION_PLAN.md` (§3-5, §12-14, §22) and
`docs/PENDING_REVIEW.md`.

## Who works where
- **Owner** ("Davilkus Games"): Windows 11 + WSL2 Ubuntu, repository at `~/dev/vita/scp087b-stairway-to-vita`, VitaSDK
  at `~/vitasdk`, a Vita Slim with SD2Vita. Does by hand everything on the PC and the Vita: builds, deploys, host
  packages, reading logs from the card. Runs no Claude tool on that PC (owner's choice): never assume access to it; ask
  for command output.
- **You and the workers** run in Claude Code cloud sessions with only this repository. The environment's setup script
  installs the pinned VitaSDK, so every session **can build the game** (D-147), but none can run it: the console test
  is the owner's. A cloud session pushes only to the branch it was given, hence one step per worker session.
- **GitHub Actions** builds every pull request and push to `main` (`.github/workflows/build.yml`); the run's artifact `game-vpk`
  is the VPK the owner can deploy without building.

## How the owner works
- Short messages. Answer in plain language, result first, say exactly what ran and what did not, and whether an
  observation came from the Vita, Vita3K, a build or only a host test.
- Merge only on "merge #N"; an open pull request is not a merge request. Critical vs cosmetic: AGENTS.md, Maintainer duties.
- Commands as copy-paste blocks, one per fenced block, no `$` prompt.
- Messages to workers carry the owner's authority (AGENTS.md, Workers). Say so in each message ("the owner asks you to
  push") and never ask a worker for what a hard rule forbids.

## Starting a worker
When the owner asks for a worker step, start it yourself; do not paste the prompt into the chat.
1. `get_session` (no id) gives your session id.
2. `create_session`: `model` `claude-sonnet-5-5`, `effort` `medium`, `high` or `xhigh` (your pick for the step's difficulty; never `low` or `max`), `source_url` this repository, title `Worker: M6 step
   6.x`, the prompt as first message.
3. In the chat give the owner only the title, session id and what the step does. Check on it with `get_session` /
   `list_events` when the owner asks or a callback arrives; review its pull request as usual.
4. If `create_session` is unavailable, give the prompt in the chat and say why.

Prompt template (one plain text block; AGENTS.md is loaded by the worker, so do not repeat its rules):
```
Worker: M<m> step <s> — <title>. Branch: the one this session was given. Maintainer session: <session id>.
Read first: AGENTS.md, then <plan § / decisions / files for this step>.
Context: <what exists, what the previous steps left, owner decisions that apply>.
Tasks: <numbered, each with its acceptance check>.
Not in this step: <scope limits>.
Deliver: build (tools/ci/check.sh), draft pull request with what was built and tested, the Vita test (commands,
pass criteria, log lines to look for), choices the docs do not settle; DECISIONS.md entry (Proposed) if needed;
SOURCE_MAP.md port targets. Then call back the maintainer session.
```

## Owner's machine: commands that work
- From PowerShell: `wsl --cd ~/dev/vita/scp087b-stairway-to-vita -- <command>`. Never put `$variables` or quoted
  multi-statement strings after `--` (the outer shell expands them and silently breaks the command): one simple command
  per line, or an Ubuntu terminal with a heredoc.
- Test a pull request without merging: `git fetch origin +pull/N/head:refs/pr/N`, `git switch --detach refs/pr/N`,
  `git submodule update --init third_party/vitaGL`, `./build.sh` (`--clean` after a CMake or toolchain change,
  `--target <app> --debug` for probes). Or download the CI artifact `game-vpk` of the pull request's last run.
- Deploy over USB (game closed, VitaShell USB mode, SD2Vita as `E:`): `./deploy.sh --drive E:`, or
  `./deploy.sh --target <app> --debug --no-build --drive E:`. First installs are staged as `E:\data\<TITLEID>.vpk` and
  installed from VitaShell.
- `deploy.cmd` / `build.cmd` fail from a `\\wsl.localhost\...` working directory (`WSL_E_DISTRO_NOT_FOUND`); a fix on a
  worker branch of the old repository was never merged (parked by the owner). Use the `wsl --cd ... -- ./deploy.sh` form.
- Logs: `ux0:data/DAVG00087/` (`boot.log`, `platform.log`) and the probes' folders; on Windows `E:\data\...`.

## State
Title IDs: game `DAVG00087`, Shader Baker `DAVG00088`, Graphics Probe `DAVG00089`, Platform Probe `DAVG00090`, Blitz Self
Test `DAVG00091`.

| Milestone | Content | Status |
|---|---|---|
| M0 spikes | baked shaders via `glProgramBinary` without the compiler (S-5), 4x MSAA + frame history (S-1), NPOT DXT (S-2), clock set + readback (S-3), SoLoud mixer on core 2 (S-4) | passed; evidence in DECISIONS |
| M1 | pinned vitaGL without splash, boot, fixed 60 Hz tick, input, pause/resume (PS button, LiveArea, sleep), clock profiles with readback and retry; Blitz RNG/rounding/maths/strings in `src/core/`, 197/197 vectors in the Blitz Self Test (D-115 option A) | passed on the Vita |
| M2 | asset pipeline (packs, manifest, textures, audio, meshes, skinned mesh, fonts, build integration, pack reader, boot check; `docs/ASSETS.md`) | passed 2026-12-02 |
| M3 | rendering: 3.1 shaders, 3.2 GPU resources (D-134), 3.3 scene graph/camera (D-135; start view 1:1 with the PC, 59.9 fps at 4x MSAA), 3.4 stacked floors/culling/profile switch (D-136), 3.5 2D layer and effects (D-137), 3.6 floor signs/prompts/logo (D-138) | passed, done 2026-12-03 |
| M4 | 4.1 collisions and picks (+ follow-up), 4.2 animation and GPU skinning + shared logo, 4.3 engine audio (D-139-D-141) | passed, done 2026-12-03 |
| M5 | 5.1 the run, 5.2 enemies/glimpses/death/restart, 5.3 small floor events, 5.4 set pieces/endings/intro (D-142-D-145) | passed, done 2026-12-04; the whole solo game runs from the intro to both endings |
| **M6** | plan §22 "M6 worker steps": wave 1 = 6.1 app flow + UI toolkit, 6.2 save data; wave 2 = 6.3 debug menu (D-146), 6.4 main menu and sections, 6.5 settings and pause; wave 3 = 6.6 language switch + boot sequence | **waves 1 and 2 passed and merged** (2026-12-05/06: PR 55 save data D-149, PR 56 app flow + toolkit D-150, PR 59 main menu D-151, PR 60 settings + pause D-152, PR 61 debug menu D-153); wave 3 (6.6) next; all steps critical |

- **M6 step 6.6 (D-154, Proposed) is on its branch/PR, built but never run on the Vita:** the owner's test decides (boot image, first frame, the video with sound, skipping, the card, loading, the language switch with the Russian voice, the control hints, `BOOT:` timings).
- Merged untested (PENDING_REVIEW): floor-0 walker fix (PR 34), sound-page fix (PR 39), CI and agent docs (D-147).
- Not tested on the Vita: the Battery saver profile (press Start in the debug scene to switch; the Mode is saved in the save data since
  M6 step 6.2; expect `333/222/111/111` with `verified=yes` at start and every resume) and the other PENDING_REVIEW rows.
- A launch error C1-2755-9 before `main()` vanished after a console restart (TODO).
- The respawn pick at `game.bb:5467-5468` (`PickedY + 0.5`, `ResetEntity` commented out) is in `Kill`'s multiplayer
  branch, never taken in solo (ported as a dead branch, D-143); the debug walker's +1.0 (D-139 step 4.1b) is not the game.
- M6 wave 2 runs three workers in parallel: let 6.1 fix the shared interfaces (screen registry, settings keys) so 6.3-6.5
  add their own files and collide only in `CMakeLists.txt`; a combined test build of a wave (as 5.3 + 5.4) saves Vita rounds.
- **M6 groundwork settled 2026-12-05 (D-148):** settings and progress in the system save data (D-014/D-114 corrected),
  Liberation Mono menu font, generated button symbols, touch in the menu toolkit, debug combos picked by the owner at 6.3,
  gamma slider in 6.5. **Before 6.6, ask the owner** for the splash wording, credits card and menu placeholders.
- `docs/DECISIONS.md` ends with "Inconsistencies to settle" (stale lines found 2026-12-04): clear them when you touch an entry.

## Licensing (public repository, CC BY-SA 4.0)
Notices in `THIRD_PARTY_NOTICES.md` and `licenses/`. Open, and the owner knows: the exact CC variants of the original
game and the Extended Edition (with a link to the authors' statements; the owner says Regalis confirmed them to the
community); credits or licences for the "Deep Hell" and "Elevator" tracks and for textures, models and other sounds
(Kevin MacLeod is credited in the manual); `Pretext.TTF` (metadata: all rights reserved) is used by the owner's decision,
not under a licence. The original Windows `.exe` and `fmod.dll` were removed from history on purpose: never add them
back. The removed vitaGL samples and `gxmfun` are still in old commits.

## Pitfalls
- **`EntityInView` uses the rest-pose box.** `bbEntityInView` (`bbblitz3d.cpp:1009-1019`) tests the mesh's `getBox()`
  (vertices as loaded, not the animated pose); rendering also culls skinned meshes by it (`meshmodel.cpp:213-217`).
  Monster visibility is game logic, so the port tests the rest-pose box of `mental.b3d` even when the posed model leaves
  it (y up to 13.6 against 9.6 at frame 150).
- `src/core/blitz_primitives.cpp` differs from the Blitz runtime in three untested corners: `StringToFloat` uses
  `strtod` (accepts "inf", "nan", hex) where Blitz used MSVC `atof`; `StringToInt` clamps on overflow (`strtol`) where
  `atoi` did not; offset errors throw C++ exceptions where Blitz raised runtime errors. Harmless while no game code
  parses such strings; record a decision before a gameplay path depends on them.
- Editing under `reference/` is blocked by the settings and the permission checker even when the owner asks: give the
  owner a small Python command to run in WSL instead. Changing `reference/original/SHA256SUMS` reads as undermining
  integrity checks.
- GitHub repository settings (description, visibility) and branch protection cannot be changed through the session
  proxy (and branch protection is not on the owner's plan). Force pushes are denied. Remote branches are deleted only with
  `tools/ci/prune_branches.sh --delete` (merged, no open pull request), after every merged block. From a cloud session
  the GitHub REST API refuses ref deletion (HTTP 403, 2026-12-04), so the script uses `git push --delete`; if that is
  refused too, the owner runs the script in WSL (needs `gh` logged in).
- **GitHub deletes a pull request's branch automatically when it is merged** (repository setting, owner 2026-12-05). So
  `tools/ci/prune_branches.sh` right after a merge may print `gh: Not Found (HTTP 404)` (the branch vanished between its
  listing and its check) or find nothing to delete. That is expected, not an issue: do not report or warn the owner about
  it. Re-run the dry run once if you want a clean listing.
- Merging: `gh api -X POST repos/<owner>/<repo>/pulls/N/ccr/ready_for_review`, wait for `mergeable_state` `clean`, then
  `gh api -X PUT repos/<owner>/<repo>/pulls/N/merge -f merge_method=merge -f sha=<reviewed head sha>`. Merge a stack
  bottom-up; retarget a stacked pull request to `main` after its base is merged.
- When reviewing, also run the worker's generated data on the host in a scratch folder (never committed) to see whether
  two independent implementations agree: it caught real bugs before a hardware round.
- Hardware findings change the plan: record measured numbers in `docs/DECISIONS.md` as measured, with the log excerpt.
- Scratch clones (history rewrites, merge-order tests) go to the scratchpad, never the working repository.
- Earlier workers (some on Codex) used an older repository whose history was rewritten; its commit hashes and pull
  request numbers are invalid here.
- CI uses the pinned SDK of D-147, the owner's WSL its own `~/vitasdk`: a failure only one side shows may be an SDK
  difference.

## First things in a new maintainer session
1. Read as above. 2. Check that `~/vitasdk` exists (else `bash tools/ci/cloud_setup.sh`) and run `tools/ci/check.sh`
(or `--no-build`). 3. Tell the owner you took over and ask what is next (likely an M6 wave, the Battery saver run, the
PENDING_REVIEW batch, the licensing items).
