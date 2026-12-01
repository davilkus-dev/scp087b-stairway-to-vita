# Block 12 — Yandex Games console setup

Apply Patch 012 over Patch 011, preserving the `scp087-web/` paths. Run `npm ci`, `npm test`, `npm run build`. Upload the **contents of dist**, with index.html at the archive root. SDK infrastructure is loaded from `/sdk.js`; it is not copied into the build. No custom-domain integration or backend is included.

## Leaderboards — create these exact technical IDs

Set **scp087depth as the main/default leaderboard** shown on the game's page. All use decimal offset 0 initially. The time board receives milliseconds as required by the SDK. These tables are console configuration; game code cannot create them. Until configured, the game reports unavailable results honestly.

| Technical ID | EN title | RU title | EN one-line description | RU one-line description | Type | Ordering | Main |
|---|---|---|---|---|---|---|---|
| `scp087depth` | Deepest descent | Самый глубокий спуск | Furthest progress reached in a full legitimate expedition. | Наибольший прогресс в полной честной экспедиции. | Numeric | Highest first | **Yes** |
| `scp087completions` | Completed expeditions | Завершённые экспедиции | Number of full legitimate expeditions completed. | Количество полностью завершённых честных экспедиций. | Numeric | Highest first | No |
| `scp087fastest` | Fastest escape | Быстрейшее прохождение | Best full completion time, excluding menus and pauses. | Лучшее время полного прохождения без меню и пауз. | Time | Lowest first | No |
| `scp087steps` | Steps into the darkness | Шаги во тьму | Total footsteps taken during legitimate expeditions. | Всего шагов в честных экспедициях. | Numeric | Highest first | No |

Depth uses a route ordinal, not randomized sign text: native indices 0–139 in Area 1, 140–181 in Area 2, 182 for successful full completion. The scripted ending teleport to index 200 is never counted as 200 floors. URL seeds, forced events/actors, chapter shortcuts, presentation fast-forward and checkpoint entrances cannot earn full-run scores. Retry that resumes Lower/Second is also excluded from new full-run statistics. Client submissions are not server-verified anti-cheat; the later backend must verify results if stronger trust is needed.

## Two non-consumable products

| Product ID | EN title | RU title | Benefit |
|---|---|---|---|
| `disable_ads` | Disable Ads | Отключить рекламу | Suppresses game-triggered banners/interstitials/rewarded ads. Rewarded section gates can be satisfied directly for this owner. |
| `private_rooms` | Private rooms | Закрытые комнаты | Entitlement to create private rooms once the backend launches. It does not include Disable Ads. |

Enter prices in the console; the UI displays the SDK's localized `product.price`. No hardcoded currency or price. Configure/approve purchases in your developer account before testing. These permanent products are restored from `payments.getPurchases()` on launch/account changes; **they must not be consumed**. Cloud/local flags never grant purchased ownership.

Private Rooms is deliberately not sellable in this build because there is no working room backend. The private-host button appears only for a restored owner and remains disabled while servers are unavailable. Before enabling sales in a future patch, implement receipt verification and authoritative room entitlements on the backend. `signed:true` is not enabled now: this build processes the two non-consumables client-side as documented, and does not ship any secret key.

## Flags

SDK values are strings. Boolean switches accept `1`, `true`, or `True` for enabled; `0`, `false`, or `False` disable. `free_multiplayer` explicitly supports `True`/`False`. Flags are read once per launch, with defaults below. Client targeting parameters: `device`, `language`, `build=block12`.

| Flag | Default | Effect |
|---|---|---|
| `ads_enabled` | `1` | Master switch for game-triggered advertising. |
| `banner_enabled` | `1` | Request sticky banners in menus and gameplay for eligible non-owners. |
| `interstitial_enabled` | `1` | Interstitial at death Retry and completion→main-menu transitions. |
| `rewarded_enabled` | `1` | Rewarded section unlocks and temporary banner-free period. |
| `interstitial_cooldown_seconds` | `180` | Minimum interval; clamped to 60–3600 seconds. |
| `rewarded_quiet_seconds` | `600` | Temporary banner-free period; clamped to 60–1800 seconds. |
| `iap_enabled` | `1` | Enables catalog/purchase UI; restoring existing purchases still happens when disabled. |
| `private_rooms_sales_enabled` | `0` | Reserved additional sales guard. Cannot override the missing backend in this patch. |
| `free_multiplayer` | `true` | True: free entry. False: rewarded access for the current page session once servers work. |
| `multiplayer_enabled` | `0` | Reserved service availability guard; cannot manufacture a working backend. |
| `leaderboards_enabled` | `1` | Enables leaderboard requests and submissions. |
| `rating_enabled` | `1` | Eligibility-checked, unrewarded rating offer. |
| `shortcut_enabled` | `1` | Eligibility-checked, unrewarded shortcut offer. |
| `other_games_enabled` | `1` | Developer-game hero carousel and More games. |
| `analytics_enabled` | `1` | Extra private diagnostics. Public progress/counters remain available when disabled. |
| `carousel_seconds` | `7` | Hero rotation, 4–30 seconds; respects reduced motion and interaction. |
| `menu_variant` | `archive` | `archive` or `compact`, for presentation-only A/B tests. |
| `hint_seconds` | `8` | Initial/input-switch hint duration, 0–30 seconds. |

No flags modify monster speed, map probabilities, collision, stamina, RNG consumption, fixed simulation timing or death conditions. These presentation/operational parameters are the safe experiment surface for a parity port.

In the console enable sticky ads **with API control** so show/hide requests can enforce purchases and flags. No-ads ownership cannot suppress platform-managed startup advertising through these APIs. Platform startup ads are handled through pause/resume events. If purchase history cannot be verified, game-triggered advertising is conservatively suppressed rather than risking showing ads to a paid owner.

## Section access and rewards

The three cards are Upper sector, Lower sector, Second area. Section 1 completion is the native Upper→Lower sector checkpoint. It permanently unlocks Sections 2 and 3. Full completion does so as well. Before then each locked card shows a video badge and asks for explicit confirmation. Only `onRewarded` grants the selected permanent unlock; dismissal/error grants nothing. Unlocks synchronize through cloud data. Selecting a later section does not earn a full-run record.

With `free_multiplayer=False`, the entry gate explains that rewarded video helps pay for servers. Access is held only in memory for the current page session, never restored from cloud and reset on account changes. Because there are **no servers yet**, the watch button is disabled rather than requesting a video for unusable access. Public rooms, public host/join and private host are honestly unavailable. No fabricated room IDs or participants. A future backend patch must replace the explicit offline guard and enforce the session access token server-side.

There is no revive, gameplay advantage or rating/shortcut reward. A separate voluntary video offer provides a temporary banner-free interval. Ad overlays own their own pause reason; closing an ad never dismisses an existing user pause. Interstitials never interrupt movement or scares.

## Profile, cloud and checkpoints

The main-menu personnel plaque shows SDK name/avatar when available, otherwise a stable D-#### identifier and guest icon. A custom nickname is independent of the Yandex account name and saved in the versioned profile. Authorization is voluntary and explained.

Cloud key: `scp087`, schema version 2. Device cache: `scp087.save.v2:<current player ID>`. Settings retain -1 Auto / 0 Russian / 1 English. Existing Block 11 local settings are migrated once. Future schemas are never overwritten. Each save uses immediate `setData(..., true)` and serialized, debounced writes; failed writes remain visibly failed and retry later. The game does not infer success from queued SDK state. Server-synchronized time chooses newer settings/profile, while completion/unlocks/best progress merge monotonically and per-device counters merge by component maxima.

The SDK offers no compare-and-swap transaction: simultaneous device writes remain best effort. Local state is retained, accounts are isolated, and account-selection dialogs suspend synchronization. After selection the active run returns to the menu and player/profile/data/purchases are refreshed. This is not a guarantee of mathematically atomic multi-device storage.

Checkpoints represent **native sector/area entrance choices**, not arbitrary frame snapshots. Saved chapter, seed, generator version and hidden First-area sector reproduce an entrance generation; transient scare, GPU and audio state are not serialized. Continuing starts a fresh deterministic entrance, with full-run eligibility disabled. The source writes sector/area choices in `game.bb` at the Upper→Lower checkpoint and First→Second transition. Live in-memory Resume remains unchanged. No mid-scare save/load is added.

## Environment and navigation

Auto language uses `environment.i18n.lang`; manual language keeps precedence for text, textures and voices. App ID identifies the current app. `payload=room:ABC123` opens invitation entry and pre-fills a validated room code. Only explicit Copy calls the Yandex clipboard API; no clipboard reading. Promotional `referrer` is observed; allowed `intent` values are `shop`, `leaderboards`, `multiplayer`. Known `inappId` routes to the shop but never buys automatically. Other values are ignored.

SDK device methods are combined with the existing iPad-aware workaround; input mode remains independent. Fullscreen is a settings button using the SDK, with current status tracked. TV Back opens navigation/pause, and a TV-specific confirm dialog dispatches EXIT. There is no desktop/browser Quit button.

## Other games and engagement

The hero carousel loads current-domain/platform games via GamesAPI, with covers/titles, auto rotation and left/right controls. Clicking validates the destination through getGameByID before navigation. No hardcoded fake promotions. More games shows the same supported catalog. Empty/error states stay honest.

Rating/shortcut offers appear at death after meaningful play or on completion, subject to SDK availability. They require explicit user action and never grant rewards. SDK limits/eligibility are respected. Shortcut wording does not promise a game-specific shortcut on every browser.

## Private versus player-visible statistics

The **Expedition records / Архив экспедиций** screen contains three groups: expeditions, descent/travel, survival. Public totals: sessions, expeditions, footsteps, full legitimate completions, gameplay duration, deepest valid descent, deaths, average active time before death. Leaderboards publish only the four configured competitive scores.

Private diagnostics are omitted from that UI and the public numeric-stat snapshot: death event ID, nearby killer skin when observed, death-time buckets, death-floor bands, event activations per floor/run, sprint/low-stamina/airborne duration, input-mode durations/switches, movement distance in native units, scripted relocations, background/focus loss, settings/language changes, menu visits, ad/reward counts, purchases, paying-status category, device/language class, loading duration, rendered-frame count and asset/context failures. Unknown causes stay unknown; nearby skin is contextual evidence, not a guaranteed killer identification.

These are bounded aggregate counters, not recordings of input, messages, names, IP addresses or raw movement paths. They are stored with the player's cloud/device record. `privateTelemetry()` prepares the private aggregate view for a future authenticated backend; **no request is sent to scp087-online.davilkusgames.com in this patch**. “Private” means excluded from player-facing pages, not cryptographically secret from the owner of a browser client. SDK numeric statistics mirror only public counters; `incrementStats({launchesObserved:1})` is a separate diagnostic visit signal, never blindly retried after an ambiguous response.

Future community-wide reports need backend ingestion, deduplication and aggregation. They cannot be produced by summing a fabricated local population.

## Development and release checks

- `npm run dev`: ordinary Vite/local mode, without fabricated SDK success.
- `npm run build`, then `npm run dev:yandex -- --app-id YOUR_REAL_DRAFT_ID`: official SDK development proxy serving `dist`. Open the URL printed by the proxy; do not replace `/sdk.js` with a custom-domain URL.
- `npm test`: full source-oracle regression plus SDK mocks and happy-dom interaction tests.
- `npm run test:platform`: focused Block 12 tests.
- Draft with `debug-mode=16`: check one init/Ready; correct Gameplay start/stop; real guest/auth/cloud behavior; account selection; banners, interstitial, reward dismissal/acceptance; both purchase histories; four board IDs; rating/shortcut eligibility; TV Back/Exit; Safari/iOS/Android/browser/device acceptance.

The dev proxy, happy-dom, SDK types and test tooling are development-only and are not bundled into the game runtime. No WASM or engine adapter was introduced.

Official references reviewed 2026-11-15:
- https://yandex.com/dev/games/doc/en/sdk/sdk-about
- https://yandex.com/dev/games/doc/en/sdk/sdk-game-events
- https://yandex.com/dev/games/doc/en/sdk/sdk-events
- https://yandex.com/dev/games/doc/en/sdk/sdk-player
- https://yandex.com/dev/games/doc/en/sdk/sdk-purchases
- https://yandex.com/dev/games/doc/en/sdk/sdk-adv
- https://yandex.com/dev/games/doc/en/sdk/sdk-leaderboard
- https://yandex.com/dev/games/doc/en/sdk/sdk-config
- https://yandex.com/dev/games/doc/en/sdk/sdk-environment
- https://yandex.com/dev/games/doc/en/sdk/sdk-params
- https://yandex.com/dev/games/doc/en/sdk/sdk-review
- https://yandex.com/dev/games/doc/en/sdk/sdk-shortcut
- https://yandex.com/dev/games/doc/en/sdk/sdk-other-games
- https://yandex.com/dev/games/doc/en/sdk/sdk-server-time
- https://yandex.com/dev/games/doc/en/concepts/local-launch
