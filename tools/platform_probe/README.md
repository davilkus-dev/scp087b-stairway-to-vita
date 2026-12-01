# Vita platform probe

Platform Probe is the hardware test app for M0 S-3 (clocks) and S-4 (SoLoud stereo PCM and
mixer affinity). It uses Title ID `DAVG00090` and writes `ux0:data/DAVG00090/platform.log`.
The app draws two status panels directly to the framebuffer. It does not need baked shaders.

## Build and install

From a checkout containing `tools/platform_probe/`, run these commands in WSL with your existing
VitaSDK. The probe uses the VitaSDK `soloud` package listed in `docs/STACK.md`.

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
cmake --preset vita-debug -B build/vita-platform-probe -DVITA_PLATFORM_PROBE=ON &&
cmake --build build/vita-platform-probe --target platform_probe.vpk-vpk --parallel
```

In VitaShell, press **START**, select your `ux0:` storage as the USB device (SD2Vita in the
project's test setup), and set **SELECT button** to **USB**. Close Settings and press **SELECT**.
Copy `build/vita-platform-probe/tools/platform_probe/platform_probe.vpk` to the Vita drive's
`data` folder, eject the drive in Windows, and exit USB mode. Open `ux0:data/` in VitaShell,
highlight `platform_probe.vpk`, and press **Cross** to install it.

## Run S-3 and S-4

1. Launch **Platform Probe**. The gray left panel is clocks and the gray right panel is audio.
   The app logs the four current clock readings at launch.
2. Press **Cross** for **S-3**. The app requests each of the two profiles from the implementation
   plan, in ARM / BUS / GPU / GPU XBAR order. Battery saver is `333 / 222 / 111 / 111 MHz` and
   Performance is `444 / 222 / 222 / 166 MHz`. It logs each setter result and readback and then
   restores the four pre-test values before showing the result. Green means both requested
   profiles matched and restoration was verified. A red left panel means check `platform.log`.
   After a failed restore the app requires exiting before any further tests.
3. Press **Square** for **S-4**. A low tone should play on the left, then a higher tone on the
   right. Headphones make it easier to distinguish the channels. The probe generates signed
   16-bit stereo PCM and supplies it to the Vita SoLoud backend. It identifies the mixer by
   sampling the thread ID from the source callback, applies affinity to user core 2, and logs
   the affinity and a subsequent callback CPU. Green means those checks and voice completion
   passed. Confirm the tones and channel order by ear.
4. Press **START** to exit. Copy `ux0:data/DAVG00090/platform.log` after both tests and report
   whether both tones sounded clean and came from the expected sides. The log is replaced each
   time the probe launches.
