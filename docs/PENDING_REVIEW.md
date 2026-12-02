# Pending review

Cosmetic changes merged without a live test on the PS Vita. The owner checks them together at a
later session; then each verified entry is removed. Critical changes are never listed here: they
are tested on the console before they are merged (see AGENTS.md, "Maintainer duties").

| Change | Commit | What to check | Added |
|---|---|---|---|
| E-manual pages re-rendered in Liberation Mono, controls pages follow D-105 | [`bbed382`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/bbed382c2cafe0f6047c03a81174962ce1dde9a8) | Install the game VPK and open the manual from LiveArea: English and Russian pages are readable, Cyrillic is intact, nothing is cut off, controls page matches D-105 | 2026-12-01 |
| Plan, decisions and TODO updated for the approved P-01..P-08 | [`7ed7eef`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/7ed7eef0994382333807511f2a44e433f0de2952) | Read the controls table in docs/DECISIONS.md (D-105) against how the game feels once input exists | 2026-12-01 |
| Liberation Mono font source added (not used at run time yet) | [`7ed7eef`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/7ed7eef0994382333807511f2a44e433f0de2952) | Nothing on the console. Check the baked HUD font when the font tool exists | 2026-12-01 |
| Battery saver clock profile in the M1 platform layer (default Performance profile was live-tested) | [`3ba1645`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/3ba1645bcf59fc93b44f2ef182fff35fdede0e0a) | Set `clock_profile = battery_saver` in `ux0:data/DAVG00087/options.ini`, relaunch, and check `platform.log` shows `333/222/111/111` with `verified=yes` at startup and on every resume | 2026-12-01 |
| Blitz vector generator (`tools/generate_blitz_vectors.py`) and its host tests; tooling only, not in the game package | [`745a1e4`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/745a1e4159ae247ccbc47edce533a8ac93c1e9e8) | Nothing on the console by itself. Its output is checked by the Blitz Self Test app (#18, tested live before merging) | 2026-12-01 |
| Compressed `AGENTS.md` and `.claude/settings.json` permission rules (agent configuration, not the game) | [`85c9619`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/85c9619f3146a26552fe8ecbb8b658001ffc6def) | In a new Claude Code session in this repo: an edit under `reference/` is denied, `deploy.sh` and `Game.cmake` edits prompt, and commits, pushes and merges do not | 2026-12-02 |
| E-manual Licences page: this port's CC BY-SA 4.0 line and the Kevin MacLeod credit (EN and RU) | [`b2d39ff`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/b2d39ff59ee5f29e505304b733ac3fae98a0e5e0) | Open the e-manual on the Vita: page 7 shows both new lines, readable, nothing cut off | 2026-12-02 |
| D-121 asset pipeline decisions, Pillow/ffmpeg tool rule in AGENTS.md, online worker role in the handover (docs only) | [PR 3](https://github.com/davilkus-dev/scp087b-stairway-to-vita/pull/3) | Read D-121 in docs/DECISIONS.md and the "Who is who" section of docs/HANDOVER.md: they say what you decided | 2026-12-02 |
