# Offline texture tooling

These encoders are used during asset preparation. They are not included in the
browser game and do not create a WASM dependency.

- `rg_etc1.cpp` / `rg_etc1.h`: Rich Geldreich's rg-etc1 encoder/decoder, Zlib
  license. Source: https://github.com/richgel999/rg-etc1 . The license text is
  retained in the source files.
- `stb_dxt.h`: stb DXT compressor. Source:
  https://github.com/nothings/stb/blob/master/stb_dxt.h . Its MIT/public-domain
  dual-license notice is retained in the file.

The wrapper and conversion scripts in tools are specific to this preparation.
The vendor source files were copied unchanged. File hashes are included in the
workspace packaging inventory where applicable.

## Shipped with the game since Patch 014

- `src/vendor/basis/basis_transcoder.js` and `public/vendor/basis/basis_transcoder.wasm`: Basis Universal
  transcoder by Binomial LLC, Apache License 2.0
  (https://github.com/BinomialLLC/basis_universal/blob/master/LICENSE). Taken unchanged from
  three.js r180 `examples/jsm/libs/basis/`; only `export default BASIS;` was appended so it loads as a module.
- `ogg-opus-decoder` 1.7.5 (npm dependency, bundled by Vite): Ethan Halsall, MIT
  (https://github.com/eshaz/wasm-audio-decoders). Includes libopus (BSD-3-Clause).
- Offline only: `basisu` encoder (Apache 2.0) and FFmpeg/libopus are used by `tools/build_assets.py`.
