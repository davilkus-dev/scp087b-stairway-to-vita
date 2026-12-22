# Licence report: where the shipped assets come from

2026-12-22. Research: the research itself changed nothing in the game, the notices or `reference/` (credits added later: D-192). Facts and risk, not legal
advice. Grades: **Proven** (audio or image match, or the author's own statement), **Likely**, **Weak guess**,
**Not found**. "w" is waveform correlation (1.00 = the same samples); the method is at the end.

## Summary

**Closed by the owner on 2026-12-22 (D-196):** the open points below (the Extended Edition's licence, the files of unknown source) are an accepted risk.

**May have to come out or be replaced**

1. **`SFX/Radio/radioMusic.ogg`**: **BTS, "Boy With Luv (feat. Halsey)"**, a commercial song, under radio static (identified by the owner
   with a song finder, 2026-12-22, the same answer for two samples). It cannot be shipped in this port. **Replaced (D-190)** by Kevin
   MacLeod, "Your Call" (CC BY 4.0, credited), edited; release 1.0.0 and `reference/` still hold the original.
2. **`Pretext.TTF`**: "All Rights Reserved", and no licence was found anywhere. **Replaced (D-193)** by the port's own font,
   Floor 173 (SIL OFL 1.1), drawn from nothing. Release 1.0.0 still has the rendered glyphs, two pictures of the port show "13" in the old font (D-193 item 9), and
   the public repository carries the `.TTF` itself in `reference/`.
3. **The Extended Edition's licence**: no statement by its author (JackFastGame) was found. See "Licences of the two
   games".

**Fine**

- 76 of the 111 sounds are confirmed or traced, mostly to **SCP-087-B (2012)** and **SCP: Containment Breach**, both
  published by Regalis's side under **CC BY-SA 3.0**. The fog texture and the radio model are from the latter too.
- CC BY-SA 3.0 allows an adaptation under a later version ("a later version of this License with the same License
  Elements", [clause 4(b)](https://creativecommons.org/licenses/by-sa/3.0/legalcode)), which fits this CC BY-SA 4.0
  port. Unchanged files stay 3.0.

**Needs a credit line that was missing** (added 2026-12-22, D-192: the Credits screen, the e-manual, `THIRD_PARTY_NOTICES.md` and
`README.md` now name all four below; MacLeod's tracks are named under CC BY 4.0, SCP-087-B (2012) under CC BY-SA 3.0. Not run on a Vita)

- Kevin MacLeod, **"Giant Wyrm"** (it is `The Beginning.ogg`) and **"Satiate"** (inside `Ending.ogg`).
- **SCP: Containment Breach**: material from it is in about 60 shipped files (sounds, two textures, a model), uncredited.
- SCP-087's author, **Zaeyde**: CC BY-SA asks for the name, and the credits name only the wiki.
- The Russian voice team.

**Stays unknown:** 56 of 205 files (34 sounds, 20 textures, the spider model, the font). Many are probably the
Extended Edition author's own work, but nothing says so. A few look taken from elsewhere: a 2011 sci-fi door texture,
a screaming face, a photograph on the intro slides, the spider model, a laugh tagged with another person's name.

**The repository itself:** `reference/original/` is public and holds every file below, shipped or not. Removing a file
from the game does not remove it from the repository or its history.

## Licences of the two games

| Game | Statement found | Where | Grade |
|---|---|---|---|
| SCP-087-B (2012) | "The content of this page is licensed under Creative Commons Attribution-ShareAlike 3.0 License" | Regalis's page, which offers the download: https://www.scpcbgame.com/scp-087-b.html | **Likely** (a notice for the page, not a file inside the zip). The zip there is byte-identical to the archive in `reference/PROVENANCE.md` (SHA-256 `5fb69eea…`) |
| SCP: Containment Breach | "This game and the source code are licensed under Creative Commons Attribution-ShareAlike 3.0 License." | Regalis's repository: https://github.com/Regalis11/scpcb (README) | **Proven** for the repository's content. It does not list the sources of its own third-party sounds |
| Extended Edition v4.1 | **None by the author.** | The author's own upload page shows no licence and no asset credits: https://www.indiedb.com/games/scp-087-b-v2/downloads/scp-087-b-extended-edition-v4 (uploader JackFastGame, 2017-12-28, updated 2018-04-21). The game's own credits say only "Created by JackFastGame" (`game.bb:4336`) | **Not found** |
| Extended Edition v4.1 | "Content on this site is distributed under … Creative Commons Attribution-ShareAlike 3.0" (translated from Russian) | The Russian localisation team's site, which serves both v4.1 archives, byte-identical to ours (SHA-256 `114f5b80…`, `8c33ed1b…`): https://scpcbgame.ru/scp-087-b | **Weak** as a licence: a distributor's site-wide footer, not the author |

A fan remake also credits "JackFastGame: SCP-087-B Extended Edition assets" and licenses itself CC BY-SA 3.0
(https://mentrillum.itch.io/scp-087-b-unity-edition): a third party's view, not proof. Wikidata (Q7487038) lists
SCP-087-B as "Creative Commons Attribution-ShareAlike" with no version and no reference.

**Suggested action:** the owner asks JackFastGame for one sentence giving the licence, and which sounds, textures and
models are their own. That would settle most of the unknown rows below.

## Identified sources

| Source | Licence and what it asks | Fits a free, non-commercial CC BY-SA 4.0 port? | Shipped files | Grade and evidence |
|---|---|---|---|---|
| Kevin MacLeod, "Gathering Darkness" | CC BY: credit, licence link, say if changed. incompetech now states **4.0** ([FAQ](https://incompetech.com/music/royalty-free/faq.html)) | Yes | `Gathering Darkness` (safe), `Deep Hell`, `Last Seconds Of Life` | **Proven**: w 0.95 / 1.00 / 0.94-1.00 against MacLeod's MP3. The two cuts carry the same iTunes tags as that MP3 |
| MacLeod, "Ice Demon" | same | Yes | `Ice Demon` (safe) | **Proven**: w 0.98 |
| MacLeod, **"Giant Wyrm"** (USUAN1600035) | same | Yes, once credited | `The Beginning` | **Proven**: w 0.98, a straight cut from 144.8 s |
| MacLeod, **"Satiate - only strings"** (USUAN1200056) | same | Yes, once credited | `Ending` (first 32 s and part of the rest) | **Proven**: its first 32 s are CB `Music/GateB1` (w 0.99-1.00), which is this track (w 0.92-0.99) and carries MacLeod's tags |
| SCP: Containment Breach (Regalis and contributors) | CC BY-SA 3.0: credit, licence link, say if changed, share alike | Yes | about 60 files, listed in the appendix | **Proven** where byte- or sample-identical (bells, chase, light switch, footsteps, breaths, ten ambients, radio model and texture, fog). **Likely** where mixed, slowed or partial |
| SCP-087-B 2012 (Regalis) | CC BY-SA 3.0 as above | Yes | voices `behind`, `dontlook`, `no`; `fireout, loudstep, match, roar, stone`; `ambient1-9`; `death`; NPC skins; sign | **Proven**: identical files, or w 0.72-0.96 with matching spectral peaks |
| SCP Wiki, "SCP-087" by Zaeyde | CC BY-SA 3.0 ("Cite this page as") | Yes | the premise | **Proven**: https://scp-wiki.wikidot.com/scp-087 |
| Russian localisation team (`INFO_RU.txt`) | No licence statement of their own seen; the site they name has a CC BY-SA 3.0 footer | Unclear | the Russian voices and pictures | **Likely**: team named in the archive |

Tags that mislead: `bellEnding.ogg`, `lightsOn.ogg` and `Escape.ogg` say "Gathering Darkness, Kevin MacLeod" but are
not that track. `Elevator.ogg` is tagged "footsteps on stone patio / Mary Milton"; that recording is
[soundmary's on Freesound](https://freesound.org/people/soundmary/sounds/117629/) (CC0), and it is **not** in the file.

## Unconfirmed assets

| File(s) | What it is | Origin / author | Licence | Grade | Evidence | Suggested action |
|---|---|---|---|---|---|---|
| `Radio/radioMusic` | "Boy With Luv (feat. Halsey)" under static (`game.bb:5175`) | BTS | commercial, no free licence known | Proven (song finder, two samples, owner 2026-12-22) | earlier: no match in 1340 MacLeod tracks, CB or 2012, also reversed and pitch-shifted; vocals separated, lyrics unintelligible; Adobe Audition 2017 tag | **replace** |
| `GFX/Pretext.TTF` | floor signs, "PAUSED", "YOU DIED" | enStep Inc., 1997, made in Fontographer | all rights reserved | Proven (name table); no licence found | name table. Same design as enStep "SELLARS" (glyph overlap 0.89) from the CD ["4000 Image Fonts"](https://archive.org/details/4000_Image_Fonts_CompuWorks_EnStep_Inc._1998) (1998), where a helper found no licence text. [Devroye](https://luc.devroye.org/fonts-27440.html): "Some claim that the fonts are rehashed public domain fonts" (says nothing on Pretext). No original face found. No "enStep" in [Oregon's active businesses](https://data.oregon.gov/resource/tckn-sxa6.json) | keep knowingly (owner's earlier decision) or replace |
| `GFX/Door_1.jpg` | sci-fi door, "M35 UNIT PRESSURE DOOR", ending scene | unknown | unknown | Not found | file date 2011-04-16, before the game existed | replace |
| `GFX/npc/glimpse3.png` | screaming face | unknown photograph or render | unknown | Not found | not the SCP-087 article's face | replace |
| `GFX/intro1-5.jpg` (EN, RU) | intro slides | layout by the Extended Edition (paint.net, 2017); the building **photograph** on it is unknown | unknown | Not found | visual inspection | replace the photograph |
| `GFX/map/spider.x`, `Spinnen_Bein_tex_2.jpg` | animated spider | unknown; German file names, Blender export, textures made 2010 | unknown | Not found | XMP "Photoshop CS3, 2010-05"; files dated 2016-01 | replace or ask the author |
| `SFX/Other/spider.ogg` | 0.7 s laugh | tag: "Evil Laugh", Jim Hume, 2012 | unknown | Weak guess (tag only) | SoundBible, Freesound, archive.org searched: not found | replace |
| `SFX/Music/Elevator` | the elevator event (`game.bb:2947`) | unknown | unknown | Not found | no match | replace |
| `SFX/Music/Escape` | escape sound (`game.bb:4206`) | unknown | unknown | Not found | no match | replace |
| `Ambients/ambient11, 23, 24, 25, 27, 28, 29, 30` | ambient noises | unknown | unknown | Not found | no match; 28 was extracted from a web video (MP4 tags, 2013); 29 saved by FL Studio 10 | replace or ask |
| `Events/ambient_cave, breath, metal, transition` | cave loop, breathing, metal hit, transition | unknown (`transition`: FL Studio 12, 2018, perhaps the author's own) | unknown | Not found | no match | replace or ask |
| `Horror/horror1-3` | stingers | start like the 2012 files, but longer | unknown beyond the 2012 part | Weak guess | w 0.78-0.82; tags say extracted from a web video, 2014-01 | use the 2012 files |
| `Horror/horror6` | stinger | unknown | unknown | Not found | no match | replace |
| `Monsters/eyekiller` | creature cries | unknown | unknown | Not found | no match | replace or ask |
| `Monsters/dontgoleft, goright, wait, youarebrave, youwillstayforever`; `intro1, intro2`; `Radio/radio1-3, 5, radioEnding`; `Ambients/ambient31` | spoken lines (EN) | performer not named; probably made for the Extended Edition | unknown | Not found | not in CB or 2012 (radio files include CB's click) | ask the author; RU performers are in `INFO_RU.txt` |
| `Radio/radio4` | radio noise | unknown beyond CB's click at the start | unknown | Not found | w 0.84 for the click only | replace or ask |
| `GFX/concretefloor, concretewall` (+`_a2`), `marble, marble_a2, white` | surfaces | unknown; 2017 file dates, some saved with paint.net | unknown | Not found | no match in CB or 2012; no reverse image search (see below) | replace with CC0 textures |
| `GFX/bump, brickwallbump` | brick relief maps (**shipped since OB-002**) | unknown; `brickwallbump`: saved with paint.net, EXIF date 2012-05 | unknown | Not found | not in CB | confirm they fall under "brick textures", or generate new ones from the brick pictures |
| `GFX/npc/clothwander, unknown` | monster skins made from photographs | layout: `mental` model; photographs unknown | unknown | Not found | visual inspection | replace the photo parts |
| `GFX/npc/glimpse4` | hand-drawn figure | probably the author's own | unknown | Weak guess | paint.net, 2019-06-26, two days before v4.1 was packed | ask |

## Separate notes on items marked safe

Nothing found contradicts the owner's list. Four things to be aware of:

- There are **two door textures**. `map/door.jpg` (the SCP door) was taken as the confirmed one. `Door_1.jpg` looks
  third-party.
- The two brick **normal maps** ship now and were not named in the list.
- "The original game's sounds": `horror1-3` in the Extended Edition are **longer** than Regalis's 2012 files and carry
  web-video tags.
- `Gathering Darkness.ogg` is byte-identical to the 2012 game's `music.ogg`: confirmed, no contradiction.

## Ready-to-paste credit lines

```
"Gathering Darkness", "Ice Demon", "Giant Wyrm" and "Satiate" by Kevin MacLeod (incompetech.com),
trimmed and edited. Licensed under Creative Commons: By Attribution 4.0
https://creativecommons.org/licenses/by/4.0/

Sounds, textures and the radio model from SCP - Containment Breach by Joonas Rikkonen (Regalis) and
contributors, some of them edited. CC BY-SA 3.0, https://creativecommons.org/licenses/by-sa/3.0/
https://github.com/Regalis11/scpcb

SCP-087-B (2012) by Regalis (Joonas Rikkonen), CC BY-SA 3.0. https://www.scpcbgame.com/scp-087-b.html

"SCP-087" by Zaeyde, from the SCP Wiki, https://scp-wiki.wikidot.com/scp-087, CC BY-SA 3.0.

Russian version: Дмитрий Сазанов (audio translation, textures), Татьяна Низова (translation help),
Олег Сиряк (sign texture). Voices: Дмитрий Сазанов, Анатолий Кононов, Иван Бадиков, Вячеслав Калимулин.
```

The credits named MacLeod under CC BY **3.0**; the files were downloaded when that may have applied. D-192 names
4.0, after the current page, and names all the titles. CB's credits list further contributors
(`Credits.txt` in its repository).

## Free replacements

| For | Suggestion | Licence |
|---|---|---|
| `radioMusic` | MacLeod "Local Forecast - Elevator" (USUAN1300012) or "Airport Lounge" (USUAN1100806) with a radio filter. Done with "Your Call" (USUAN1500010), D-190 | CC BY 4.0 |
| `Elevator` | CB `SFX/General/Elevator/Moving.ogg` | CC BY-SA 3.0 |
| unknown ambients, `horror6`, `Escape`, `eyekiller`, event sounds | unused files in CB `SFX/Ambient/`, `SFX/Horror/`, `SFX/SCP/` | CC BY-SA 3.0 |
| `horror1-3` | the 2012 game's `horror1-3.ogg` | CC BY-SA 3.0 |
| `spider.ogg` | qubodup [evil laughter](https://opengameart.org/content/evil-laughter) or WeaponGuy [sinister laugh](https://opengameart.org/content/sinister-laugh) | CC0 |
| spider model | br-n518 [Spider](https://opengameart.org/content/spider-2) (animated, `.blend`; needs export and re-timing) | CC0 |
| concrete, marble, plaster, metal door, fabric | [ambientCG](https://docs.ambientcg.com/license/) or [Poly Haven](https://polyhaven.com/license) | CC0 |
| `Door_1`, `glimpse3`, intro photograph, monster skin photos | a CB door texture; a `glimpse1/2` variant; a render of the game; CC0 fabric and leather | CC BY-SA 3.0 / own / CC0 |
| Pretext | no close match. Nearest: [Protest Guerrilla](https://github.com/google/fonts/blob/main/ofl/protestguerrilla/OFL.txt), [Spicy Rice](https://github.com/google/fonts/blob/main/ofl/spicyrice/OFL.txt); or draw the few glyphs needed. Done: drawn as Floor 173 (D-193) | SIL OFL 1.1 |

A replaced sound or model changes what the player hears or sees, so each needs the usual decision entry. A
replacement must also keep the length where the game logic waits on it.

On the font: the US Copyright Office does not register typeface designs, while a font program may be registered
([Compendium 906.4](https://www.copyright.gov/comp3/chap900/ch900-visual-art.pdf),
[723](https://www.copyright.gov/comp3/chap700/ch700-literary-works.pdf)). That is US registration practice only.

## Method

- **What ships:** `tools/assets/plan.py` on `main` at `062b659`; tags and metadata of every original file (Ogg
  comments, EXIF/XMP, model headers, font name tables, `.bb` comments, dates inside the release zip).
- **Audio matcher:** spectral-peak hashes (Shazam style), waveform correlation and log-mel correlation on mono
  11 kHz. MacLeod searches for music and unknown sounds, and a last CB and 2012 pass for the unknown ones, also
  ran reversed and at 13 speeds from 0.5 to 2.0. The other comparisons were at normal speed (footsteps in fine steps).
- **Controls:**

| Pair | w | log-mel | matching peaks |
|---|---|---|---|
| game "Gathering Darkness" vs MacLeod's MP3 (known) | 0.954 | 0.959 | 44 % |
| game "Ice Demon" vs MacLeod's MP3 (known) | 0.980 | 0.993 | 67 % |
| the same two vs four other MacLeod tracks (non-matches) | at most 0.033 | at most 0.40 | at most 0.1 % |

- **Compared against:** all 1340 pieces in incompetech's catalogue dated 2019 or earlier; the 894 audio files of CB;
  the official 2012 zip; its textures and CB's (perceptual hash and pixel correlation); model geometry.
- Short sounds (footsteps, clicks) rest on waveform correlation; log-mel is unreliable on them.

## What could not be checked

- **Reverse image search** (TinEye, Google, Yandex): no permitted automated way. By hand: `Door_1.jpg`,
  `glimpse3.png`, the intro photograph, the concrete and marble textures.
- **Song identification** (Shazam, AcoustID): needs an account or key. Done by hand by the owner for `radioMusic.ogg` (2026-12-22): see the Summary.
- **Nobody listened by ear.** Speech and lyrics come from speech models.
- **Refused or unreachable, not worked around:** ModDB (403; nothing from it is used here), the SCP: CB Fandom wiki
  (403), web.archive.org (connection reset), Freesound search (login), dafont's Pretext page (404). Worth a look by
  hand: https://www.moddb.com/games/scp-087-b , https://scpcb.fandom.com/wiki/Music , and the 1998 capture of
  enstep.com.
- The GitHub release that serves the Russian site's downloads was not opened (outside this session's scope). The
  USPTO trademark database was not queried.
- Other sound libraries (SoundBible, Freesound, commercial packs) were not compared file by file: an unknown sound
  may well come from one of them.

## Voice lines

Transcripts of every spoken line, for later subtitles, are in [VOICE_LINES.md](VOICE_LINES.md).

## Appendix: every packed file

205 distinct files are packed (the Russian pack repeats 28 of them in Russian): **63 safe, 86 known, 56 unconfirmed**.

| File(s) | Files | Status | Why |
|---|---|---|---|
| Music/Gathering Darkness | 1 | safe | MacLeod, owner-confirmed; byte-identical to the 2012 `music.ogg`; matcher agrees |
| Music/Ice Demon | 1 | safe | MacLeod, owner-confirmed; matcher agrees |
| Music/Deep Hell | 1 | known | MacLeod "Gathering Darkness" from 32.9 s (w 1.00) |
| Music/Last Seconds Of Life | 1 | known | cut-up of MacLeod "Gathering Darkness" (w 0.94-1.00) |
| Music/The Beginning | 1 | known | **MacLeod "Giant Wyrm"** from 144.8 s (w 0.98); credited since D-192 |
| Music/Ending | 1 | known | CB `GateB1` = **MacLeod "Satiate" (strings)**, then CB `Ending` |
| Music/Elevator | 1 | unconfirmed | no match; its tag is from an unrelated recording |
| Music/Escape | 1 | unconfirmed | no match; tag says Gathering Darkness, audio does not |
| Radio/radioMusic | 1 | known | **BTS, "Boy With Luv (feat. Halsey)"**, commercial: replaced in the port by MacLeod "Your Call", CC BY 4.0 (D-190) |
| menu music (port) | 1 | safe | Glenn Leroi, owner-confirmed, CC BY-SA 3.0 |
| Ambients/ambient1-5, 8, 9 | 7 | known | 2012 game ambient of the same number (w 0.78-0.94), here with a longer tail |
| Ambients/ambient6, 7 | 2 | known | 2012 ambient 6 / 7 plus a quiet layer of a CB ambient |
| Ambients/ambient10 | 1 | known | built on CB `Ambient/Zone2/Ambient9` (w 0.75) |
| Ambients/ambient12-19 | 8 | known | byte-identical to CB `Ambient/Zone1`, `Zone2` files |
| Ambients/ambient20 | 1 | known | CB `SCP/939/0Attack3` (w 0.99) |
| Ambients/ambient22 | 1 | known | CB `Room/Intro/Commotion/Commotion9` (w 0.80) |
| Ambients/ambient26 | 1 | known | CB `SCP/939/2Attack1` (w 1.00) |
| Ambients/ambient11, 25, 29, 30 | 4 | unconfirmed | no match anywhere (ambient29 tag: FL Studio 10) |
| Ambients/ambient23, 24, 27, 28 | 4 | unconfirmed | no match (ambient28 tags: extracted from an MP4 web video, 2013) |
| Ambients/ambient21 (voiced, EN+RU) | 1 | known | a muffled cut of `dontlook` (w 0.67 EN, 0.50 RU; Likely) |
| Ambients/ambient31 (voiced, EN+RU) | 1 | unconfirmed | short voice clip, words unclear; performer not named (EN). RU: the localisation team |
| Events/bell, chase | 2 | known | byte-identical to CB `Ending/GateA/Bell1`, `Music/049Chase` |
| Events/bellEnding, lightsOn | 2 | known | CB `Ending/GateA/Bell2`, `General/LightSwitch` (w 1.00); their "Gathering Darkness" tags are wrong |
| Events/fireout, loudstep, match, roar, stone | 5 | known | the 2012 game's sounds (w 0.87-0.96) |
| Events/crush2 | 1 | known | contains the 2012 `roar` (Likely) |
| Events/columnmove | 1 | known | CB `Ambient/Zone2/Ambient9` repeated (Likely) |
| Events/crush1 (voiced, EN+RU) | 1 | known | voice over CB `Music/Room049`; voice performer unconfirmed |
| Events/light (EN+RU) | 1 | known | contains CB `Ending/GateA/Bell1` (Likely); no speech found by the models, although the Russian set replaces it |
| Events/ambient_cave, breath, metal, transition | 4 | unconfirmed | no match (transition tag: LAME in FL Studio 12, 2018) |
| Horror/horror1-3 | 3 | unconfirmed | start like the 2012 files (w 0.78-0.82) but run longer; tags: extracted from a web video, 2014 |
| Horror/horror4, 5 | 2 | known | CB `Horror/Horror16`, `Horror15` |
| Horror/horror6 | 1 | unconfirmed | no match |
| death | 1 | known | 2012 `death` mixed with CB `SCP/914/PlayerDeath` |
| Monsters/behind, dontlook, no (EN) | 3 | known | EN byte-identical to the 2012 game's. RU: the localisation team |
| Monsters/dontlook_reverb | 1 | known | the same take as `dontlook` with reverb (Likely) |
| Monsters/dontgoleft, goright, wait, youarebrave, youwillstayforever | 5 | unconfirmed | EN voice performer not named anywhere. RU: the localisation team |
| Monsters/step1-4 | 4 | known | CB footsteps `Step1-4` slowed to about 62 % (Likely) |
| Monsters/eyekiller | 1 | unconfirmed | no match |
| Other/spider | 1 | unconfirmed | tag: "Evil Laugh", artist Jim Hume, 2012; no source page found |
| PDExplosion | 1 | known | byte-identical to CB `Room/PocketDimension/Explosion` |
| Player/breath0-3, damage | 5 | known | CB `Character/D9341` breaths and `Damage9` |
| Player/run1-8, step1-8 | 16 | known | CB `Step/Run1-8`, `Step1-8` (w 0.89-0.99) |
| Button | 1 | known | CB `Interact/Button` (Likely) |
| intro1, intro2 (EN+RU) | 2 | unconfirmed | EN voice performer not named; RU: the localisation team |
| Radio/radio1-3, 5, radioEnding (EN+RU) | 5 | unconfirmed | voice (EN performer not named) plus the CB `Radio/squelch` click |
| Radio/radio4 | 1 | unconfirmed | CB `Radio/squelch` at the start; the rest not matched |
| brickwall, brickwall_a2 | 2 | safe | owner-confirmed brick textures |
| bump, brickwallbump (normal maps, new on main) | 2 | unconfirmed | relief maps of the bricks; no source (owner: confirm they count as "brick textures") |
| concretefloor, concretewall (+ _a2) | 4 | unconfirmed | no source; floor and wall files are identical |
| marble, marble_a2, white | 3 | unconfirmed | no source |
| Door_1 | 1 | unconfirmed | "M35 UNIT PRESSURE DOOR"; file dated 2011-04, older than the game |
| map/door | 1 | safe | owner-confirmed door texture (edit of the 2012 `door.jpg`) |
| map/label (EN+RU) | 1 | safe | SCP-087-B door label in the SCP label style |
| map/radio.png | 1 | known | pixel-identical to CB `GFX/items/radio.png` (shows the THALES brand) |
| map/Spinnen_Bein_tex_2 | 1 | unconfirmed | spider skin; German file name, Photoshop CS3, 2010 |
| fog | 1 | known | CB `GFX/NightVisionOverlay.jpg` (corr. 0.99) |
| sign | 1 | safe | byte-identical to the 2012 game's |
| scp, scplogo | 2 | safe | SCP sign and emblem, owner-confirmed |
| endingScene lightmaps 0-4 | 5 | known | baked for this scene by the Extended Edition's author (Likely) |
| intro1-5 (EN+RU) | 5 | unconfirmed | Extended Edition composition; **contains a photograph of a building of unknown origin** |
| npc/173, mental, glimpse1, glimpse2 | 4 | safe | the 2012 game's own (corr. 0.97-0.99) |
| npc/eyekiller | 1 | known | paint-over of the `mental` model's layout (Likely by the Extended Edition's author) |
| npc/clothwander, unknown | 2 | unconfirmed | photographs (knit fabric; boots, jeans, jacket) pasted on the `mental` layout |
| npc/glimpse3 | 1 | unconfirmed | photographic screaming face; no source |
| npc/glimpse4 | 1 | unconfirmed | hand-drawn figure, 2019-06 (Weak guess: the author's own) |
| room models (.x, .b3d) | 46 | safe | made for the game (DeleD / Maplet room geometry, 2012 and 2017-2019) |
| npc/mental.b3d | 1 | safe | owner-confirmed (its texture path names Joonas) |
| map/radio.x | 1 | known | identical to CB `GFX/items/radio.x` except line endings |
| map/spider.x | 1 | unconfirmed | animated spider, Blender export; no source |
| Pretext.TTF (baked glyphs) | 1 | unconfirmed | enStep 1997, "All Rights Reserved"; no licence found: replaced in the port by its own font (D-193) |
| Courier substitute, menu font | 2 | known | Liberation Mono, SIL OFL 1.1 |
| emblem (port) | 1 | safe | SCP emblem, owner-confirmed, CC BY-SA 3.0 |
| menu background (port) | 1 | known | the port's render of the game's hallway (inherits the textures above) |
| calibration picture (port) | 1 | safe | the 2012 game's `glimpse1` on black |

Packaged outside the packs: `assets/video/davilkus_intro.mp4` (the owner's own, per the notices; no match to MacLeod),
`assets/strings/*.txt` and the baked shaders (written for the port), `sce_sys/` pictures (the port's art with the SCP
emblem and logo, renders of the game's assets, text in Liberation and DejaVu fonts). The renders show the textures
above, and `screenshot_4` shows the `clothwander` skin.

Not packed, so not examined further: the launcher pictures, `player.b3d`/`player.jpg`, `barrel`, `bloodwall`,
`lightcone`, `light1`, `dirtymetal`, `concretefloor2`, `Door.3ds`, several test maps, `Derp/Ambient9`, `PDrumble`.
