# Main menu background (M7, D-159)

`menu_background_flat.png`: a 1920x1088 render of the game's straight floor-13 hallway going into darkness, camera centred, no
monsters, the game's own textures, fog (1-2.8) and light (Brightness 80). Rendered with the owner's WebGL port by
`../screenshots/render_scenes.js` from `scenes.json` (how to run it: `../screenshots/README.md`; it writes `menu_background.png`:
rename it). The web port has no normal maps.

`menu_background.png`: the same picture with the game's wall relief (D-188), made by `python3 tools/render_wall_relief.py menu`. Run
it again when the flat render, the wall values (`src/game/bump_maps.h`, `src/core/bump_light.h`) or `bump.jpg`'s conversion
change. A new flat render needs the camera in the script measured again: the screenshot catches the port's head roll and zoom
at that moment.

The asset pipeline (`tools/assets/port_images.py`) area-averages `menu_background.png` to 960x544 and stores it as
`gfx/menu_background.png.img` (DXT1) in menu.pak. Nothing in this folder is packaged.
