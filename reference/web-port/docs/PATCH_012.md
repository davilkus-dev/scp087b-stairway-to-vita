# Patch 012 — Block 12

This is a changed-file patch over Patch 011. Merge the scp087-web directory, preserving paths. No original PNG/BC/ETC/GLB/MP3/font assets change; no WASM is introduced.

```sh
cd scp087-web
npm ci
npm test
npm run build
npm run dev
```

The archive contains source/configuration/docs/tests and validation reports only. Build output and node_modules are excluded. Upload the contents of dist to Yandex after building. Read YANDEX_CONSOLE_SETUP.md for all four leaderboard IDs, RU/EN names/descriptions, main-board choice, product IDs, flags and real draft checks. config/yandex.console.json is a copy/reference manifest, not an automatic console importer.

The user's latest instructions replace the earlier no-ad/no-purchase decision. Banner/interstitial/rewarded ads and the two permanent products are integrated. No purchases are consumed. No-ads ownership is restored from SDK history; unknown purchase state suppresses game ads until verified. Private-room purchases and multiplayer-access ads remain disabled while servers are unavailable. Section rewarded unlocks work now and preserve conservative competitive eligibility.

Native gameplay algorithms are unchanged apart from an observational event callback that does not consume RNG or alter branches. Native-style checkpoint persistence stores entrance choices, not arbitrary event-frame snapshots. In-memory pause/resume stays independent from platform/advertising/account interruptions.

Validation includes the real main state graph under happy-dom with GPU/assets/audio I/O mocked. It proves initialization/menu/start/pause/resume transitions, not WebGL rendering or live SDK behavior. The attempted Chromium execution was blocked by sandbox socket restrictions. All prior source/C++-oracle logic tests remain in the full test run; reports are explicit about remaining native/device/platform gates.
