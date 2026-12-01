# Vita platform probe

Platform Probe is the hardware test app for M0 S-3 (clocks) and S-4 (SoLoud stereo PCM and
mixer affinity). It uses Title ID `DAVG00090` and writes `ux0:data/DAVG00090/platform.log`.
The app draws two status panels directly to the framebuffer. It does not need baked shaders.

## Build and deploy

Close the target app and enable VitaShell USB mode on the SD2Vita. In the repository, run:

```bash
./deploy.sh --target platform_probe --debug --drive E:
```

On Windows use `.\deploy.cmd` with the same arguments. Follow the deployer's output before
launching. For probes installed before ownership markers were added, follow the one-time
[probe upgrade instructions](../../docs/DEPLOYMENT.md#windows-and-developer-apps).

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
