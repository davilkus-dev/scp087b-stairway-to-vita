# Patch 011 — Block 11: SCP menus, settings and live localization

Merge `scp087-web/` over the complete project after Patch 010. This archive contains changed/new files only. No original textures, models, MP3s or dependency files change.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

A normal launch opens the new main menu. Choose Singleplayer, a point of entry and Begin descent. The original cinematic and gameplay follow. Production preview still needs `?platform=local` outside Yandex hosting. Explicit diagnostic seeds open the single-player entry panel directly for existing replays; add `&menu=1` to inspect the main menu with that seed.

## Visual research and design

The design uses SCP's clinical records and the darkness of the stairwell: an asymmetric title, Foundation emblem, narrow headings, numbered actions, paper-white text, muted red classification rules, static print grain and restrained scan lines. The background is the actual game's renderer at a separate presentation pose; it does not move the player or consume RNG. No stock photograph, generated monster artwork, background video, image-font logo or WebGL UI framework was added. Main menu, settings, pause, death, completion, credits and service panels use HTML/CSS/TypeScript.

References researched before implementation:

- [SCP-087, by Zaeyde](https://scp-wiki.wikidot.com/scp-087): unlit descending space and the clinical containment-document format informed the composition and tone. This is visual inspiration, not new campaign lore.
- [Alien: Isolation — Art of the Title, designer interview](https://www.artofthetitle.com/title/alien-isolation/): analogue interface treatment informed the restrained grain and typography. No Alien assets or interface were copied.
- [Foundation iconography](https://scp-wiki.wikidot.com/art:foundation-icons) and its [license box](https://scp-wiki.wikidot.com/fragment:foundation-icons-license-box): the inline emblem adapts the community logo attributed to far2 / Aelanna, credited under CC BY-SA 3.0.
- [Oswald](https://fonts.google.com/specimen/Oswald) and [Roboto Mono](https://fonts.google.com/specimen/Roboto+Mono): condensed headings and monospace information labels. Both include Latin/Cyrillic glyphs. The two locally bundled WOFF subsets total **54,748 bytes**; complete SIL OFL notices and source receipts are included. There are no runtime Google Fonts/CDN requests.

## Block 11 tasks

| Task | Delivered behavior |
| --- | --- |
| T111 | Main menu and explicit main/solo/settings/pause/death/completion/credits/service/confirmation/playing states. Primary Singleplayer and Multiplayer; Settings, Leaderboards, More games and Credits. |
| T112 | Original Upper/Lower/Second starts and Skip intro. Resume only targets a real run in memory; no fabricated disk/cloud Continue. Main menu abandonment disposes the run, with confirmation from pause/death. |
| T113 | Styled pause with Resume / Settings / Main menu; death with Retry / Main menu; completion with Main menu. Returning from settings preserves the paused run and independent platform reasons. |
| T114 | Live, validated mouse/touch/controller sensitivity, invert-Y, deadzone, brightness, gamma, master/music/effects+voices volumes, vibration and render FPS cap. VSync is explicitly browser-managed and read-only. |
| T115 | Matching complete RU/EN catalogs for all shipped menu/control/transient/end-credit flows. Default effective language comes from the SDK, unless a manual preference is saved. |
| T116 | Live language change rebuilds localized artwork/signs and switches active recording URLs without regenerating the world. Shared assets keep the same IDs and payloads. |
| T117 | Keyboard, touch and controller hints follow active input mode. In-game hints appear briefly at entry/mode changes; menus retain contextual navigation hints. |
| T118 | Keyboard Tab/arrow/Enter/Escape, controller D-pad/stick/A/B and Start resume, pointer and touch. Focus is trapped and restored per panel. A held confirm does not cascade through menus or become a gameplay interaction. |
| T119 | Required-file/font initialization, real room-load progress, error detail, reload recovery and no Ready on failed boot. Scene/locale changes expose loading and keep simulation suspended. |
| T120 | Original/mod/web credits, original Russian translator/voice credits from the supplied `Инфо.txt`, Foundation/emblem attribution and font notices. No desktop launcher, resolution selector, updater, disk downloader or application Exit. |

T111–T120 are checked for implementation/internal verification. T012/T109/native and physical-device acceptance remain open; this menu patch does not certify 1:1 native gameplay. The user explicitly requested proceeding with Block 11 despite that outstanding comparison.

## Language preference

The dropdown has exactly three values:

| Saved ID | Meaning |
| --- | --- |
| `-1` | Auto: SDK environment Russian selects RU; English/unsupported languages select EN. The option reads `АВТО - Русский` or `AUTO - English` for that environment. |
| `0` | Manual Russian, independent of environment. |
| `1` | Manual English, independent of environment. |

Preferences are stored in `localStorage["scp087.settings.v1"]` as `{schemaVersion, revision, settings}`. The settings store validates types/ranges and exports the complete versioned payload for Block 12. Manual language and all controls/display/audio preferences survive refresh and scene changes. Storage denial is nonfatal and is identified as session-only persistence.

**Cross-device cloud synchronization is not implemented or claimed.** Its existing Block 12 work will merge and acknowledge this payload through the SDK. Selecting Auto does not overwrite it with the currently resolved language.

A language change from pause settings keeps position, RNG, floor actions/timers, enemies, script resources and run provenance. It reloads the locale-dependent scene artwork, prepared intro/ready images, and audio aliases. Active streamed recordings seek to the same elapsed seconds, clamped if the new recording is shorter. Metadata/seek completes before the language transition finishes. This preserves elapsed playback, not phoneme/word alignment between translations. Shared tracks are not restarted. Hosting must support normal HTTP byte-range requests for MP3 seeking; the production-style browser test serves those correctly.

## Display, controls and sound

Defaults retain source mouse sensitivity 0.75, brightness 80, deadzone 0.18, gamma 1 and full audio levels. Touch/controller multipliers default to 1; inversion defaults off and vibration on. Settings affect their actual subsystems, rather than only storing slider values. Short effects and streamed voices use the effects bus; music uses its own bus under the master gain.

Rendering defaults to 60 FPS, with 30/60/90/120/144/display-callback-rate choices. This supersedes the earlier fixed render-cap decision at the user's request. Gameplay simulation stays at **60 Hz** regardless of render cap. WebGL provides no portable hardware VSync toggle; the settings panel explains that browser limitation without storing an ineffective switch.

Menu transitions clear input/catch-up and preserve independently owned lifecycle pauses. Pause retains the source scare/death/nested-loop restrictions; mandatory background/platform suspension still applies. Source pause BlurTimer 250 is retained. Settings and menu rendering do not advance gameplay. Mouse capture releases for terminal screens and menu navigation. Escape/controller Back retries from death and returns to Main menu after completion; the contextual hints name those actions. Required-resource failures stop simulation until reload instead of allowing a partly rebuilt scene to continue. Source death Retry retains its distinct reset behavior; abandoning a run clears actors/resources/audio and a fresh run resets finale state.

## Service availability

Multiplayer exposes Create / Join by code / Explore as visibly unavailable until the planned room service exists. Leaderboards explain their disconnected state and never display invented scores or submit fake success. More games links to the supplied developer website; the SDK-populated games list remains Block 12. No ads, payments, authentication prompts or networking backend are introduced.

## Verification

- **394 logic tests pass**, including all earlier source/C++ fixtures and new settings, language-ID, catalog, persistence/error, font-notice and render-cap checks.
- Strict TypeScript and Vite production build pass; no new runtime dependency or WASM.
- Chromium software-GPU tests cover main/pause/death/settings, manual preference after refresh, Auto resolution, in-run RU→EN artwork/audio switch, unchanged paused RNG/position/timers/resources, preserved recording position, actual audio gains, sensitivity/brightness/gamma, Retry, abandonment cleanup, keyboard focus, controller confirm/back, unavailable services, 390×844 portrait layout and required-model failure/reload recovery.
- Earlier Blocks 2–8 browser suites pass. Block 9's two finales, lightmaps, recordings/credits, pause and completed-menu regressions pass. Its empty-GPU-clear probe explicitly hides the new HTML control hint so it measures the render surface, retaining the original black-clear assertion.
- Existing `public/assets/` textures/models/audio/manifest and package dependencies remain byte-for-byte unchanged. Added UI fonts are shared by RU and EN. No browser screenshots are packaged.

Physical Safari/Firefox/iOS/iPadOS/Android/controller checks, native-executable full-run acceptance, durable cloud saves, live leaderboards and live multiplayer remain their explicit later gates.
