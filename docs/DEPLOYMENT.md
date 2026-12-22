# Deployment to a PS Vita over USB

Workflow: WSL2 builds the VPK, `tools/deploy.py` copies it to the Vita's SD2Vita card exposed by
VitaShell's USB mode. No FTP, no network, no kernel plugins. The Title ID below is the current
one from `cmake/Game.cmake` (`DAVG00087`).

## Every time

1. On the Vita: **close the game completely**. Open VitaShell → Settings: USB device =
   **SD2Vita**, SELECT button = **USB**. Press SELECT and leave the USB screen open.
2. In WSL, from the repository root:

   ```bash
   ./deploy.sh                 # build (default preset) + deploy; Windows drive auto-detected
   ./deploy.sh --release       # Release preset
   ./deploy.sh --no-build      # deploy the VPK that is already built
   ./deploy.sh --drive E:      # if several drives look like a Vita
   ./deploy.sh --root /mnt/e   # if the drive is already mounted in WSL
   ./deploy.sh --install       # always stage the VPK for a VitaShell install
   ```

3. When it finishes: safely eject in Windows, exit USB mode, then install or launch as the
   output says.

The script detects the drive with PowerShell (it looks for `app/VITASHELL/eboot.bin` and
`data/`), mounts it with drvfs if needed (`sudo` may prompt) and never guesses between several
candidates.

## Windows and developer apps

In Explorer open the repository in your WSL distro and double-click **deploy.cmd** for the
game, or **build.cmd** to build without USB. The launchers pass arguments and the exit status
through to the same WSL scripts. On the first build Git initializes the pinned vitaGL submodule.
With the app closed and VitaShell exporting SD2Vita, run any of these from PowerShell:

```powershell
.\deploy.cmd --drive E:
.\deploy.cmd --target shader_baker --debug --drive E:
.\deploy.cmd --target graphics_probe --debug --drive E:
.\deploy.cmd --target platform_probe --debug --drive E:
.\deploy.cmd --target blitz_probe --debug --drive E:
.\deploy.cmd --target aniso_probe --drive E:
```

From WSL use `./deploy.sh` with the same options. For a build alone use `./build.sh --target
platform_probe --debug`. Shader Baker and Graphics Probe share the pinned vitaGL archive with
the game in the same preset build directory.

| App | First-install file on the Windows Vita drive |
|---|---|
| Game | `E:\data\DAVG00087.vpk` |
| Shader Baker | `E:\data\DAVG00088.vpk` |
| Graphics Probe | `E:\data\DAVG00089.vpk` |
| Platform Probe | `E:\data\DAVG00090.vpk` |
| [Blitz Self Test](../tools/blitz_probe/README.md) | `E:\data\DAVG00091.vpk` |
| [Anisotropy Probe](../tools/aniso_probe/README.md) | `E:\data\DAVG00092.vpk` |

For a first install, eject the drive, exit USB mode, then open the staged VPK in VitaShell.
An **older probe installed from the first four probe commits ([`8b40199`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/8b40199b7fadaac0e7a0ad5ac4e1e33b64d6e92c) to [`7834d2e`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/7834d2e3e909cdcca2d2be8310824be3191c89ed))** has no owner marker. For this one-time migration,
build the selected probe and check its title ID against your installed test app. Copy the VPK
from the path printed by the build to the matching path in the table, eject, and install it
over your own test app in VitaShell. Subsequent deployments can verify its owner automatically.
The production game already includes the owner marker.

## What the deployer does

| Situation | Action |
|---|---|
| `ux0:app/DAVG00087` does not exist | Copies the verified VPK to `ux0:data/DAVG00087.vpk`. Install it with X in VitaShell. |
| Installed, owned by this project, `sce_sys/` unchanged | **Direct update**: extracts the new VPK locally, stages it on the card, swaps folders, deletes the old build. Stale files are removed. |
| `sce_sys/` content, version or permissions changed, or `--install` | Stages the VPK in `ux0:data/` so VitaShell refreshes registration and LiveArea. Install over the existing bubble; no uninstall needed. |
| Installed app has no/other `dg_owner.txt` | Refuses. Nothing is overwritten. Choose a different Title ID instead of bypassing this. |
| `ux0:data/DAVG00087-deploy/` exists | Refuses: a previous transaction was interrupted. See Recovery. |

Direct updates keep installer-generated `sce_sys/package/`, `sce_sys/keystone` and
`sce_sys/clearsign`. Ownership is proven by `dg_owner.txt` (Title ID + `GAME_OWNER` UUID).
The script needs free space for a full second copy of the game while staging.

The app folder is disposable: **never** store saves, settings or logs in `ux0:app/DAVG00087/`.
Use `ux0:data/DAVG00087/` (see D-014).

## Safety

- Direct replacement is a development shortcut, not an official installer update. Pulling the
  cable or losing power during a FAT write can still corrupt files. Do not eject while it runs.
- It never touches other apps, `ux0:user/`, system partitions or plugins.
- It does not eject the drive or launch the game.
- If Windows cannot find VitaShell's folder, VitaShell is exporting the memory card instead of
  SD2Vita — fix the USB device setting.

## Recovery

If a deploy was interrupted, inspect `ux0:data/DAVG00087-deploy/`:

- `previous/` = the old app, `new/` = the staged app.
- If `ux0:app/DAVG00087/` is **missing**, move `previous/` back to exactly that path (VitaShell
  or Windows), after checking it contains `eboot.bin` and `dg_owner.txt`.
- If both the app and `previous/` exist, check which one is intact before deleting anything.
- Never delete `previous/` blindly. When unsure, reinstall a known-good VPK.
- Remove the `-deploy` folder only when the app folder is confirmed good; the deployer refuses
  to run while it exists, on purpose.

## Vita3K emulator

Day-to-day testing runs in Vita3K (D-111); the console is for acceptance.

1. `./build.sh` (no Vita or USB needed).
2. In Vita3K install `build/vita/game.vpk` (on Windows the WSL path is
   `\\wsl$\Ubuntu\home\<user>\dev\vita\scp087b-stairway-to-vita\build\vita\game.vpk`; adjust the
   distro name). Reinstall after every build.
3. The game uses precompiled shaders only (D-101), so it should not need `libshacccg.suprx` in
   Vita3K either. Confirm this with the first vitaGL build.

Results seen only in Vita3K are reported as Vita3K results; performance, audio latency and
controls are judged on hardware.

## Tests

`python3 -m unittest discover -s tests -v` runs the deployer against a simulated card in a
temporary Linux directory (first install, full update, collision, metadata change, rollback,
traversal, interrupted transaction). It does not exercise real Windows drvfs/FAT behaviour; test
one real deploy after changing `tools/deploy.py`.
