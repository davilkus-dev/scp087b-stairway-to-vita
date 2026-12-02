# Pending review

Cosmetic changes merged without a live test on the PS Vita. The owner checks them together at a
later session; then each verified entry is removed. Critical changes are never listed here: they
are tested on the console before they are merged (see AGENTS.md, "Maintainer duties").

| Change | PR | What to check | Added |
|---|---|---|---|
| E-manual pages re-rendered in Liberation Mono, controls pages follow D-105 | #13 | Install the game VPK and open the manual from LiveArea: English and Russian pages are readable, Cyrillic is intact, nothing is cut off, controls page matches D-105 | 2026-12-01 |
| Plan, decisions and TODO updated for the approved P-01..P-08 | #12 | Read the controls table in docs/DECISIONS.md (D-105) against how the game feels once input exists | 2026-12-01 |
| Liberation Mono font source added (not used at run time yet) | #12 | Nothing on the console. Check the baked HUD font when the font tool exists | 2026-12-01 |
| Battery saver clock profile in the M1 platform layer (default Performance profile was live-tested) | #10 | Set `clock_profile = battery_saver` in `ux0:data/DAVG00087/options.ini`, relaunch, and check `platform.log` shows `333/222/111/111` with `verified=yes` at startup and on every resume | 2026-12-01 |
| Blitz vector generator (`tools/generate_blitz_vectors.py`) and its host tests; tooling only, not in the game package | #16 | Nothing on the console by itself. Its output is checked by the Blitz Self Test app (#18, tested live before merging) | 2026-12-01 |
| Compressed `AGENTS.md` and `.claude/settings.json` permission rules (agent configuration, not the game) | #19 | In a new Claude Code session in this repo: an edit under `reference/` is denied, `deploy.sh` and `Game.cmake` edits prompt, and commits, pushes and merges do not | 2026-12-02 |
| E-manual Licences page: this port's CC BY-SA 4.0 line and the Kevin MacLeod credit (EN and RU) | #21 | Open the e-manual on the Vita: page 7 shows both new lines, readable, nothing cut off | 2026-12-02 |
