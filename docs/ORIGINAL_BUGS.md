# Bugs of the original game

Policy: D-127. Obvious, unintended bugs of SCP-087-B EE v4.1 found while porting. Each one is
ported **as it is** and marked `// ORIGINAL-BUG(OB-xxx)` in our code. At the end of the port they
are fixed in one pass, and the owner tests every fix for faithfulness. Deliberate quirks are not
listed here.

Line numbers are in `reference/original/scp087b-ee-v4.1/source/game.bb` (after stripping `\r`).

| ID | Where | What is wrong | Proposed fix | Status |
|---|---|---|---|---|
| OB-001 | `game.bb:44` | `GetINIInt("options.ini","opt)ons","fullscreen")`: the section name has a typo, so the setting is never read and `fullscreen` comes only from `Not Windowed3D()`. Line 363 reads it correctly later. | None needed: the Vita has no window mode and `options.ini` is replaced (D-014). | Not applicable to the Vita |
| OB-002 | `bumpmapping.bb` (included at `game.bb:480`) | A bump-mapping and light renderer (`InitBump`, `LoadLightBox`, `RenderLight`) is included but never called; `GFX/bump.jpg` and `GFX/brickwallbump.jpg` ship unused. The owner reports the feature was meant to be on and the calls were disabled. | Restore at the end of the port as a baked shader effect (D-101), then ship the two textures. Needs a design and the owner's test. | Open, restore at the end |
| OB-003 | Camera field of view | Reported by the owner: the FOV logic is broken because a variable name is one character off. Not located yet; the `CameraZoom` calls are at `game.bb:1205`, `4223` and `4368`. | Find and record the exact line when the camera is ported (M3/M5). | Open, location to confirm |
