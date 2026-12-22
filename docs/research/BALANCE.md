# Balance: what simulated players say
Research for [TODO "Rebalance the game"](../TODO.md), 2026-12-22, on `main` 2cc84f1. **Every number here is simulated on a computer. Nothing was measured on the console, and
nothing in the game was changed.** The numbers in section C are a proposal; nothing is built before the owner approves it.

## A. One page for the owner

**You were right about the balance, and one part of it is our own fault.**
1. **The first 173 (floors 31 to 35, in every map) cannot be passed at the moment.** When we repaired the bug OB-015 it moved 0.5 units closer to the only way past. It now attacks everybody, looked at or not.
   No run from the start can get below floor 35. In the original it was passable. This one should be repaired soon, whatever you decide about the rest.
2. **About 3 maps in 100 cannot be finished at all**, in the original too: the pit of another room hangs into the big stairs room (floors 52 to 80) and closes the way.
3. **Ending 1:** see below. **`ATTENTION`** (a monster that stands in the only way for ever) is almost impossible even for a perfect player, and **`TRICK3`** can only be survived pressed into the last 0.3 units of a dead end.
4. **`RUN` and `LIGHTS` do not look where you are when they place the monster.** If you run on when the light goes out, `RUN` puts it 0.2 units in front of you on every even floor: instant death, no warning.
5. Some monsters do nothing: `RUN_4` starts too far away, `SUDDEN_ATTACK` has no code that kills, and some monsters outlive their event and then follow you without being able to kill (section B).

**Can ending 1 be won today?** Yes, but only by someone who knows what the game never says. The voice says "Don't look at me!", and looking away is what kills: one tick with the 173 outside the picture
and it runs until it has you. After that, a lift has to be caught in a window of 0.75 seconds that comes once in 40 seconds. Simulated players who know every button: 0 of 64 win if they believe the voice,
20 % if they know the 173 from before, all if they know everything and have good hands. On the PC the picture was narrower, which made it harder still.

**What I propose:** no new assets, no hints, no easy mode; 38 numbers and small rules, all in section C. Monsters appear at a distance you can react to, chase a little slower, and give up when they have lost you.
The second 173, `BEHIND`, `MAZE` and `ELEVATOR` stay (almost) as they are, `RUN_4` gets harder. Ending 1 gets the same 173 rule as the rest of the game and a lift that comes down in 10 seconds instead of 20.

| Worst offenders: of 100 first-time / average / experienced players survive | today → proposal |
|---|---|
| The first 173 | 0 / 0 / 0 → **30 / 77 / 100** |
| `ATTENTION` | 6 / 3 / 12 → **61 / 89 / 92** |
| `TRICK3` | 0 / 0 / 45 → **67 / 56 / 91** |
| `RUN` | 3 / 17 / 83 → **53 / 78 / 100** |
| `GORIGHT` | 0 / 41 / 98 → **45 / 62 / 98** |
| `LIGHTS` | 14 / 39 / 92 → **42 / 81 / 98** |
| `WAIT` | 12 / 48 / 100 → **38 / 73 / 100** |
| `ILLUSIONS_2` | 9 / 12 / 70 → **42 / 44 / 98** |
| Ending 1 (knows the buttons) | 0 / 20 / 100 → **0 / 89 / 100** |

**How it feels before and after.** One attempt at a section, all events on:

| Section | Player | Finish it in one attempt: today | proposal | Floor where half of them are dead: today | proposal |
|---|---|---|---|---|---|
| Upper sector (floors 1-50) | first-time | 0 % | **0 %** | 17 | 19 |
| Upper sector (floors 1-50) | average | 0 % | **17 %** | 18 | 38 |
| Upper sector (floors 1-50) | experienced | 0 % | **92 %** | 33 | more than half finish |
| Lower sector (51-126, without ending 1) | first-time | 0 % | **0 %** | 57 | 60 |
| Lower sector (51-126, without ending 1) | average | 4 % | **10 %** | 61 | 66 |
| Lower sector (51-126, without ending 1) | experienced | 50 % | **71 %** | more than half finish | more than half finish |
| Second area (140-162, without ending 2) | first-time | 0 % | **0 %** | 146 | 149 |
| Second area (140-162, without ending 2) | average | 0 % | **12 %** | 149 | 153 |
| Second area (140-162, without ending 2) | experienced | 27 % | **88 %** | 153 | more than half finish |

![How deep a run gets](balance/runs.svg)

The game stays hard: a newcomer still dies nearly every time, but learns something from each death. The same simulated newcomer, trying again and remembering what killed them:

| Section | Today | Proposal |
|---|---|---|
| Upper sector (floors 1-50) | never (the first 173); with the original's numbers: 23 tries (half of the players); 19 of 24 finish within 40 | 11 tries (half of the players); 24 of 24 finish within 40 |
| Lower sector (51-126, without ending 1) | 18 tries (half of the players); 17 of 24 finish within 40 | 12 tries (half of the players); 24 of 24 finish within 40 |
| Second area (140-162, without ending 2) | more than 40 tries for more than half; 0 of 24 finish within 40 | 8 tries (half of the players); 24 of 24 finish within 40 |

**Please check on the Vita, by hand** (the simulator can be wrong; debug menu, *force event*):
1. `173`: look at it the whole time and try to walk past. I expect it to kill you every time.
2. The closed stairs: section *lower*, seed *87087*, restart, jump to floor 52, force the set piece `BIGSTAIRSROOM`. I expect that the first stairs up cannot be climbed.
3. `ATTENTION`: can you get past at all? `TRICK3`: do you survive only at the very end of the dead end?
4. `LIGHTS` and `RUN`: keep walking when the light goes out. Does it appear on top of you?
5. Ending 1: does the 173 come as soon as it leaves the edge of the picture, and never stop again? Is the lift as hard to catch as described?
6. `RUN_4` and `SUDDEN_ATTACK`: did either of them ever kill you?

## B. Every encounter today
Share of players who survive the encounter alone, with the 95 % range in brackets (64 first-time, average and experienced players, 24 near-perfect ones, each on another map). "Not finished in 2 minutes" counts as not survived. "Maps" is how many
maps have it (4,000 maps counted). Times: 60 ticks = 1 second. You walk 0.020 units per tick and sprint 0.034 for about 6 seconds; a hallway is 1 unit wide and 7 long, a monster kills at 0.7 to 0.8.

| Encounter | Maps, floors | How it works today (original numbers, `game.bb` lines) | First-time | Average | Experienced | Near-perfect | Warning to death | Verdict and cause |
|---|---|---|---|---|---|---|---|---|
| `LIGHTS` | 100 %, 14-19 | The lights go out; 100 ticks (1.7 s) later a mental stands at the exit corner of the hall (`EndX`) and hunts at 0.013; gone after 500 ticks (4530-4538, 3094-3118) | 14 % (8-25) | 39 % (28-51) | 92 % (83-97) | 100 % (86-100) | 2.7 s | **unfair**. It does not look where you are: it appears 2.5 units in front of you if you keep walking, 1.1 units if you run |
| `TRICK1` | 25 %, 20-23 | Side passage with a drop at the end; a 173 appears 3 units behind you at 0.01 and never leaves (4878-4901) | 55 % (43-66) | 58 % (46-69) | 100 % (94-100) | 100 % (86-100) | 1.4 s | **harsh**. The passage is a trap you cannot leave: the 173 never goes away |
| `TRICK2` | 24 %, 20-23 | The same, mirrored (4902-4925) | 80 % (68-88) | 73 % (62-83) | 100 % (94-100) | 100 % (86-100) | 1.4 s | **harsh**. As `TRICK1` |
| `RUN` | 53 %, 25-90 | Lights out; after 100 ticks a mental at the exit corner runs at you at 0.035 (your sprint is 0.034); gone after 450 ticks (4565-4573, 3131-3179) | 3 % (1-11) | 17 % (10-28) | 83 % (72-90) | 100 % (86-100) | 2.5 s | **unfair**. It appears 1.5 units in front of you if you keep walking on an even floor and 0.2 units (instant death) if you run; it is also faster than your sprint |
| `RUN_2` | 52 %, 25-90 | The same from the corner you came from: it runs the round of the hall behind you at 0.035 (4583-4591, 3231-3286) | 20 % (12-32) | 45 % (34-57) | 100 % (94-100) | 100 % (86-100) | 6.7 s | **harsh**. Faster than your sprint; only a head start saves you |
| `RUN_3` | 54 %, 25-90 | The same, starting 3.2 units to the side, 0.8 lower (4592-4600, 3287-3342) | 30 % (20-42) | 41 % (29-53) | 83 % (72-90) | 100 % (86-100) | 3.2 s | **harsh**. As `RUN_2` |
| `RUN_4` | 52 %, 25-90 | The same from 6 units up the stairs behind you (4574-4582, 3180-3230) | 98 % (92-100) | 98 % (92-100) | 100 % (94-100) | 100 % (86-100) | 7.2 s | **toothless**. Starts so far behind that it never arrives |
| `173` | 100 %, 31-35 | A 173 beside the only way. Seen: stands. Unseen: 0.05. Closer than 2.3: 0.1, seen or not. Kills at 0.8 (4601-4611, 3343-3389) | 0 % (0-6) | 0 % (0-6) | 0 % (0-6) | 0 % (0-14) | 4.1 s | **impossible**. See "The first 173" |
| `WAIT` | 99 %, 37-42 | A mental behind a stone slab beside the way; within 2.0 the slab drops, 70 ticks later it hunts at 0.022 and never gives up (5003-5029, 3519-3563) | 12 % (6-23) | 48 % (37-60) | 100 % (94-100) | 100 % (86-100) | 13.5 s | **unfair**. Faster than walking, never gives up, 1.2 s of warning after the slab drops |
| `BEHIND` | 49 %, 46-52 | A voice, a 173 behind you; if you look at it, it charges at 0.3 (18 units/s); gone after 600 ticks (5030-5060) | 52 % (40-63) | 83 % (72-90) | 98 % (92-100) | 100 % (86-100) | 1.7 s | **fine**. A clear rule (do not turn round), learned once |
| `MENTAL_TRAP` | 38 %, 40-90 | A mental waits round a corner of a ring-shaped floor; it wakes when you see it, hunts at 0.02 (your walking speed), never gives up (3046-3093) | 28 % (19-40) | 44 % (32-56) | 89 % (79-95) | 75 % (55-88) | 1.0 s | **harsh**. Good idea (lure it round the ring), but you meet it at arm's length without a warning |
| `TRANSITION` | 100 %, 50 | Roar, 5 s of shaking, then a mental at 0.02 until you press the button on the altar at the end of a side room (3590-3673) | 34 % (24-47) | 39 % (28-51) | 88 % (77-94) | 96 % (80-99) | 12.1 s | **harsh**. The 5 s head start disappears as soon as it is out of sight; nothing tells you about the altar |
| `BIGSTAIRSROOM` | 100 %, 52-80 | A stone button opens the way and calls a mental at 0.013 for 500 ticks (3451-3500) | 30 % (20-42) | 52 % (40-63) | 91 % (81-96) | 100 % (86-100) | 5.8 s | **fine**. Slow hunter; sealed in 3 % of the maps, see below |
| `173_2` | 84 %, 52-90 | A 173 in the middle of the way, a wall that opens with a stone button 2.4 units behind it. Unseen: 0.05. Closer than 1.9: 0.1 (4612-4672, 3390-3435) | 11 % (5-21) | 25 % (16-37) | 100 % (94-100) | 100 % (86-100) | 3.2 s | **harsh**. The rule is known by then, but the button is behind it |
| `MAZE` | 82 %, 52-90 | A mental starts at the far corner of the maze and walks straight towards you at 0.02, walls or not; it is gone when you reach the corner where it started (5193-5229) | 41 % (29-53) | 33 % (23-45) | 100 % (94-100) | 100 % (86-100) | 20.3 s | **harsh**. Only those who know the way are out before it arrives; about a quarter of the average players are still lost after 2 minutes |
| `ELEVATOR` | 74 %, 52-90 | An alcove shuts, dark; a mental opens it after 400 ticks, 1.2 units from the back wall, at 0.01 for 70 ticks (5230-5301) | 44 % (32-56) | 78 % (67-86) | 92 % (83-97) | 100 % (86-100) | 4.4 s | **fine**. Close: you have to press yourself to the back wall. Everybody who waits there lives |
| `ATTENTION` | 24 %, 52-90 | A mental at 0.013 between you and the stairs down; follows the last place it saw you, never gives up; no loop to lure it round (3002-3045) | 6 % (2-15) | 3 % (1-11) | 12 % (6-23) | 17 % (7-36) | 28.9 s | **almost impossible**. It blocks the only way for ever; hardly any play gets past |
| `GORIGHT` | 40 %, 52-90 | Voices say "don't go left", "go right". Going right (the only way on) puts a 173 (0.015) in front and a mental (0.015) behind, for ever. Waiting 40 s at the LEFT end makes both leave (4673-4733) | 0 % (0-6) | 41 % (29-53) | 98 % (92-100) | 100 % (86-100) | 9.8 s | **unfair**. Doing what the voice says kills; the way out (wait 40 s at the end of the "wrong" side) cannot be guessed |
| `ENDING` | 100 %, 127 | See section "Ending 1" (3824-4080) | 0 % (0-6) | 20 % (12-32) | 100 % (94-100) | 100 % (86-100) | - | **unfair**. See "Ending 1" |
| `HALLWAYTRAP` | 100 %, 142-146 | Two cloth figures, one at each end of the hall, close in at 0.012 for 200 ticks (5302-5335) | 20 % (12-32) | 48 % (37-60) | 86 % (75-92) | 100 % (86-100) | 2.5 s | **harsh**. At the end the only safe spot is 0.7 units wide, in the exact middle of the hall |
| `ILLUSIONS` | 75 %, 149-161 | Four cloth figures walk a pillar grid at 0.0166 and turn at random every 2 s; the way out is on the far side (3674-3748) | 27 % (17-38) | 23 % (15-35) | 70 % (58-80) | 96 % (80-99) | 12.6 s | **harsh**. Fast figures that turn at random in passages 1 unit wide |
| `ILLUSIONS_2` | 75 %, 149-161 | The same in another grid (3749-3822) | 9 % (4-19) | 12 % (6-23) | 70 % (58-80) | 88 % (69-96) | 16.0 s | **harsh**. As `ILLUSIONS` |
| `TRICK3` | 100 %, 153-155 | A closed way; the switch is a dead end; a cloth figure appears behind you at 0.01 for 200 ticks (4926-4966) | 0 % (0-6) | 0 % (0-6) | 45 % (34-57) | 96 % (80-99) | 1.1 s | **unfair**. Survivable only in the last 0.3 units of the dead end |
| `ENDING_2` | 100 %, 163 | Two buttons on the far side of a foggy hall, then a door; four cloth figures cross the hall at 0.013 and turn at random (1 in 50 per tick) (4082-4203) | 39 % (28-51) | 39 % (28-51) | 30 % (20-42) | 62 % (43-79) | - | **luck**. Even the near-perfect player loses 4 of 10 |

Without any danger (nobody died in 216 tries each): `LOCK`, `LIGHT`, `FLASH`, `STEPS`, `BREATH`, `CELL`, `CELL_2`, `SPIDER`, `UNKNOWN`, `BLUR`, `CORNER_TRAP`, `CHARGE173`, `ROAR`, `BROKENROOM`, `TURNAROUND`, `RANDOM_SOUND`, `ELEVATOR_START` and `SUDDEN_ATTACK`.
(`CELL` can kill, by a 1-in-300 dice per tick, but only somebody who has stood on that floor for more than 50 seconds. In `BLUR` a third of the first-time and average players were still looking for the way over the ledges after 2 minutes.) `TRAP` is never placed by the map generator.

### The first 173 (`ACT_173`)
The 173 stands at `StartX ∓ 1.8`. In the original `StartX` was 8 by accident (an integer), so it stood at x 6.2. Since the OB-015 repair `StartX` is 7.5 and it stands at 5.7. The widest way past it is now **1.97 units** (it was 2.35), and
at 2.3 units it attacks at 0.1 whether you look or not (3361-3362). Checked three ways: by geometry (every way past), with the near-perfect player (0 of 24; with the old place 16 of 16), and with ordinary players (0 of 192).
`ACT_173_2` is not affected (2.26 and 2.31 units against 1.9).

### The closed stairs (`ACT_BIGSTAIRSROOM`)
Every map has this room once, on an even floor from 52 to 80. If the room two floors above is `map12`, the bottom of its pit, 4 units deep, lies in the raised corridor of the big stairs, and the player's head meets it at the top of the first stairs.
123 of 4,000 maps that start in the upper sector and 113 of 4,000 that start in the lower one have it (3.1 and 2.8 %). All 40 maps that were walked completely (about 4,500 floors) have no other closed floor.

### Ending 1, step by step (`game.bb:3824-4080`)
The hall is 14 x 14 units, one floor below the entrance; the player needs all five buttons.

| Step | What has to be done | Timer | What can go wrong |
|---|---|---|---|
| 1 | Cross to the east room, press button 1 | none (`FloorTimer` 201) | nothing |
| 2 | One second later the music starts, a mental (0.008, slow, never gives up) appears in the east room and a 173 at (0.5, 9.5), in the middle of the hall | 260 → 300 | |
| 3 | Walk round the 173 to the west side, climb, press button 2 | none | **the rule of the 173 (below)** |
| 4 | Button 3 on the pillar, then the first platform to the north-west ledge, button 4 | none | the same rule |
| 5 | The lift at (7.5, 15.5) goes down for 1200 ticks and up for 1200 | 600 → 3000 | its top is within a step of the floor for **about 44 ticks (0.75 s) per 40 s**; miss it and button 4 has to be pressed again |
| 6 | Ride up, press button 5 | before 3500 | nothing |

**The rule of the 173 there** (lines 4063-4078): on every tick from step 2 on, if the player is on the hall floor west of x = 8 and the 173 is **not in view**, or if it is closer than 3.0 units, its speed becomes 0.1
(6 units per second: five times walking speed, three times sprinting). **Nothing ever sets it back to 0.** One look away, for one tick, and it runs until it has the player. In `ACT_173` and `ACT_173_2` the 173
stops again when it is seen; here it does not. And the voice that plays the whole time says "Don't look at me!" ([VOICE_LINES.md](../VOICE_LINES.md); the reverb copy used here was matched by its waveform).

**Why it could never be finished:**
1. The rule is the opposite of what the voice says and stricter than what the two earlier 173s taught.
2. A mistake cannot be repaired and kills about 2.5 seconds later (simulated median 149 ticks after it appears, for a player who does not know the rule).
3. Even a player who does everything right has 0.75 seconds to step on the lift, once per 40 seconds, with the mental walking towards the lift. Waiting on the button-4 ledge until the lift is nearly down is the only calm way; nothing in the game suggests it.
4. On the PC it was harder still: the game tested a 4:3 view (90 degrees). The 173 had to stay within about 38 degrees of the middle of the picture; since OB-012 (D-182) it is about 47.


### Ending 2 (`game.bb:4082-4203`)
Two buttons on the balconies at the far side, then the door. The four figures do not hunt; they turn at random. Death is contact at 0.8 units in a hall 8.6 x 6 units, mostly at the foot of the ramps and stairs. It is mainly luck: players win 39 / 39 / 30 of 100, the near-perfect one
62. Making the figures slower hardly helps (0.009: 40 / 40 / 33); the contact distance does (0.6: near-perfect 29 of 32 instead of 19). A win takes about 40 seconds. My players may be clumsier here than a person, see section E.

### Did our repairs make something harder?
Same maps, same players, once with the numbers of the original (`orig=1`) and once with today's:

| Encounter | Original | Today | What did it |
|---|---|---|---|
| `173` | 16 / 55 / 100 | 0 / 0 / 0 | OB-015 (0.5 closer) |
| `TRICK1` | 69 / 84 / 100 | 55 / 58 / 100 | OB-022 (the trap now really goes off) |
| `TRICK2` | 86 / 88 / 100 | 80 / 73 / 100 | OB-022 |
| `173_2` | 2 / 3 / 100 | 11 / 25 / 100 | OB-012 (wider view) |
| `RUN_3` | 14 / 22 / 77 | 30 / 41 / 83 | OB-015 (it starts elsewhere) |
| `ENDING` | 0 / 14 / 34 | 0 / 20 / 100 | OB-012 (wider view) |
| `MENTAL_TRAP` | 33 / 58 / 89 | 28 / 44 / 89 | within chance |
| `TRANSITION` | 39 / 55 / 94 | 34 / 39 / 88 | within chance |

Everything else stayed within the margin of chance. The wider 16:9 view (OB-012) made the second 173 and above all ending 1 **easier**: experienced players won 34 of 100 with the original's narrow view and win 100 of 100 now.

### Other findings
- **Luck or skill?** `RUN`, `RUN_2`, `RUN_3`, `WAIT`, `MENTAL_TRAP`, `MAZE`, `GORIGHT`, `173_2`: skill and knowledge (0 to 45 % rise to 83 to 100 %). `ILLUSIONS`, `ILLUSIONS_2` and ending 2: a good part luck. `ATTENTION`, `173`: neither helps.
- **Is there any play that survives?** 12 different tries of the near-perfect player on each of 24 maps, today's numbers: `173` none at all (0 of 24 maps), `ATTENTION` in 16 of 24, `TRICK3` in all 24. All other encounters are passed at the first try in 88 to 100 % of the maps, except `MENTAL_TRAP` and ending 2 (section E).
- **Stamina hardly matters.** First-time players survive 17 / 20 / 20 % of the encounters when they arrive with low / middle / full stamina, average ones 35 / 38 / 38 %, experienced ones 90 / 85 / 90 %.
- **Boredom.** Floors 1 to 13 have nothing dangerous. A map has 6.7 dangerous events in the upper sector and 5.9 in the lower one; between two of them lie 6 floors in the middle, 15 or less in nine of ten cases, 32 at most. The longest calm stretch of a run is about 2.5 minutes (table in section C).
- **Monsters that cannot kill.** The kill test belongs to the event, not to the monster. `TRICK1`, `TRICK2`, `BLUR`, `CELL`, `CELL_2` and `GORIGHT` (once you went right) never remove theirs, and all events share one `CurrEnemy`: when a second event places its monster while the
  first is still running, the first one is forgotten and follows you for good, sometimes standing right on you, and nothing happens. Rare: such a monster was near for 10 seconds or more in 0 of 48 runs of experienced players in the upper sector and in 2 of 48 runs of experienced players in the lower sector.
- **Kills through walls.** The kill test only measures distance. In `ELEVATOR` the mental runs against the closed wall and kills somebody who stands right behind it.
- **Frame rate.** The 30 fps mode moves the world on every second tick only. Ten dangerous encounters with today's numbers, 60 → 30 fps: average 32 → 32 %, experienced 76 → 78 % (no single encounter differs by 14 points or more). With the proposal: average 69 → 70 %, experienced 98 → 98 % (no single encounter differs by 14 points or more).
- **Neighbours.** The same ten encounters with the proposal, alone → with the events of the neighbouring floors switched on: average 69 → 65 %, experienced 98 → 97 % (largest differences: `TRICK3` average 56 → 39).

## C. Proposed numbers
**Aim.** A death must be something you can understand and avoid next time, and no monster may be unbeatable or appear without a chance to react. Per encounter: about a third to a half of the first-time players get past,
a good half to nine tenths of the average ones, 90 % or more of the experienced ones, but nobody is safe over a whole section. Only events that miss this are changed, by the smallest change that worked. Map generation and the random numbers of a map stay as they are.

Targets for one attempt at a whole section, set before the first trial of a fix, and what the proposal reaches:

| Section | First-time: target | reached | Average: target | reached | Experienced: target | reached |
|---|---|---|---|---|---|---|
| Upper sector (floors 1-50) | 5-10 % | 0 % | 25-35 % | 17 % | 65-80 % | 92 % |
| Lower sector (51-126, without ending 1) | 2-5 % | 0 % | 12-20 % | 10 % | 50-65 % | 71 % |
| Second area (140-162, without ending 2) | 10-15 % | 0 % | 30-40 % | 12 % | 60-75 % | 88 % |

| Encounter | What (`game.bb` line) | Original and today | Proposal | Why | Survive: first-time / average / experienced, % |
|---|---|---|---|---|---|
| `173` | distance from the wall (`StartX ∓ …`, 4604/4606) | 1.8 (the 173 at x 5.7 / 2.3) | 1.3 (x 6.2 / 1.8, the original's place) | Undo our own mistake: the original's 1.8 was counted from 8, not 7.5 | 0 / 0 / 0 → **30 / 77 / 100** |
| `173` | rush distance (3361) | 2.3 | 1.9, as the second 173 has | The way past is 2.35 wide; 2.3 leaves 5 hundredths of a unit | see above |
| `LIGHTS` | where it appears (3106) | always at `EndX` | at the other end of the hall if you are closer than 3.6 units to `EndX` | A scare you can react to | 14 / 39 / 92 → **42 / 81 / 98** |
| `RUN` | where it appears (3158); speed (3158) | always at `EndX`; 0.035 | as `LIGHTS`; 0.028 (your sprint: 0.034) | Sprinting now helps; walking (0.02) still kills | 3 / 17 / 83 → **53 / 78 / 100** |
| `RUN_2` | speed (3263) | 0.035 | 0.031 | A small lead is worth something | 20 / 45 / 100 → **30 / 67 / 100** |
| `RUN_3` | speed (3319) | 0.035 | 0.028 | It starts nearest of the four | 30 / 41 / 83 → **66 / 58 / 97** |
| `RUN_4` | start (3207); speed | 6 units up the stairs; 0.035 | 4 units; 0.040 | The only one made **harder**: today it never arrives | 98 / 98 / 100 → **84 / 91 / 100** |
| `TRICK1`, `TRICK2` | place (4882, 4906); how long it stays | 2.0 from the hall line (3 behind you); for ever | 1.0 (4 behind you); 160 ticks (2.7 s) | A trap with a way out: stand still at the edge and it goes | `TRICK1` 55 / 58 / 100 → **78 / 84 / 100**<br>`TRICK2` 80 / 73 / 100 → **86 / 88 / 100** |
| `WAIT` | ticks before it moves (5027); speed (5028); gives up | 70; 0.022; never | 130; 0.018; after 90 ticks at a place where it lost you | You hear the slab and have 2 s; hiding works | 12 / 48 / 100 → **38 / 73 / 100** |
| `MENTAL_TRAP` | stares before it moves; speed (3076); gives up | no; 0.02; never | 40 ticks (0.7 s); 0.018; after 120 ticks at a place where it lost you | The stare is the missing warning | 28 / 44 / 89 → **48 / 75 / 97** |
| `TRANSITION` | head start (3608); speed (3614); gives up | up to 300 ticks, but ends when you leave its sight; 0.02; never | always 300 ticks; 0.018; after 90 ticks at a place where it lost you (then as if you had pressed the button) | The roar means "run now"; hiding is a second way out | 34 / 39 / 88 → **62 / 53 / 100** |
| `BIGSTAIRSROOM` | hunts for (3493) | 500 ticks (8 s) | 380 ticks (6 s) | Small help; the monster is fine | 30 / 52 / 91 → **44 / 61 / 100** |
| `173_2` | rush distance (3407) | 1.9 | 1.5 | Room to reach the button behind it | 11 / 25 / 100 → **12 / 30 / 100** |
| `ATTENTION` | gives up | never | 1650 ticks (27.5 s) after you enter the floor | Then the way is free: hold out half a minute | 6 / 3 / 12 → **61 / 89 / 92** |
| `GORIGHT` | the pair stays (4688); speed (4683, 4685) | for ever; 0.015 | 300 ticks (5 s); 0.011 | Going right becomes a fright you can live through; waiting at the left still works | 0 / 41 / 98 → **45 / 62 / 98** |
| `HALLWAYTRAP` | speed (5307, 5309); how long (5324) | 0.012; 200 ticks | 0.010; 170 ticks | The safe middle grows from 0.7 to 2.1 units | 20 / 48 / 86 → **62 / 77 / 95** |
| `ILLUSIONS`, `ILLUSIONS_2` | speed (3682); contact distance (3726) | 0.0166; 0.8 | 0.010; 0.6 | You can see one coming and wait | `ILLUSIONS` 27 / 23 / 70 → **56 / 56 / 100**<br>`ILLUSIONS_2` 9 / 12 / 70 → **42 / 44 / 98** |
| `TRICK3` | place (4937, 4944); how long | z 2.0 (1.8 behind you); 200 ticks | z 1.0 (2.8 behind you); 100 ticks | You turn round and it is not yet on you | 0 / 0 / 45 → **67 / 56 / 91** |
| `ENDING` | the 173: unseen speed (4073, 4076); seen again; rush distance (4072) | 0.1; keeps running; 3.0 | 0.05; stops; 2.3 | The rule of the two earlier 173s | 0 / 20 / 100 → **0 / 89 / 100** |
| `ENDING` | the lift (3964-3966); at the bottom | 20 s down; leaves at once | 10 s down; waits up to 0.5 s for you | The real killer: 20 s of waiting with the mental on its way | see above |
| `ENDING_2` | speed (4091); contact distance (4194) | 0.013; 0.8 | 0.010; 0.6 | Less luck: the near-perfect player goes from 6 of 10 to 9 of 10 | 39 / 39 / 30 → **61 / 61 / 56** |

![Survival per encounter](balance/encounters.svg)

**Does it take the tension out?** For first-time and average players no; they are in danger longer, because they live longer. For experienced players a little: they have fewer close calls. In the changed encounters: first-time: 5.5 s → 6.4 s under threat, 0.97 → 0.84 close calls per encounter; average: 9.0 s → 9.8 s under threat, 0.92 → 0.75 close calls per encounter; experienced: 5.0 s → 3.4 s under threat, 0.47 → 0.17 close calls per encounter. Over whole runs:

| Section | Player | Under threat: today | proposal | Close calls per run (closer than 1.35 units): today | proposal | Longest calm stretch (median): today | proposal |
|---|---|---|---|---|---|---|---|
| Upper sector | average | 1.1 % of the time | 3.6 % of the time | 1.2 | 1.5 | 179 s | 224 s |
| Upper sector | experienced | 2.5 % of the time | 2.4 % of the time | 1.3 | 0.8 | 160 s | 178 s |
| Lower sector | average | 6.6 % of the time | 4.4 % of the time | 2.4 | 2.1 | 167 s | 238 s |
| Lower sector | experienced | 6.0 % of the time | 4.9 % of the time | 2.6 | 2.8 | 181 s | 211 s |
| Second area | average | 19.6 % of the time | 27.8 % of the time | 2.6 | 4.7 | 60 s | 73 s |
| Second area | experienced | 9.7 % of the time | 9.5 % of the time | 2.7 | 1.7 | 64 s | 73 s |

**Where the aim is missed:** `173_2` (many players do not find the button within 2 minutes while they keep the 173 in view), `MAZE` for average players (they are lost, and a slower monster hardly helps, so it is not changed), and the first 173, which teaches first-time players its rule by killing them once. Over a whole section the players lie further apart than I aimed for: first-time and average players stay below the target, experienced ones above it. That gap is knowledge, not reaction: my experienced player knows the way and 95 % of the events, and no number can change that. How fast a newcomer closes it is in the second table of section A.

### Everything that was tried
Same maps and players (the first 48 of each group). The `today` figures are those of all 64.

| Encounter | Tried (names of `sim/tunables.py`) and result, first-time / average / experienced % |
|---|---|
| `LIGHTS` (today 14 / 39 / 92) | `lights_fair=3` 29 / 73 / 98; `lights_fair=3 lights_v=0.015` 33 / 77 / 98; `lights_v=0.010` 10 / 29 / 92; `lights_fair=3.6` 42 / 81 / 98; `lights_fair=3.6 lights_life=350` 47 / 81 / 98; `lights_fair=3 lights_at=130` 36 / 62 / 95; `lights_fair=3 lights_life=350` 33 / 73 / 98; `lights_fair=3 lights_life=400` 33 / 73 / 98 |
| `TRICK1` (today 55 / 58 / 100) | `trick_life=200` 62 / 62 / 100; `trick_life=240` 62 / 62 / 100; `trick_z=0.5 trick_life=160` 81 / 94 / 100; `trick_z=1.0 trick_life=160` 78 / 84 / 100; `trick_z=1.0 trick_life=160 trick_v=0.008` 73 / 88 / 100; `trick_z=1.0 trick_life=200` 73 / 84 / 100 |
| `TRICK2` (today 80 / 73 / 100) | `trick_life=200` 83 / 77 / 100; `trick_life=240` 83 / 77 / 100; `trick_z=0.5 trick_life=160` 91 / 92 / 100; `trick_z=1.0 trick_life=160` 86 / 88 / 100; `trick_z=1.0 trick_life=200` 86 / 88 / 100 |
| `RUN` (today 3 / 17 / 83) | `run_fair=3` 23 / 44 / 88; `run_fair=3 run_v=0.028` 35 / 62 / 100; `run_fair=3 run_v=0.030` 31 / 60 / 98; `run_v=0.030` 4 / 33 / 96; `run_fair=3 run_v=0.029` 27 / 62 / 100; `run_fair=3.6 run_v=0.028` 53 / 78 / 100; `run_fair=3 run_v=0.030 run_at=130` 53 / 62 / 95; `run_fair=3 run_v=0.028 run_at=130` 56 / 72 / 94 |
| `RUN_2` (today 20 / 45 / 100) | `run_2_v=0.028` 94 / 98 / 100; `run_2_v=0.030` 83 / 94 / 100; `run_2_v=0.032` 29 / 54 / 100; `run_2_v=0.033` 27 / 56 / 100; `run_2_v=0.031` 31 / 65 / 100 |
| `RUN_3` (today 30 / 41 / 83) | `run_3_at=130` 69 / 50 / 90; `run_3_v=0.028` 69 / 58 / 96; `run_3_v=0.030` 42 / 52 / 96 |
| `RUN_4` (today 98 / 98 / 100) | `run_4_at=70` 94 / 98 / 100; `run_4_at=70 run_4_v=0.040` 90 / 96 / 100; `run_4_v=0.040` 81 / 98 / 100; `run_4_v=0.045` 79 / 94 / 100; `run_4_z=3` 92 / 98 / 100; `run_4_z=4` 92 / 98 / 100; `run_4_z=4 run_4_v=0.04` 79 / 90 / 100 |
| `173` (today 0 / 0 / 0) | `a173_off=1.3 a173_rush=1.9` 33 / 73 / 100; `a173_off=1.3 a173_rush=1.9 a173_slow=0.03` 35 / 75 / 100; `a173_off=1.3 a173_rush=2.1 a173_slow=0.04` 33 / 71 / 100 |
| `WAIT` (today 12 / 48 / 100) | `wait_lose=120` 15 / 56 / 100; `wait_v=0.016` 21 / 60 / 100; `wait_v=0.018` 15 / 62 / 100; `wait_v=0.018 wait_lose=90` 23 / 75 / 100; `wait_v=0.020` 19 / 56 / 100; `wait_at=100 wait_v=0.019 wait_lose=60` 19 / 65 / 100; `wait_at=130` 23 / 46 / 100; `wait_at=130 wait_v=0.018 wait_lose=90` 40 / 69 / 100; `wait_at=130 wait_v=0.020` 19 / 54 / 100 |
| `BEHIND` (today 52 / 83 / 98) | `behind_v=0.06` 52 / 85 / 98; `behind_v=0.12` 52 / 83 / 98 |
| `MENTAL_TRAP` (today 28 / 44 / 89) | `mtrap_lose=120` 35 / 62 / 90; `mtrap_v=0.016` 35 / 60 / 90; `mtrap_v=0.018` 27 / 54 / 92; `mtrap_stare=40` 29 / 44 / 100; `mtrap_stare=40 mtrap_v=0.018` 44 / 48 / 98; `mtrap_stare=40 mtrap_v=0.018 mtrap_lose=120` 44 / 75 / 98; `mtrap_stare=60` 42 / 54 / 100 |
| `TRANSITION` (today 34 / 39 / 88) | `trans_v=0.016` 40 / 48 / 94; `trans_v=0.018` 48 / 40 / 98; `trans_min=200 trans_v=0.018` 46 / 38 / 100; `trans_min=300` 54 / 46 / 90; `trans_min=300 trans_v=0.016` 52 / 46 / 96; `trans_min=300 trans_v=0.018` 48 / 48 / 100; `trans_min=300 trans_v=0.018 trans_lose=40` 64 / 53 / 100; `trans_min=300 trans_v=0.016 trans_lose=40` 59 / 61 / 98; `trans_min=300 trans_v=0.018 trans_lose=90` 62 / 53 / 100 |
| `BIGSTAIRSROOM` (today 30 / 52 / 91) | `big_v=0.015` 21 / 44 / 73; `big_life=320` 50 / 65 / 100; `big_life=380` 44 / 62 / 100 |
| `173_2` (today 11 / 25 / 100) | `b173_rush=1.5` 10 / 33 / 100; `b173_rush=1.5 b173_slow=0.03` 12 / 38 / 100; `b173_rush=1.7 b173_slow=0.03` 12 / 35 / 100 |
| `MAZE` (today 41 / 33 / 100) | `maze_v=0.016` 40 / 33 / 98; `maze_v=0.018` 31 / 40 / 100; `maze_v=0.014` 38 / 33 / 100; `maze_v=0.016` 40 / 35 / 98 |
| `ELEVATOR` (today 44 / 78 / 92) | `elev_end=450` 40 / 81 / 94; `elev_end=440` 40 / 81 / 94 |
| `ATTENTION` (today 6 / 3 / 12) | `att_life=1200` 88 / 100 / 100; `att_life=900` 96 / 100 / 100; `att_lose=120` 23 / 23 / 21; `att_life=1500` 75 / 98 / 94; `att_life=1800` 54 / 85 / 85; `att_life=2400` 35 / 56 / 67; `att_life=600` 96 / 100 / 100; `att_lose=300` 15 / 10 / 12; `att_lose=60` 29 / 25 / 23; `att_lose=60 att_v=0.011` 42 / 33 / 44; `att_life=1650` 65 / 92 / 92 |
| `GORIGHT` (today 0 / 41 / 98) | `gr_life=300 gr_v=0.013` 19 / 71 / 98; `gr_life=400` 25 / 60 / 98; `gr_life=250` 38 / 60 / 98; `gr_life=250 gr_v=0.010` 60 / 73 / 98; `gr_life=450 gr_v=0.013` 15 / 67 / 98; `gr_life=600 gr_v=0.012` 21 / 65 / 98; `gr_life=300 gr_v=0.011` 44 / 69 / 98 |
| `ENDING` (today 0 / 20 / 100) | `e1_hold=600` 0 / 10 / 100; `e1_mental=0.006` 0 / 52 / 100; `e1_rush=2.5` 0 / 19 / 100; `e1_watch=1` 0 / 17 / 100; `e1_watch=1 e1_hold=600` 0 / 10 / 100; `e1_watch=1 e1_hold=600 e1_rush=2.5` 0 / 10 / 100; `e1_watch=1 e1_red=0.03 e1_hold=600 e1_rush=2.0` 0 / 10 / 100; `e1_watch=1 e1_red=0.05` 0 / 19 / 100; `e1_watch=1 e1_red=0.05 e1_hold=600` 0 / 10 / 100; `e1_watch=1 e1_red=0.05 e1_hold=600 e1_rush=2.0` 0 / 10 / 100 |
| `HALLWAYTRAP` (today 20 / 48 / 86) | `hall_life=160` 46 / 73 / 100; `hall_v=0.010` 46 / 67 / 92; `hall_v=0.008 hall_life=160` 60 / 85 / 98; `hall_v=0.010 hall_life=160` 65 / 81 / 96; `hall_v=0.010 hall_life=170` 62 / 77 / 95 |
| `ILLUSIONS` (today 27 / 23 / 70) | `ill_v=0.012` 15 / 42 / 85; `ill_v=0.014` 25 / 27 / 88; `ill_v=0.010` 31 / 40 / 96; `ill_v=0.010 ill_kill=0.6` 52 / 54 / 100; `ill_v=0.010 ill_kill=0.7` 44 / 44 / 100; `ill_v=0.012 ill_kill=0.7` 25 / 46 / 92 |
| `ILLUSIONS_2` (today 9 / 12 / 70) | `ill_v=0.012` 31 / 27 / 85; `ill_v=0.014` 15 / 21 / 81; `ill_v=0.010` 15 / 35 / 94; `ill_v=0.010 ill_kill=0.6` 44 / 46 / 98; `ill_v=0.010 ill_kill=0.7` 29 / 40 / 98; `ill_v=0.012 ill_kill=0.7` 40 / 33 / 94 |
| `TRICK3` (today 0 / 0 / 45) | `t3_life=160` 0 / 0 / 46; `t3_life=170 t3_z=1.6` 2 / 10 / 79; `t3_v=0.008` 0 / 2 / 67; `t3_life=100` 2 / 19 / 85; `t3_life=130` 0 / 4 / 65; `t3_life=130 t3_z=1.6` 2 / 23 / 81; `t3_life=130 t3_z=1.3` 15 / 38 / 83; `t3_life=150 t3_z=1.3` 8 / 35 / 81; `t3_z=1.3 t3_life=90` 62 / 53 / 91; `t3_z=1.0 t3_life=110` 44 / 55 / 91; `t3_z=1.0 t3_life=90` 80 / 73 / 91 |
| `ENDING_2` (today 39 / 39 / 30) | `e2_v=0.009` 40 / 40 / 33; `e2_v=0.007` 44 / 44 / 42 |

Ending 1 was tuned separately, average hands, 20 to 24 maps each:

| Change | Wins of a careful player who knows the 173's rule | of a careless one (looks up to 40 / 46 / 50 degrees away) |
|---|---|---|
| today | 3 of 20 | |
| 173 rule only (stops when seen, 0.05, 2.3) | 5 of 20 | |
| lift 10 s down | 12 of 20 | |
| lift 10 s, waits 0.5 / 1 / 2 s | 16 / 18 / 20 of 20 | 1 s: 5 / 1 / 0 of 24 |
| + 173 stops when seen | | 13 / 5 / 0 |
| + unseen speed 0.05 | | 18 / 12 / 2 |
| + rush at 2.3 instead of 3.0 | | 22 / 15 / 11 |

The proposal takes the shortest wait (0.5 s), because the players here already know every button.

### How to build it
One table of numbers with two columns (original, rebalanced), read by the event code; the "original balance" setting picks the column. No second implementation (D-015). The small rules (gives up, stares, head start, appears at the far end, lift waits) are numbers too: 0 or "never" gives the original
behaviour. The repairs of bugs stay in both columns, so the 173's place (first row) belongs in both.

## D. Questions only you can decide
**Answered by the owner, 2026-12-22:** 1 yes, on its own and in both balances (PR #128). 2 repair, in both balances. 3 keep the voice. 4 the voice may lie, going right becomes
survivable. 5 let the leftover monsters go. 6 stays a pure scare. 7 **the proposal of section C**, not the harder set. The questions as they were asked:

1. **The first 173 now, on its own?** It blocks every run. *I recommend a small repair before anything else, in both balances.*
2. **The closed stairs (3 % of the maps):** draw a plain room instead of `map12` when it is two floors above the big stairs. It takes no random number, so all other maps stay the same, but it does change those maps. *I recommend it, in both balances, as a bug repair.*
3. **The voice in ending 1 says the opposite of the rule.** Keep it as a trick? *I recommend yes: by then the player has met two 173s, and with the new numbers a mistake is no longer final.*
4. **`GORIGHT`: may the voice lie?** With the proposal you can survive going right, and the hidden way (wait at the left) still works. *I recommend it.*
5. **Monsters that outlive their event cannot kill.** Let them go away when you are two floors further, or leave them? *I recommend to let them go: a monster that does nothing takes the fear out of the others.*
6. **`SUDDEN_ATTACK` never kills.** Leave it as a pure scare? *I recommend yes.*
7. **How hard should it be?** The proposal lets experienced players through more often than I aimed for. A harder set was tested too: `LIGHTS` and `RUN` within 3 units instead of 3.6, `RUN` at 0.030, the transition's monster never gives up, `HALLWAYTRAP` 200 ticks, `TRICK3` 110 ticks from z 1.3. One attempt at a section, first-time / average / experienced: upper sector 0 % / 17 % / 92 % with the proposal, 0 % / 8 % / 85 % with the harder set; lower sector 0 % / 10 % / 71 % with the proposal, 0 % / 10 % / 71 % with the harder set; second area 0 % / 12 % / 88 % with the proposal, 2 % / 10 % / 79 % with the harder set.
   *I recommend the proposal as it is, and one evening of your own play before anything is fixed for good: the simulator can compare two sets, but it cannot feel fear.*

## E. The simulator

### How it works
- **The real game.** `game::Run` and everything under it (`src/game/`, `src/engine/collision/`, `src/engine/scene/`, `src/core/`) is compiled for a
  normal Linux computer without a change. Only what needs a Vita is replaced: vitaGL by empty calls, the audio engine by a list of the sounds that
  start (the players "hear" that list), the platform layer by a few stubs. The rooms are the meshes of our own converter
  (`tools/assets/mesh.py`). One tick is one 60 Hz tick of the game and takes about 8 microseconds.
- **The numbers.** For the trials, copies of the event headers read their numbers from a list (`trans_v=0.018`). With an empty list
  the copies give, byte for byte, the same results as the headers in `main`; that was checked after every change of the list.
- **Walk map.** A grid of 0.15 units. Each step is tested with the game's own ellipsoid sweep (radius 0.2 / 0.72), so the players know
  exactly where the player's body fits, falls or is stopped, also through walls that let you pass one way only.
- **The players** use the same buttons as a person: eight stick directions, sprint, the look stick (its real curve, at most 3.6 degrees per tick), one action
  button. They see only what is inside the 16:9 view, not hidden by a wall and not lost in the fog; they hear the sounds that start and get a rough direction from them.
  What they notice reaches their decisions only after a reaction time.

| Player | Reaction | Extra when startled | Look-ahead | Knows the way | Knows the events |
|---|---|---|---|---|---|
| First-time | 500 ms ± 130 | 250 ms, 40 % freeze or look round first | one step, 3 options | no, explores what it sees | nothing |
| Average | 370 ms ± 100 | 170 ms, 15 % freeze | two steps, 5 options | no | each event with 45 % chance |
| Experienced | 230 ms ± 70 | 100 ms | three steps, 9 options | yes | 95 % |
| Near-perfect (upper bound, not a person) | 17 ms | none | four steps, 17 options, sees through walls | yes | all |

- **The 173's rule** (it stands still while you look at it) is known from elsewhere to 35 % of the first-time and 75 % of the average players.
- **The newcomer** of section A starts with first-time hands and gets average hands after five tries. An event that killed them is known afterwards with 70 % chance, one they lived through with 50 %.
- **One trial** = the map of a seed, the player set down one floor above the event with a random stamina (60 to 230 of 230), at most 2 minutes, passed when it
  has been on the next floor for 200 ticks. Events on the neighbouring floors are switched off (whole runs have everything on). "Not finished" counts as not survived.
- **The endings** are played by a script that knows the buttons and their order; the players differ in their hands and in what they know about the 173. The
  numbers for a player who still has to find the buttons are lower.

### What was checked
- The collision world has the same size as the one the console logged (D-139): 47 meshes, 30,046 triangles, 5,159 nodes. The number of
  entities follows the console's rule (D-143): 340 plus the glimpses.
- The 29 host tests that cover this code pass here (`tests.test_generation`, `tests.test_hunt_loop`, `tests.test_player_loop`).
- The walk map finds a way down on every floor of 40 maps (about 4,500 floors) except at the big stairs below a `map12`, and there the real collider is stopped too (section B).
  Wherever an earlier version of the map saw a closed floor, the real collider was sent along the way; that is how the faults of the map were found and removed.
- The near-perfect player gets through every event at least sometimes, except `ACT_173`. Only `ACT_ATTENTION` (4 of 24), ending 2 (15 of 24) and `MENTAL_TRAP` (18 of 24, nobody died, the rest were still waiting for a chance) stop it often. So where the others die, a way through exists.
- For the two dead-end traps (`TRICK3`, `ELEVATOR`) and for the 173 (`ACT_173`) the result was checked again without players, by trying every place to stand or every way past.

### What it can and cannot tell
- **Solid:** what is possible at all (distances, speeds, timers, collision, order of events), how often an event is in a map, and which of two sets of numbers is
  harder, because both are played on the same maps by the same players.
- **Weak:** the exact percentages. No person's play was available to set the players' reaction, attention and mistakes; the values come from general human ranges. A real first-time player also learns
  after each death; ours does so only in the newcomer test. Read "14 %" as "rarely", not as 14 %.
- **Not modelled:** fear, screen brightness, sound quality, tiredness, the console's frame drops. The players see a monster by its contrast against the fog, not by its picture.
- No player reports about the Extended Edition's balance could be found: ModDB, IndieDB and Fandom refuse automatic reading, and the rest is about other remakes.


## F. Raw results and how to run it again
| File in [`balance/`](balance/) | What |
|---|---|
| `encounters.csv` | every encounter, player and set of numbers (today, original, proposal): attempts, passed, died, not finished, warning to death, time under threat, close calls |
| `variants.csv` | the same for every variant that was tried |
| `runs.csv` | every whole run: seed, result, deepest floor, last event, length, threat, close calls, calm |
| `newcomer.csv` | the newcomer who tries again: floor and killer of every try |
| `encounters.svg`, `runs.svg` | the two pictures |
| `sim/` | the simulator (host tool, not part of the game or its build): `sim/sim.sh` without arguments prints its commands |

Example: `docs/research/balance/sim/sim.sh build`, then `docs/research/balance/sim/sim.sh enc LIGHTS novice:64,average:64 10000 lights_fair=3`. Seeds: encounters from 10000, whole runs 20000 to 20047, newcomers 500 to 523. The same seed and numbers always give the same result.
