# Mobile, browser and TV acceptance

Official documentation checked 2026-11-15:
- https://yandex.com/dev/games/doc/en/concepts/requirements
- https://yandex.com/dev/games/doc/en/requirements/1/6/3
- https://yandex.com/dev/games/doc/en/requirements/1/6

## Requirements applied

TV: full-screen play; arrow/OK/Back navigation; single-key-at-a-time remote interaction; no purchases or other-developer-game links. The remote adaptation therefore uses automatic movement. Device classification uses SDK type/isTV, independently of actual gamepad/touch activity.

Android/iOS/tablets: complete touch interaction, real text fields that invoke the virtual keyboard, no long-press selection/context menu, no browser swipe-to-refresh, rotation/safe-area layout and focus/background audio suspension. SDK fullscreen remains subject to browser/user-gesture support. The documented system-player guidance recommends Web Audio instead of HTML audio elements; the channel transport was changed accordingly.

The platform's broad legacy OS list is not proof that an ES2020/WebGL/WebAudio game runs on every historic browser. This build uses modern APIs including Pointer Events and structuredClone; start certification at Safari/iOS 15.4+ and current supported Chromium/Firefox, then expand only with evidence. iOS-branded browsers may share WebKit; test the actual devices and browser versions. Standard-mapped browser Gamepad API controllers are supported; unknown/nonstandard mappings are not guessed. HTTPS/secure-context and browser controller-activation requirements apply.

## Matrix — currently pending physical execution

| Target | Inputs | Required route |
|---|---|---|
| Windows Chrome/Edge/Firefox | Keyboard/mouse, USB and Bluetooth standard gamepad | Full Upper-to-credits route, context loss, refresh and manual language |
| macOS Safari/Chrome/Firefox | Keyboard/mouse, supported gamepad | Same, plus audio unlock/background |
| Linux Chromium/Firefox | Keyboard/mouse, supported gamepad | Same, compressed and PNG paths |
| iPhone Safari/current iOS browsers | Multitouch, Bluetooth gamepad | Full route, portrait/landscape, safe areas, screen lock/call/audio interruption |
| iPadOS Safari | Multitouch, gamepad | SDK misclassified-desktop iPad detection; touch/gamepad switching, rotation |
| Android Chrome/Firefox/Yandex | Multitouch, USB/Bluetooth gamepad | Full route, long press, navigation gestures, app switching, Bluetooth audio |
| Android/Yandex TV | Remote only, standard gamepad | Every menu and both endings, arrows/OK/Back/exit, IAP/developer links absent |

Record actual device/OS/browser/controller, render representation, framebuffer dimensions, p50/p95 displayed-frame interval, CPU/GPU tools where available, peak process memory, thermals and missed audio. Run repeated start/death/retry/menu/locale cycles and check resourceCounts plus AudioSystem memory estimates. Do not count a DOM mock as physical evidence.

## Reproducible checks

`npm test` includes original C++/Basic source fixtures, platform mocks, DOM interactions, real-main state graph with I/O mocked, TV remote sequences, multitouch cancel/resize, gamepad wake/disconnect, PNG capability path, conservative clip-plane cases and Web Audio transport tests. Real-main emulation also forces context loss/restoration and checks unchanged RNG/player/timers and retained pause screen.

For Yandex TV draft access, the official TV guide documents selecting the top-left Yandex Games item and entering Left Up Left Up Left Up Left Up, then the draft game ID. Test this on the physical supported Yandex TV environment. Configure the main leaderboard and products for non-TV targets using YANDEX_CONSOLE_SETUP.md; TV suppresses prohibited features regardless of flags.

No test result here approves real Yandex transactions, every browser, the original executable, or physical controller completion. Release gates stay open until evidence is recorded.
