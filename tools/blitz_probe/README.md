# Blitz Self Test

This developer app uses the same `blitz_primitives` library as the game. It runs the
reference vectors at launch and displays a green screen if all checks pass and the
log was written. A red screen indicates a failed check or log write. Press Start
to exit.

## Build and deploy

Build in WSL, then close the app on the Vita and put VitaShell in USB mode with
SD2Vita selected, as described in the [deployment guide](../../docs/DEPLOYMENT.md).

```bash
./build.sh --target blitz_probe --debug
./deploy.sh --target blitz_probe --debug --no-build --drive E:
```

For the first install, eject the card and install `ux0:data/DAVG00091.vpk` in
VitaShell. Open the **Blitz Self Test** bubble. A pass is a green screen and a
`PASS 197/197` summary in `ux0:data/DAVG00091/blitz-self-test.log` with no
`FAIL` lines. Send that log back as `E:\data\DAVG00091\blitz-self-test.log`
when the card is on Windows. Failed cases show the table and row number and
print mismatched values or byte sequences.

## Regenerate the fixture

The checked-in header is output from the D-115 Python generator. With the
generator PR available in the checkout, run:

```bash
python3 tools/generate_blitz_vectors.py --output tools/blitz_probe/blitz_vectors.h
```

A row contributes one result. RNG rows check both the return value and the
stream state. Matrix rows check all nine elements. Float rounding, RNG floats
and parsed floats use exact results. Transcendentals and matrices use the
absolute tolerances stored in the generated header.
