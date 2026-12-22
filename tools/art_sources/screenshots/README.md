# Game renders for the LiveArea screenshots and the icon (M7 step 7.5, D-158)

960x544 renders of this game made with the project owner's WebGL port of SCP-087-B (`DavilkusGames/scp087-web`, a private
repository; it is not part of this repository). They show the game's own original assets (CC BY-SA 3.0, THIRD_PARTY_NOTICES).
Chosen and approved by the owner (2026-12-08).

| File | Scene |
|---|---|
| `shot_0_scp173.png` | SCP-173 point-blank reaching for the camera, low camera looking up (close-range frame 40); shown first (owner) |
| `shot_1_entrance.png` | The SCP door of the start room, empty |
| `shot_2_descent.png` | Floor 13, looking down the stairs at the corridor's end; a mental far below in the dark (idle frame 250) |
| `shot_3_floor13.png` | The floor-13 sign on the brick wall, empty |
| `shot_4_wanderer.png` | The cloth wanderer (`clothwander` skin) mid-distance in profile, mid-stride (walk frame 10) |
| `icon_hallway.png` | Floor 13 corridor, empty: the background of `sce_sys/icon0.png` |

`scenes.json` holds every value (camera position, yaw, pitch; monster skin, position, frame; fog 1-2.8, ambient 110; seed 42;
upper sector). `render_scenes.js` replays it; two render-only corrections are applied in the page at run time (no web-port file is
changed): the monster bone palettes come from this repository's Blitz-exact pose evaluator (`palettes.py`, using
`tests/skin_pose.py`; the web port's own rig poses the model differently), and the 16-bit depth buffer is made 24-bit (signs
z-fight otherwise).

To rerun: clone the web port outside this repository, `npm ci`, `git lfs pull`, `npx vite --port 5173`; then from this
repository's root `python3 tools/art_sources/screenshots/palettes.py <web port>/public/assets/mdl/mental-*.glb /tmp/pal.json 10 40 250`
and `node tools/art_sources/screenshots/render_scenes.js tools/art_sources/screenshots tools/art_sources/screenshots/scenes.json /tmp/pal.json`
with the pre-installed Playwright.

**Wall relief (D-188).** The web port has no normal maps: its renders are in `flat/`, and the `shot_*.png` and `icon_hallway.png`
here are those renders with the game's relief on the brick walls, made by `python3 tools/render_wall_relief.py` (all pictures,
about 5 minutes; or `... shot_3_floor13`). Only wall pixels change; monsters and the sign in front of a wall are masked. `shot_1`
shows no brick wall (the start room; its stairwell is behind the camera) and has no `flat/` copy. A new render goes into `flat/`,
and its camera, blur mix and monster ghosts in the script have to be measured again: the pictures caught the port's zoom pulse,
its feedback blur and monsters that were still settling.

**The sign's digits.** `flat/shot_3_floor13.png` shows the original's font; the same script draws the "13" again in the port's
sign font, Floor 173 (`tools/font_sources/floor_173/Floor173.ttf`, D-193): the old digits are painted over under the sign's own
light and the new ones are laid out as the game draws its sign (the pipeline's glyphs at LoadFont height 128, centred), with
the sign's perspective and blur. They are smaller than the web port's were (it drew a 128 px per em canvas font).

Derived files: `python3 tools/make_screenshots.py` (LiveArea `screenshot_0..4.png`, 280x158), `python3 tools/make_icon.py`
(`icon0.png`). Nothing in this folder is packaged.

The main menu background (D-159) uses the same script: `tools/art_sources/menu/scenes.json` (one scene with `"scale": 2`, a
1920x1088 render) -> `tools/art_sources/menu/menu_background_flat.png`; `tools/render_wall_relief.py` adds the walls' relief
(D-188) and writes `menu_background.png` there, which the asset pipeline (`tools/assets/port_images.py`) puts into menu.pak.
