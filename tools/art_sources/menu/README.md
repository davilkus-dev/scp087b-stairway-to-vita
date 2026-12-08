# Main menu background (M7, D-159)

`menu_background.png`: a 1920x1088 render of the game's straight floor-13 hallway going into darkness, camera centred, no monsters,
the game's own textures, fog (1-2.8) and light (Brightness 80). Rendered with the owner's WebGL port by
`../screenshots/render_scenes.js` from `scenes.json` (how to run it: `../screenshots/README.md`). The asset pipeline
(`tools/assets/port_images.py`) area-averages it to 960x544 and stores it as `gfx/menu_background.png.img` (DXT1) in menu.pak.
Nothing in this folder is packaged.
