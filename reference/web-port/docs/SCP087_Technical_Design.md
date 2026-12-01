# SCP-087-B Extended Edition - Web Port
## Technical design and implementation roadmap

Version 1.1 - 14 November 2026 - planning revision

This document records the agreed product requirements, asset contract, architecture,
SDK integration, input behavior, and implementation order. Game, menu, SDK adapter,
physics, and multiplayer implementation have not begun. Prepared media and offline
conversion/verification tools are preproduction work. Setup commands at the end are
instructions for the later implementation stage.

Revision 1.1 changes the design only. The previously converted asset package and
its validation reports still describe the earlier PNG and forced-stereo
conversion. PNG-only images and source-aware mono/stereo encoding are requirements
for the next asset pass; no media is reconverted in this document revision.

## 1. Agreed scope

Recreate Extended Edition 4.1 in a browser, preserving the original single-player
movement, room-generation rules, scares, monsters, audio atmosphere, and endings.
Add a web menu, complete Russian/English localization, touch controls, automatic
gamepad switching, Yandex Games integration, and a new multiplayer room service.
Multiplayer is implemented only after the complete single-player port is stable.

| Requirement | Decision |
| --- | --- |
| Client language | TypeScript, strict type checking |
| Build system | Vite, vanilla TypeScript template, ES modules |
| WebGL helpers | TWGL.js; no Babylon.js or Three.js |
| Graphics baseline | WebGL 1, GLSL ES 1.00, Uint16 mesh indices |
| Runtime WASM | None planned |
| Texture containers | DDS for BC; raw ETC mip blocks described by the manifest; no KTX/KTX2 |
| GPU texture families | BC1/DXT1 for opaque, BC3/DXT5 for alpha; ETC1-compatible RGB with optional separate alpha plane |
| Ordinary images | PNG for every ordinary/raster image; no JPEG or WebP |
| Runtime audio | MP3 only; no Vorbis, Ogg, or Opus |
| Audio conversion profile | 128 kbps CBR, 44.1 kHz; mono for mono/identical channels, stereo for distinct L/R; high-quality LAME |
| Platforms | Windows, macOS, Linux, Android, iOS, iPadOS |
| Browser coverage | Chromium browsers, Firefox, Safari; actual release matrix must be tested |
| Controls | Keyboard/mouse, touch, browser Gamepad API |
| Frame pacing | Default 60 FPS; selectable 30/60/90/120/144/display refresh; browser-managed VSync; fixed 60 Hz simulation |
| Haptics | Sparse jumpscare/event vibration where supported, with a user setting |
| Language authority | Persisted -1 Auto / 0 Russian / 1 English; Auto follows SDK environment; live changes from pause |
| Saves and progress | Yandex SDK cloud saves; versioned payload |
| Multiplayer transport | Secure WebSockets and our own authoritative backend |
| Multiplayer service | scp087-online.davilkusgames.com |
| Backend framework | Choose Node.js/TypeScript or ASP.NET Core at the final multiplayer milestone |
| Multiplayer entry points | Create room, Join room, Explore public rooms |
| Rooms | Public/open or private/closed; joining by code |
| Advertising | No game-triggered advertising calls or rewarded-ad features |
| Removed desktop behavior | No old launcher, resolution selector, application Exit, or window-closing action |

“No fallbacks” means one capability-selected supported GPU encoding is requested,
with no texture retry/transcoder chain. It does not make compression extensions
mandatory in WebGL 1. If neither supported compression family is exposed, show a
localized unsupported-graphics message. Do not silently download ordinary image
textures as a replacement. PNG UI artwork is a separate intended asset type.

## 2. Evidence from the original game

The supplied EN and RU releases contain the same four Blitz3D source files:
game.bb (5,950 lines), server.bb (2,178), dreamfilter.bb (41), and bumpmapping.bb
(166). There are 8,335 lines including comments and blank lines. All models are
identical between languages. Fifteen images and twenty audio files differ.

The source reserves 210 floor slots, creates first-area rooms at indices 0-135,
second-area rooms at 140-170, and a separate ending scene at index 200. An event's
floor index, a room instance index, a displayed floor label, and leaderboard
progress must remain separate concepts. The 210 slots are not 210 unique models.

| System | Source anchors | Port implication |
| --- | --- | --- |
| Movement and timing | game.bb:689,844,1042-1283 | Fixed 60 Hz simulation, independent of display refresh rate |
| Player ellipsoid | game.bb:431-433,488-492 | Horizontal radius 0.2, vertical radius 0.72 |
| Collision groups | game.bb:644-652 | Explicit player, enemy, friendly, invisible, and map interaction rules |
| Floor placement | game.bb:2042-2117 | Alternating rotation/translation; generated signs |
| Map and event generation | game.bb:2219-2797 | Preserve random-call order, conditions, probabilities, and overwritten assignments |
| Event state machines | game.bb:2885-5339 | Integer timers, visibility/distance gates, moving geometry, audio cues |
| Enemies | game.bb:1943-2039 | Animated mental model with different skins and steering rules |
| Screen feedback | dreamfilter.bb | Previous-frame feedback, not an ordinary spatial blur |
| Multiplayer | server.bb | Existing roles/scare behavior is reference; raw UDP transport is replaced |

The original game is the behavioral reference. The original EXE was not executed
in this investigation. Source and asset inspection do not prove exact EXE/source
equivalence. The fidelity milestone needs a desktop reference recording and a
repeatable route through each event before claiming a 1:1 recreation.

## 3. Asset workspace and format contract

The prepared directory contains public/assets, reference/source, reference/audit,
reports, documentation, and offline conversion tools. The final game repository
will copy public/assets without introducing duplicate language-wide directories.
Legacy EXE/DLL files and original Ogg media do not belong in its public directory.

### 3.1 Identity, localization, and deduplication

Each unique original payload has one content-derived asset ID. Logical original
paths resolve through a locale map. Identical EN/RU assets resolve to the same ID;
different assets resolve to the corresponding language ID. A later encoding
selection chooses BC or ETC within that one localized asset. Locale selection
and GPU-format selection are independent.

There are 74 unique image payloads including the icon, 132 unique audio payloads,
64 model paths, and one source font across the input releases. Three pairs of
different texture filenames also contain identical bytes. Retain their aliases:
concretefloor/concretewall, concretefloor_a2/concretewall_a2, and the two
Spinnen_Bein_tex_COLOR_ filenames. The full EN/RU difference list is retained
separately; do not assume every file in Radio or Ambients has a RU variant.

| Manifest information | Purpose |
| --- | --- |
| Source logical paths, locale aliases, SHA-256 | Traceability and byte deduplication |
| Image dimensions and alpha flag | UI layout and material classification |
| DDS path and BC variant | Direct desktop-family compressed upload |
| ETC RGB and optional alpha paths | Direct ETC-family compressed upload |
| Per-mip width, height, byte offset, byte length | Validate and upload each compressed mip |
| Model path, source identity, mesh/rig/animation counts | Asset loading and completeness checks |
| Audio path, duration, uniform encoding profile | Scheduling, streaming, and memory estimates |
| Material/lightmap metadata and source-frame clock | Preserve Blitz-specific rendering and animation behavior |

Production fetches only the selected language and compression family. Having
both families in the repository does not mean downloading both to each player.
Do not embed shared brick/concrete textures repeatedly inside room GLBs.

### 3.2 GPU texture selection

Query extensions on the actual WebGL context. Use S3TC when available; otherwise
use the ETC family. Both ETC1 and ETC2 can be exposed to a WebGL 1 context through
extensions. ETC2 supports ETC1 RGB bitstreams, so the same encoded RGB blocks can
be uploaded using the ETC2 RGB token when the ETC extension is exposed. [S1-S3]

| Capability | Selected representation | Alpha handling |
| --- | --- | --- |
| WEBGL_compressed_texture_s3tc | BC1 or BC3 DDS mip chain | BC3 preserves smooth alpha |
| WEBGL_compressed_texture_etc | ETC1-compatible RGB data uploaded as RGB8 ETC2 | A second grayscale ETC RGB texture supplies alpha |
| WEBGL_compressed_texture_etc1 only | Same ETC1 RGB data using the ETC1 token | Same separate alpha plane |
| Neither family | Localized unsupported-graphics state | No automatic format fallback |

BC1 is not used for arbitrary smooth alpha. For portability, the BC1 upload uses
the RGBA DXT1 enum with blocks encoded as opaque. Raw ETC files are not KTX files
and require no transcoder; their level layout lives in the manifest. All mip
chains reach 1x1. GPU versions use explicit power-of-two dimensions suitable for
WebGL 1 repeating/mipmapped textures. Original-size PNG images remain for UI.

Power-of-two conversion can resample non-POT assets, including the 567-square
NPC textures. Review facial details, alpha edges, dark gradients, and normal maps
before approving final quality. The prepared media is a conversion baseline,
not a declaration that every lossy format is visually indistinguishable.

### 3.3 Models, rigs, and lightmaps

Use glTF 2 binary files with ordinary uncompressed buffers. No Draco or runtime
mesh decoder is introduced. Compact all indices to Uint16. Preserve primitive
material assignments, UV0, UV1, node transforms, skins, inverse bind matrices,
and source animation timelines. GLB images reference external shared PNG
assets; the future loader uses image asset IDs to choose compressed GPU textures.

Thirty-three legacy .x models need array-separator normalization for strict
import. One unused editor model also needs material-identifier normalization.
map25.x is a zero-byte unused file; mapnothing.x is an intentional empty room.
Both are represented explicitly as empty prefab GLBs, not missing downloads.

The native Assimp B3D importer drops the second UV set of the static ending
scene. Static B3D conversion therefore preserves the original vertex/brush data
directly. The ending scene needs UV1 and its five lightmaps, with base texture
multiplied by the appropriate lightmap. An occlusion-map substitution is wrong.

The mental rig is reused with multiple enemy/player textures. Preserve its
original frame indices; a header FPS is not the gameplay playback rate. Examples
include walk 0-14, attack 32-44, idle 205-299, multiplayer death 166-173, and
standing frame 301. The source spider has no animation clip; it is moved by script.

Known historical missing textures and absolute Windows paths require explicit
recorded mappings. Unknown source materials must not become unnoticed missing
HTTP requests. The mapping report distinguishes source texture overrides and
neutral/editor substitutions; those unused/editor scenes need visual review.

### 3.4 MP3 and native audio

Audio retains a uniform 128 kbps CBR / 44.1 kHz high-quality MP3 profile, but
channel count follows the decoded source. Preserve a one-channel source as mono.
For a two-channel source, compare the complete decoded left and right sample
streams before lossy encoding: if every paired sample is identical, encode one
channel as mono; otherwise retain stereo. Do not use approximate similarity,
a short sample, metadata alone, or post-MP3 comparison to decide. Silent but
different channels do not count as identical. Record the source channels,
comparison result, and output channels per asset. This is a uniform encoding
profile with content-dependent channel count. CBR can increase the size of
some formerly low-bitrate sounds; measure the resulting full-route download.
Different samples need not achieve equal perceptual quality merely because the
encoding settings match. Preserve source credits where present.

Use one native AudioContext, unlocked by a deliberate play/input gesture.
Short effects use decoded buffers and reusable gain/panner routing. Long music,
ambience, and radio tracks stream through media elements connected to the native
audio graph. Never eagerly decode the complete soundtrack on phones. One long
track alone needs roughly 87 MiB of decoded stereo float data at 44.1 kHz.

Preserve the original dry and pre-reverberated recordings as separate sounds;
do not add another reverb effect by default. MP3 encoder delay and loop boundaries
must be checked on actual browser decoders. Store loop regions or crossfade
rules if necessary. Audio-clock cue completion takes priority over guessed
timers when a sequence waits for a recording to finish.

## 4. Client architecture

TWGL wraps WebGL operations; it does not supply a game engine, glTF scene loader,
animation player, character controller, navigation, or game state machine. [S4]
These systems will be small explicit modules with testable contracts.

| Module | Responsibility | Must not own |
| --- | --- | --- |
| Bootstrap | SDK initialization, configuration, capability check, essential assets, menu readiness | Gameplay rules |
| Platform adapter | Yandex SDK lifecycle, device classification, cloud, leaderboard, prompts, developer links | Renderer internals |
| Input router | Pointer/keyboard/gamepad actions and active input mode | World movement or SDK device type |
| Simulation clock | 60 Hz ticks, bounded catch-up, pause ownership | Display refresh timing |
| World state | Room instances, floor/event IDs, actor state, run progress | DOM widgets |
| Generation | Verified PRNG and original map/event assignment order | Drawing or asynchronous network operations |
| Collision | Swept ellipsoid/triangle movement, contacts, moving blockers, ray queries | Rendering visibility |
| Monsters/events | Source-driven behavior and event transitions | Unstructured global browser state |
| Renderer | TWGL buffers/programs, camera, materials, skinning, fog, feedback, culling | Save writes or event probabilities |
| Audio | Streaming/buffered sounds, channel fades, listener/emitters, pause/resume | Run completion decisions |
| UI/localization | Menu, HUD, settings, dialogs, translated strings and action hints | Direct WebSocket protocol handling |
| Persistence | Schema validation, migration, queued saves, progress merge policy | Rendering frame loop |
| Network, later | Room protocol, prediction/reconciliation, snapshots | SDK implementation details |

Use resource handles and a bounded cache for meshes, textures, and sounds.
Dispose WebGL buffers/textures/render targets on eviction. Handle context loss
and restoration by reconstructing resources from retained asset descriptors.
Restore CPU-side world state independently of GPU resource reconstruction.

## 5. Startup, menu, and game lifecycle

### 5.1 Startup order

1. index.html opens the web application and displays a minimal localized loading state.
2. Load the correct Yandex SDK script and initialize YaGames exactly once.
3. Register platform pause/resume and account-dialog handling early.
4. Read SDK language and device classification; create the initial input profile.
5. Acquire player/cloud state without forcing an authorization dialog.
6. Check WebGL and texture capabilities; load the essential menu asset group.
7. Build a fully interactive menu with controller focus and touch hit targets.
8. Call LoadingAPI.ready once the menu is usable and the initial loading overlay is gone.
9. Load the selected gameplay section after the user starts/continues a run.
10. Unlock audio from that user action and mark gameplay active only when it actually starts.

Use /sdk.js for a Yandex-hosted game and the official absolute SDK URL for an
approved self-hosted integration. Local development has an explicit test-platform
mode; it must never masquerade as a production cloud-save or leaderboard success. [S5]

Game Ready does not wait for the complete soundtrack, all room meshes, review
eligibility, or multiplayer initialization. Required menu interactions must work
when readiness is reported. GameplayAPI.start/stop describe active play, not the
existence of a requestAnimationFrame loop. [S6]

### 5.2 Menu contract

Main menu: Singleplayer, Multiplayer, Settings, Leaderboards, More games, Credits.
The first two are the primary actions. Review and shortcut actions appear only
when appropriate and available. Singleplayer exposes New game and Continue when
a compatible cloud checkpoint exists. Chapter/unlock behavior is handled inside
Singleplayer, rather than bringing back the desktop launcher.

Pause menu: Resume, Settings, Main menu. Death: Retry and Main menu. A future
network session has Leave room as a session action. None of these closes the
browser page, terminates the application, or offers a desktop Exit command.
There is no manual display-resolution selector. Settings initially include
mouse sensitivity, touch sensitivity, controller look sensitivity/deadzone,
invert look Y, gamma/brightness, volume levels, and vibration enabled/disabled.

### 5.3 Pause ownership

Track separate pause reasons: user pause, hidden tab, lost focus/pointer lock,
platform overlay, account dialog, loading, controller disconnect, and terminal
game states. Removing one reason must not cancel another. Returning from a
rating dialog must not resume a game the player had already paused.

On pause, stop simulation and gameplay audio as appropriate, clear held input,
release captured pointers where required, and report inactive gameplay. Resume
only when the relevant reasons are cleared and the intended scene is playable.
Do not run a long catch-up simulation after a backgrounded iPhone returns.

The game makes no advertising calls. Platform-provided startup interruptions
are still handled through SDK pause/resume; the absence of game-triggered ads
does not control the platform's own presentation policy. [S7]

## 6. Full Yandex Games integration

“Full” covers the requested platform features and lifecycle integration. Payment
and advertising modules are not enabled merely because the SDK exposes them.

| Feature | SDK contract | Intended game behavior |
| --- | --- | --- |
| Initialize | YaGames.init() | One platform session before SDK-dependent services |
| Game Ready | features.LoadingAPI.ready() | Once after the interactive main menu is ready |
| Gameplay status | features.GameplayAPI.start()/stop() | Actual play/resume versus pause/menu/terminal states |
| Language | environment.i18n.lang | Startup authority for RU/EN strings, textures, and voices |
| Mobile classification | dgSDK_Core(5).jslib IsMobilePlatform logic, including SDK positives plus iOS/iPadOS browser checks | Initial UI layout; never the exclusive input-device gate |
| Player | getPlayer(), player.isAuthorized() | Guest play is possible; sign-in is a deliberate action when useful |
| Cloud saves | player.getData(), player.setData() | Versioned settings, unlocks, best progress and supported checkpoints |
| Leaderboard | leaderboards.setScore(), getEntries(), getPlayerEntry() | Progress ranking and player position |
| Method availability | isAvailableMethod() | Check optional/authorization-dependent operations |
| Game rating | feedback.canReview(), feedback.requestReview() | Eligible, contextual review action without blocking play |
| Shortcut | shortcut.canShowPrompt(), shortcut.showPrompt() | User-triggered eligible shortcut action |
| Developer games | features.GamesAPI.getAllGames(), getGameByID() | Available developer-game cards/links for the current platform/domain |
| Pause/resume events | on/off game_api_pause, game_api_resume | Suspend and safely restore gameplay/audio |
| SDK environment | environment.app, payload, referrer when relevant | Build/platform context and explicitly supported entry payloads |
| Trusted wall time | serverTime() if needed | Save/prompt bookkeeping; never simulation delta time |
| Safe storage | getStorage() if needed | SDK-backed local preferences/cache on supported integrations; not a substitute for cloud state |
| Fullscreen | screen.fullscreen if a UI action needs it | Optional explicit request; normal canvas play remains functional |
| Clipboard | ysdk.clipboard.writeText(roomCode) | Required Copy room code action in the multiplayer stage |

Language remains SDK-driven. Mobile/touch classification follows the supplied
`dgSDK_Core(5).jslib` IsMobilePlatform function (lines 250-265), not SDK device
classification alone. Port the following behavior without depending on Unity:

1. If SDK deviceInfo.isMobile() or deviceInfo.isTablet() returns true, classify
   as mobile. Catch SDK access errors and continue browser checks.
2. Otherwise read navigator.userAgent (empty string if missing). Detect a Mac-like
   identity when the UA contains Mac, case-insensitively, or platform is MacIntel.
3. Classify a Mac-like identity as iPad when maxTouchPoints is greater than 1.
   Only when maxTouchPoints is undefined, use the supplied ontouchend-in-document
   test instead. Do not substitute that test when maxTouchPoints is explicitly 0.
4. Otherwise match the supplied case-insensitive whole-word mobile UA alternatives:
   Android, webOS, iPhone, iPad, iPod, BlackBerry, IEMobile, Opera Mini, Windows Phone.
5. Missing navigator or an error in browser checks returns false, as in the source.

An SDK desktop result must not suppress the iPad/browser checks. Treat the result
as a combined mobile/tablet layout flag; it does not reliably distinguish phone
from tablet. Screen dimensions choose layout size. Keep this flag independent
of active touch/gamepad/keyboard mode. Acceptance cases include SDK-false iPhone,
iPad desktop UA with MacIntel plus multitouch, the legacy missing-maxTouchPoints
case, ordinary desktop Mac, and SDK-positive Android/tablet.

Optional SDK functions fail independently: no available shortcut/review result
must never stop Singleplayer, the menu, or loading. Add a feature only where it
serves an actual flow; avoid an unused catalogue of SDK wrappers.

### 6.1 Cloud-save design

Proposed root save key: scp087Save. The schema owns schemaVersion, build/content
version, revision, update timestamp, settings, unlocks, best progress, completion
flags, and an optional checkpoint record. The checkpoint stores seed, verified
progression location, player/stamina state, and supported event state. Do not
serialize engine objects, decoded audio buffers, random function closures, or
WebGL handles. Saving only the current floor is insufficient for random/event replay.

Before implementing arbitrary mid-event saves, first support original-style
sector/area checkpoints. Expand the checkpoint schema only when every relevant
event can restore its actors, blockers, timers, and sound scheduling correctly.
Settings and best-progress data can be implemented before full run continuation.

Cloud is the production source of durable progress. The save queue debounces
settings, serializes writes, and saves at meaningful checkpoints and run endings.
Display pending/failed status truthfully. Do not depend on a final unload write.
Migration must be explicit and idempotent. An unsupported newer schema must not
be overwritten by defaults. Merge unlocks/completion monotonically and retain the
highest compatible best-progress value. Cross-device SDK writes are not assumed
to provide compare-and-swap; document the conflict policy rather than promising
an atomic global merge.

Relevant SDK facts: getPlayer initializes the Player object; getData/setData are
the cloud object methods. setData is limited to 200 KB; a queued save is not a
confirmed server flush. Its current rate limit is 100 requests per five minutes.
isAuthorized replaces the deprecated getMode check. An SDK storage object is
available through getStorage for relevant local-storage needs. [S10]

### 6.2 Leaderboard design

Proposed technical name: deepest_progress_v1; descending numeric score.
The initial rule is highest legitimate single-player progression reached.
Use a deliberate progress ordinal, not raw world Y or the ending scene's index
200. Synthetic teleports, test floors, chapter shortcuts, and debug controls do
not create competitive progress. Continue a valid saved run using its run ID and
seed. Decide the exact ordinal mapping and completion/tie policy before enabling
production score submissions.

Keep best score and run eligibility separate from the current visible floor.
Submit a higher valid best score at a checkpoint or run end; avoid frame-by-frame
writes. Opening the leaderboard loads a bounded result page plus the player's
entry where available. Do not manufacture local opponents or fake rankings.

Use the current direct leaderboards API; getLeaderboards is deprecated. setScore
needs authorization and method availability; the board must be created in the
developer console. Lack of authorization must not block play. SDK client-side
scores alone are not an authoritative anti-cheat system. [S11]

### 6.3 Rating, shortcut, and developer links

Offer a review at a calm milestone or from the menu, after meaningful play.
Check canReview first, respect its result, and do not repeatedly request a
review in the same session. A declined/dismissed review never affects progress.
Pause ownership covers any platform overlay. [S12]

Show the shortcut action only after canShowPrompt indicates availability. Invoke
showPrompt on the user's action and record its outcome for UI bookkeeping.
Do not assume that a shortcut is available on every phone/browser. [S13]

Populate More games from GamesAPI results and use returned supported links for
the current domain/platform. Hide unavailable game entries and avoid embedding
guessed Yandex app URLs. These cards are developer navigation, not ad rewards. [S14]

## 7. Localization contract

The persisted language ID is -1 (Auto), 0 (Russian) or 1 (English). Auto resolves
against the Yandex SDK environment; unsupported languages resolve to English.
Manual selection takes precedence over the environment, including after refresh.
Local storage holds a validated versioned settings payload until Block 12 adds
cloud synchronization. A language change is allowed during pause: retain the run,
freeze simulation/audio, rebuild locale-dependent artwork, and replace active
recording URLs at the same elapsed time (clamped to the new duration). Complete
metadata/seek before resuming. MP3 hosting must support ordinary byte-range
requests for seeking. Shared locale-independent payloads retain the same IDs.

Every user-facing string has a translation key: menus, pause/death screens,
settings, control hints, unsupported-graphics/loading/save/network errors,
leaderboard states, review/shortcut actions, room creation/joining/exploration,
room-full/version-mismatch/reconnect states, credits, and relevant generated signs.
No Russian-only or English-only literal strings are allowed in application flows.

The existing RU edition translates artwork and voices but leaves button text
English. The new game must cover that missing UI translation. Review shared
voice/media and any embedded English text before claiming full localization;
byte-identical source media does not prove that it contains no translatable speech.
Use the original localized assets where present; do not duplicate common meshes
or music. Russian recordings with different durations use their own cue lengths.

The supplied Pretext font is retained for supported title/sign glyphs. Use a
verified Cyrillic-capable UI font or system monospace for Russian. Courier.ttf
is referenced by the old source but was not supplied; do not add an unresolved
font dependency. Test Russian line lengths and controller labels at phone widths.

## 8. Unified input and automatic switching

Device category, active input mode, connected devices, and active UI scene are
independent state. The same InputFrame feeds movement/events in single player
and the later multiplayer client. It contains movement axes, look delta/rate,
interact pressed/held, sprint held, pause pressed, menu navigation/confirm/back,
and the originating input mode. Rendering and networking do not read raw DOM or
gamepad events directly.

### 8.1 Desktop and touch actions

| Action | Keyboard/mouse | Touch | Standard gamepad proposal |
| --- | --- | --- | --- |
| Move | WASD and original arrow keys | Left movement joystick | Left stick |
| Look | Mouse / pointer lock | Right look area or look stick | Right stick |
| Sprint | Hold Shift | Hold Sprint button | Hold left bumper; remappable later |
| Interact | Original primary mouse action | Interact button | Primary face button / right trigger |
| Pause | Escape | Pause button | Menu/Start |
| UI navigation | Pointer and keyboard focus | Tap / scroll | D-pad or left stick, confirm/back |

Do not add jump or manual crouch merely because a controller has spare buttons.
The source's exhaustion/camera lowering behavior is part of movement fidelity.
Keep look sensitivity per input family; analog look rate is time-based, while
mouse/touch deltas have their own scaling. Preserve the original mouse smoothing
as an independently testable behavior.

On phones and tablets, touch controls are active by default: a left movement
joystick and a right look joystick, with a drag-look area available as a layout
preset. Use independent
pointer IDs so moving, looking, sprinting, and interacting can happen together.
Capture pointers; reset them on pointercancel, blur, pause, rotation and lost
capture. Apply touch-action policy to the gameplay surface, without breaking
scrollable menus. Position controls within safe-area insets and away from
browser/OS edge gestures. Support both portrait and landscape layout, with
landscape as the preferred playing layout.

### 8.2 Input-mode state rules

| Current mode / event | New mode | Required behavior |
| --- | --- | --- |
| Touch or keyboard/mouse; fresh meaningful gamepad activity | Gamepad | Hide touch graphics; show controller hints; clear previous held actions |
| Gamepad; gameplay-screen touch or a hidden control wake zone is touched | Touch | Reveal controls immediately; route the pointer to its intended touch action |
| Gamepad; fresh keyboard/mouse input on desktop | Keyboard/mouse | Update hints; keep controller available for the next fresh action |
| Any mode; controller merely connects | Unchanged | Connection alone does not take input ownership |
| Any mode; stick drift below deadzone | Unchanged | No menu motion, camera drift, or mode change |
| Touch; a gamepad axis remains held from before the touch | Touch | Require fresh pad activity before switching back |
| Any mode; active controller disconnects during gameplay | Paused / scene-owned | Clear actions, show a localized message, allow touch or keyboard recovery |

Hidden touch controls must remain discoverable without an impossible tap on
invisible buttons. A canvas touch/wake-zone listener stays active in gamepad mode
and restores the touch layer on the first deliberate screen contact. Menu taps
do not accidentally move the player or resume a paused run. A touch used to
restore controls is not lost or replayed as an unrelated interact action.

Use radial stick deadzones with configurable thresholds (initial proposal 0.18)
and a smaller change threshold for fresh input. Button presses use edge detection;
triggers use a deliberate activation threshold. During an active touch gesture,
avoid switching because of stale held gamepad values. Never switch modes because
a controller is simply present in navigator.getGamepads().

### 8.3 Browser gamepad support

Use the browser Gamepad API on desktop and mobile, connection/disconnection
events, and regular polling of current state. Standard mapping is the initial
supported layout. Nonstandard devices need an explicit mapping screen/profile,
not an assumption that every vendor uses the same indices. [S15]

Initial physical-controller QA: Xbox-style and DualShock/DualSense-style devices,
USB and Bluetooth where the platform supports them, Android, iPhone, iPad, and
desktop browsers. Check controller activation/user-gesture requirements, browser
focus, and iframe Permissions Policy on the actual Yandex embed. A mobile SDK
classification must never disable gamepad support. Haptics follow the sparse event policy below; their absence must not affect the controls.

### 8.4 Sparse haptics

Add a short vibration pulse to selected jumpscares and, sparingly, a small number
of major impact/threat events. Do not vibrate continuously for walking, looking,
ordinary footsteps, ambient sounds, or every monster update. An event fires its
haptic cue once, with a shared cooldown to prevent stacked/repeated pulses.
Initial tuning proposal: 80-180 ms pulses, at least two seconds between ordinary
haptic cues; review timing against scare audio rather than delaying the scare.

Route feedback to the active supported device: a connected gamepad's exposed
vibration actuator for controller mode, or navigator.vibrate for supported
handheld touch mode. Do not assume browser phone vibration exists on iOS/Safari;
unsupported APIs are a no-op. Do not vibrate both devices for one event by default.
Respect the vibration setting, browser/user activation requirements and platform
capabilities. Cancel pending vibration on pause, background, disconnect, and scene
change. Haptic failures do not block play or show repeated errors. [S19-S20]

## 9. Movement and collision fidelity

The simulation runs at 60 fixed ticks per second. Rendering defaults to a 60 FPS
cap; settings may select 30, 60, 90, 120, 144 or the display callback rate. A
requestAnimationFrame gate carries timing remainder. Raising the render cap
never raises simulation/event frequency. VSync is read-only and browser-managed:
WebGL exposes no portable switch to disable it. Do not promise native
frame-perfect presentation or draws faster than the display callback rate. [S18]
Event timers, stamina, gravity, and enemy speed stay tied to simulation ticks. Bound catch-up work and reset elapsed
time after genuine suspension. Maintain original tick update ordering until
specific behavior is proved equivalent.

| Parameter from source | Initial fidelity target |
| --- | --- |
| Forward movement | 0.02 world units per tick |
| Backward movement | 0.016 per tick |
| Strafe movement | 0.012 per tick |
| Run multiplier | 1.7 |
| Gravity velocity change | -0.004 per tick |
| Player ellipsoid | 0.2 X/Z, 0.72 Y |
| Camera offset from collider | Source-driven; nominal +0.58 before bob/exhaustion |
| Stamina maximum | 230; preserve source drain/recovery/overload ordering |

Do not normalize keyboard diagonals if the source applies independent movement
increments. Analog input scales the same per-axis movement model, preserving
keyboard maximum speeds. Verify integer conversion, float precision, angle units,
and collision ordering against Blitz semantics instead of guessing Math.floor
or using radians for source angles expressed in degrees.

Implement continuous swept ellipsoid versus static triangles with sliding,
ground/contact classification, safe separation, and moving blockers. Organize
collision geometry by room bounds/spatial cells. A ground ray alone is not an
adequate replacement for corners, pits, stair geometry, ceilings, and fast scares.
The original moves platforms/doors by script; a general rigid-body engine is
unnecessary. Add ray/visibility queries for monsters and interact targets.

Fidelity checks: timed forward/back/strafe/run distances; diagonals; stairs and
landings; wall/corner sliding; pit and fall-death thresholds; exhaustion; pause
and resume; 30/60/120/144 Hz displays with a 60 FPS render cap; touch/controller analog maximums. Record
metrics before making any accessibility or smoothing adjustments.

## 10. Generation, monsters, and scripted events

Generation must reproduce the original prefab selection, event ranges, parity
rules, guaranteed milestones, and order of random calls. Verify or implement
the original Blitz RNG algorithm and inclusive Rand behavior before claiming
seed-identical output. Persist a seed and a generator version. Adding decorative
random calls must not change event selection; use a separate random stream for
port-only presentation effects.

Floors alternate source translations (0,-2*n,0) and (8,-2*n,-7), with the odd
floor rotated 180 degrees. Establish one handedness/unit contract with the GLBs
before placing a full map. Validate door, radio, spider, and ending-scene scales
individually; do not apply a universal extra scale to already-converted models.

Reuse room geometry and material resources between instances. Generate floor
labels from a shared glyph/dynamic atlas instead of allocating a 512-square
texture for each floor. Preserve odd/random sign text through locale-aware rules.
Keep rendering culling separate from simulation/event activation and audio range.

Monster behavior is ported state by state: spawn/despawn gates, model skin,
frame ranges/rates, movement, visibility/frustum tests, remembered player
position, distance thresholds, sound cues, and kill behavior. Four wanderers in
an illusion event are separate actor instances sharing one rig/mesh resource.

Event progression is explicit data/state, with scoped ownership of blockers,
actors, emitters, lighting/fog overrides, camera effects, and temporary objects.
Avoid recreating the old shared-global conflicts between unrelated events.
Any deliberate fix to a latent source bug is recorded as a fidelity exception.

Guaranteed source milestones include lower-sector transition at 50, elevator
events at 92 and 126, the first-area finale at 127, and second-area finale at 163.
Port both complete routes and endings before treating the single-player game
as complete. A development event selector must be able to force every reachable
event without contaminating competitive progress or cloud checkpoints.

## 11. Rendering, memory, and loading

Build only the render features the source uses: textured ambient/lightmapped
geometry, skinned actors, sprites, source fog and camera effects, vignette, and
temporal frame feedback. Reproduce appearance before adding modern effects.
Gamma is a presentation adjustment with a neutral default; define texture
color space, fog blending, lightmap multiplication and final output consistently.

The temporal effect uses separate previous/current RGBA8 targets. Never sample
the active render attachment. Choose target size from the actual canvas and
internal render scale. No visible resolution menu is added. An internal scale
can be selected automatically after performance tests and must not change gameplay.

Use GPU skinning where WebGL limits permit. For the supplied rig, do not assume
every WebGL 1 implementation has enough vertex uniforms. Define a bounded CPU
skinning path if required by the chosen minimum devices; it is JavaScript, not
an alternate asset codec. Preserve both animation and skinning correctness in
the asset viewer before adding gameplay AI.

| Load group | Typical contents | Trigger |
| --- | --- | --- |
| Boot/menu | UI strings, essential artwork/font, settings/cloud metadata, manifest | Startup |
| First playable section | Default/first room, common world textures, movement effects, initial audio | Singleplayer start/continue |
| Nearby room/event group | Required mesh/material/audio dependencies | Ahead of player progression |
| Lower sector / next area | Upcoming area textures, events, long tracks | Before transition |
| Finale | Ending geometry, lightmaps, actors, audio | Before entering its route |
| Multiplayer UI/network | Room views/protocol support | Multiplayer entry, final phase |

The original launcher artwork is retained as converted reference media, but the
new game does not download it merely to reproduce the removed desktop launcher.
Deduplicate requests, cancel unneeded preloads, and evict by dependency/reference
counts. Cache versioned immutable assets; avoid downloading unused language or
compression variants. HTTP Brotli/gzip is browser-native and does not introduce
application WASM.

Initial engineering targets, to be measured rather than advertised: an
interactive boot/menu payload around 1 MiB compressed excluding the SDK, a
first-playable download around 5 MiB, stable 60 fps on the reference desktop,
and a stable selectable internal performance target on representative phones.
Record actual transfer, resident texture memory, decoded-audio memory, draw
calls, simulation/render time, and transition spikes before fixing release budgets.

## 12. Multiplayer, implemented last

The service is hosted at scp087-online.davilkusgames.com with HTTPS/WSS. The
browser never opens UDP sockets or connects directly to the old native server.
The original host/client rules remain a gameplay reference, not a protocol to
copy byte for byte. The backend technology decision remains open until this phase.

| Backend option | Advantage | Cost to evaluate |
| --- | --- | --- |
| Node.js + TypeScript | Shared movement/generation/protocol code and one language | Event-loop budgets, per-room scheduling and deployment discipline |
| ASP.NET Core | Familiar server tooling, typed services and good concurrency | Shared client/server rules require cross-language parity tests |

For these requirements Node/TypeScript is the initial recommendation, but no
backend scaffold, server implementation, domain/DNS change, or deployment is
part of preproduction. Select using a small measured room-simulation prototype
after the client single-player simulation is stable.

### 12.1 Room experience

Multiplayer opens Create room, Join room, and Explore. Create chooses a room name,
public/open versus private/closed visibility, and supported settings. The owner
receives a shareable code. The Copy room code action uses
ysdk.clipboard.writeText(roomCode) on the user gesture; show success only after
resolution. On failure, retain a selectable visible code with a localized copy
error. Do not replace the SDK call with navigator.clipboard or legacy execCommand.
Join accepts a code and shows localized validation.
Explore lists public rooms only, with player count/capacity, joinability, and
compatible build information. A private room is unlisted and reachable by its
code. Visibility is distinct from full/started/temporarily locked admission state.

Room states: lobby, loading, playing, finishing, closed. Decide the player cap
from mobile/network measurements; the old implementation supports up to 32 slots.
Do not promise an untested capacity. Host controls, late joining, reconnect grace,
host departure and room lifetime have explicit rules before implementation.
The authoritative server continues running when a player's local menu opens.
Room membership and world state are not serialized into Yandex cloud saves.

### 12.2 Protocol and authority

Proposed message families: hello/version, createRoom, joinRoom, listRooms,
roomSnapshot, setReady, startRun, input, worldSnapshot, event, chat, leaveRoom,
ping/pong, reconnect, and structured error. Exact schemas are designed in the
network milestone. Begin with readable bounded JSON messages and versioning;
binary packing is a later measured optimization, not a prerequisite.

The server owns room membership, roles, map seed/rules, movement/collision,
event/monster state, progression, and validated actions. Clients send bounded
input frames and sequence numbers, not authoritative positions or self-granted
roles. Predict local movement and reconcile with snapshots; interpolate remote
actors. Starting proposal: 60 Hz simulation, 10-20 Hz snapshots, then profile.
Share only nearby/audible relevant state when the room/player count warrants it.

Include protocol/content version negotiation, graceful full/closed/incompatible
errors, stale-session handling, bounded chat, rate limits, and keepalive/timeouts.
Private codes are not listed in Explore. HTTPS/WSS origin configuration must
match the actual release embed. Do not assume the unsigned player ID alone is
proof of backend identity; choose the supported room identity/auth contract in
the backend design. Single-player remains usable when the room service is down.

## 13. Implementation order and acceptance gates

| Phase | Work | Completion gate |
| --- | --- | --- |
| P0 - preproduction | Source audit, converted/deduplicated media, manifest, current SDK/API research, this document | Conversion and load-verification reports; no game implementation claim |
| P1 - project and boot/menu | Vite/TS/TWGL setup, index entry, SDK initialization/language/device info, localized menu/settings, Ready API, pause ownership | Real SDK debug checks; no launcher/resolution/Exit; keyboard, touch, controller menu navigation |
| P2 - asset inspection | glTF/TWGL inspection, material/lightmap views, frame scrubber, compressed texture loader, MP3 preview | All assets load; UV1/rig/alpha/gamma checked; selected compression family verified |
| P3 - basic movement | 60 Hz clock, source ellipsoid movement/collision/gravity, camera bob/smoothing/exhaustion, native footstep/audio behavior | Reference movement metrics pass on keyboard/mouse, touch, gamepad |
| P4 - map generation | Verified PRNG, original prefab/event assignment rules, floor transforms/sign atlas, spatial queries | Seed/rule parity and full route connectivity; no missing or duplicate geometry resources |
| P5 - monsters | Rig playback, skins, steering, visibility/frustum logic, spawn/scare/kill state | Every monster behavior forced and compared to reference |
| P6 - floor events | Complete timed scares, blockers, elevator, puzzles, audio/fog/camera states | Reachable event checklist complete; off-screen/transition ordering verified |
| P7 - complete single player | Lower sector, second area, both finales/endings, death/retry, continuation/unlocks | Complete start-to-finish runs in RU and EN |
| P8 - cloud and progression | Save migration, supported checkpoint restoration, best progress, real leaderboard | Reopen/cross-device restore, failure/conflict cases, scoring eligibility; no fake success |
| P9 - SDK engagement/polish | Review, shortcut, developer games, required environment/optional objects | Eligibility, dismissal, empty/error states and full input navigation pass |
| P10 - mobile/browser release pass | iOS/iPadOS/Android layouts, safe areas, input switching, memory/loading, audio suspension, context restore | Physical-device/browser matrix and measured budgets pass |
| P11 - multiplayer | Select backend, WSS rooms/code/public listing, authoritative game, roles/scares/chat/reconnect | Multiplayer parity and room-service load tests; all controller modes/locales pass |
| P12 - publication | Final attribution/license review, platform settings, leaderboard console setup, release packaging and regression | Public build uses correct SDK paths and service configuration; all gates recorded |

The listed phases are delivery slices, not permission to delay mobile input until
the end. Mobile and gamepad controls are present in P1/P3 and exercised throughout.
Cloud settings can be introduced in P1; full checkpoint/progression handling waits
until the corresponding simulation state is stable. SDK pause/resume is P1 work,
even though review/shortcut/developer links are completed later.

Each phase produces a small reviewable build, acceptance evidence, and an updated
known-issues list. The next phase begins after the current gate is assessable.
Multiplayer remains the final major implementation feature.

## 14. Verification matrix

| Area | Required checks |
| --- | --- |
| Assets | Every manifest URL, model buffer/accessor/index, external texture, alpha plane and mip length; audio full decode and exact channel comparison; PNG-only raster outputs; source aliases preserved |
| Model fidelity | Source bounds/scale, winding, UV orientation, UV1/lightmap assignments, rig/rest pose, frame ranges, material overrides |
| Native compressed textures | Direct upload and sampling in supported browsers; BC alpha and separate ETC alpha; no KTX/transcoder requests |
| SDK lifecycle | Single init/Ready; actual Gameplay start/stop; nested pause reasons; failed optional services |
| Localization | RU/EN SDK startup selection; complete UI/media coverage; long Russian strings; dynamic control hints |
| Save | Fresh profile, compatible restore, migration, malformed/newer payload, save error, pending write, concurrent-device policy |
| Leaderboard | Eligible run, shortcuts/debug excluded, higher-best submit, guest state, missing board, loading/error/no entries |
| Touch | Simultaneous move/look/sprint/interact, pointer cancel, rotation, safe areas, browser gestures, iPad with keyboard |
| Gamepad | Connect/activate/disconnect; all UI/gameplay actions; drift; held inputs; touch-pad-touch switching; focus/overlay recovery |
| Movement | Timed speed tests, diagonals, stairs, corners, pits, platform/door contacts, exhaustion, fall death |
| Generation/events | PRNG vectors, map snapshots, original probability/order rules, every forced event, both complete routes |
| Audio | All MP3 decode, interaction unlock, spatial mix, stream memory, loops, pause/interruption/resume |
| Rendering/performance | WebGL 1, Uint16 path, target resize/context restore, limited skinning resources, frame-time/memory/transfer budgets |
| Multiplayer | Create/join/explore, private visibility, version/full-room errors, ready/start/leave, reconnect, authority and capacity |

Target devices/browsers: Windows Chrome/Edge/Firefox; macOS Safari/Chrome/Firefox;
Linux Chrome/Firefox; Android Chrome/Firefox; iPhone Safari and target alternate
browsers; iPad Safari with touch, Bluetooth controller, and keyboard/trackpad.
Include at least one older supported Apple device, not only current flagships.
The exact oldest supported OS/browser versions are a release-test result, not
an assumption derived solely from WebGL support tables.

Software browser validation proves file loading/decoding and supported API paths.
It does not replace physical iPhone/iPad/Android audio, GPU, controller, thermal,
haptic availability, or suspend/resume QA. Record unavailable test paths as pending rather than passed.

## 15. Decisions to settle at their milestone

| Decision | When | Current position |
| --- | --- | --- |
| Final texture resampling/quality | P2 | Review converted dark/alpha/NPC assets against original |
| Exact coordinate conversion | P2-P4 | Canonical glTF RH assets; prove mapping to original LH world |
| Original RNG/coercion semantics | P3-P4 | Verify before claiming seed-identical map output |
| Mid-event checkpoint scope | P7-P8 | Begin with supported sector/area checkpoints |
| Leaderboard ordinal and finish/tie policy | P8 | Deepest legitimate single-player progression; synthetic scene 200 excluded |
| Gamepad nonstandard profiles/remapping | P3/P10 | Standard mapping first; explicit additional profiles |
| Minimum supported devices and internal render scale | P10 | Driven by physical test results |
| Node.js versus ASP.NET Core | P11 | Node/TS initially preferred for code sharing; decision remains open |
| Room player cap and late join/host departure | P11 | Benchmark against mobile performance and original slot behavior |
| Completely platform-ad-free distribution | Before publication if required | No game ad calls; platform startup policy is external |

These are targeted implementation decisions. They do not reopen the agreed
TWGL/TypeScript, no-WASM, MP3-only, PNG, no-KTX, RU/EN, mobile/gamepad,
Yandex SDK, or multiplayer-last requirements.

## 16. Step-by-step repository setup - for the implementation stage

This section answers the setup request without implementing the game now.
Use Windows PowerShell or an ordinary terminal. Prefer Node.js 24 LTS with npm;
the inspected current Vite documentation requires Node 20.19+ or 22.12+. [S16]

1. Install Node.js and Git. Check that node --version, npm --version, and
   git --version work in a newly opened terminal.
2. Create the vanilla TypeScript project:

```sh
npm create vite@latest scp087-web -- --template vanilla-ts
cd scp087-web
npm install
npm install --save-exact twgl.js
```

3. Keep package-lock.json and use npm ci for subsequent clean installs.
   TWGL supplies its own TypeScript declarations; no Babylon/Three package or
   external @types package is needed. Record the exact tool versions in the repo.
4. Keep Vite's index.html as the web entry. When implementation starts, replace
   the demo page with the SDK/bootstrap entry and menu. A future src layout has
   core, platform/yandex, input, render, assets, world, physics, audio, ui, and
   localization modules. This document does not supply their implementation.
5. Copy the prepared public/assets directory into the project. Retain its
   manifest and all compressed variants. Keep reference/source and conversion
   reports outside public. Do not copy the original desktop executable/DLL/Ogg files.
6. Enable strict TypeScript checks and choose an explicit production browser
   build target, rather than assuming Vite's development target matches old phones.
   The working proposal is ES2019 output with DOM APIs selected to our tested floor.
7. Run the development server:

```sh
npm run dev
```

8. Initialize source control after checking .gitignore excludes node_modules,
   dist, Vite caches, temporary verification outputs, and native conversion binaries:

```sh
git init
git add .
git commit -m "Initialize SCP-087-B web port"
```

9. Check a production build and preview separately:

```sh
npm run build
npm run preview
```

10. For phone/controller tests use an HTTPS test origin or a trusted local HTTPS
    setup. A plain LAN HTTP dev page is not a reliable environment for browser
    gamepad/security-sensitive APIs. Test the actual Yandex embed separately.
11. Keep local test-platform mode explicit. Before the first platform build,
    configure the real SDK script location, initialize once, read language/device
    info, and verify Ready/pause/gameplay markers in the Yandex debug panel.
12. The first authored game feature is P1: localized boot and menu. Movement,
    generation, monsters, and all other features follow the phase gates above.

No backend installation or multiplayer package is needed for the initial client
repository. Asset storage/LFS policy can be chosen before the first large media
commit; the prepared directory already contains one copy per logical payload.

## 17. References and provenance

Current official references checked on 14 November 2026. Method availability
and platform behavior are verified again in the implementation/release build.

- [S1] Khronos ETC1 WebGL extension: https://registry.khronos.org/webgl/extensions/WEBGL_compressed_texture_etc1/
- [S2] Khronos ETC/ETC2 WebGL extension: https://registry.khronos.org/webgl/extensions/WEBGL_compressed_texture_etc/
- [S3] Khronos S3TC WebGL extension: https://registry.khronos.org/webgl/extensions/WEBGL_compressed_texture_s3tc/
- [S4] TWGL documentation: https://twgljs.org/docs/
- [S5] Yandex SDK connection: https://yandex.com/dev/games/doc/en/sdk/sdk-about
- [S6] Game Ready and Gameplay APIs: https://yandex.com/dev/games/doc/en/sdk/sdk-game-events
- [S7] SDK events and platform pause/resume: https://yandex.com/dev/games/doc/en/sdk/sdk-events
- [S8] SDK environment and language: https://yandex.com/dev/games/doc/en/sdk/sdk-environment
- [S9] Device info, fullscreen and clipboard: https://yandex.com/dev/games/doc/en/sdk/sdk-params
- [S10] Player, cloud data and storage: https://yandex.com/dev/games/doc/en/sdk/sdk-player
- [S11] Leaderboards: https://yandex.com/dev/games/doc/en/sdk/sdk-leaderboard
- [S12] Rating: https://yandex.com/dev/games/doc/en/sdk/sdk-review
- [S13] Shortcut: https://yandex.com/dev/games/doc/en/sdk/sdk-shortcut
- [S14] Developer game links: https://yandex.com/dev/games/doc/en/sdk/sdk-other-games
- [S15] W3C Gamepad specification: https://www.w3.org/TR/gamepad/
- [S16] Vite setup guide: https://vite.dev/guide/
- [S18] Browser frame scheduling: https://developer.mozilla.org/en-US/docs/Web/API/Window/requestAnimationFrame
- [S19] Phone vibration: https://developer.mozilla.org/en-US/docs/Web/API/Navigator/vibrate
- [S20] Controller vibration: https://developer.mozilla.org/en-US/docs/Web/API/GamepadHapticActuator/playEffect
- [S21] User-supplied mobile detection: dgSDK_Core(5).jslib, IsMobilePlatform, lines 250-265.
- [S17] SDK server time: https://yandex.com/dev/games/doc/en/sdk/sdk-server-time

Source-game files and RU credits remain attributable to their original authors.
The source archives contain no dedicated blanket LICENSE file. Preserve original
game/mod/localization notices and settle exact redistribution notices before a
public release. The offline texture encoder sources retain their own licenses;
they are development tools, not browser decoder dependencies.


## Authoritative Block 12 scope revision — 2026-11-15

The user explicitly superseded earlier no-ad/no-payment requirements. Patch 012 integrates sticky/interstitial/rewarded ads, two permanent products (`disable_ads`, `private_rooms`), rewarded optional section unlocks and `free_multiplayer` session access. Four leaderboard IDs and all console/default flags are specified in `YANDEX_CONSOLE_SETUP.md`; that document is authoritative for SDK integration details. Private-room sales and rewarded multiplayer entry stay disabled while servers are unavailable. Public records are grouped separately from private aggregate diagnostics reserved for the future backend.

Checkpoint persistence follows the actual native INI sector/area entrance choices, reconstructed from chapter/seed/generator/hidden-sector metadata. It is not arbitrary transient runtime serialization, and checkpoint/chapter entrants cannot submit full-run records. Settings persist -1/0/1 language intent; durable writes require explicit SDK acknowledgement. Simultaneous device writes are best effort because SDK storage has no transaction/CAS API.

No gameplay-affecting A/B parameter changes are permitted: only presentation hints/menu variants and operational SDK flags are exposed. No room backend is included, no fake participant/score population is generated, and real console/draft/device checks remain release gates.
