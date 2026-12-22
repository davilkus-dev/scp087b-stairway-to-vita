# Voice lines (EN original and RU dub)

**Machine transcription. Nobody has checked any of it by ear.**

- **confirmed**: at least two different model families give the same words, ignoring punctuation, case and number spelling. It does not prove the words are right.
- **needs a listen**: only one family gives the words, the families disagree, or a doubt is named in the note.
- Families: **W** = Whisper (large-v3, medium); **NV** = NVIDIA (Parakeet TDT 0.6b v3, Canary 1b v2), counted as one family even when both agree; **G** = GigaAM v3 (RU only).
- Hard files were also run after signal clean-up: WPE de-reverb, band-pass, denoise, slow-down, pitch/speed shifts, and cutting into phrases. A reading that needed this says so.
- Whisper's stock phrases on non-speech ("Thanks for watching", "Субтитры создавал ...", "Продолжение следует...") are treated as no output.
- Times are seconds from the start of the file, approximate (about ±0.5 s).
- "Line N" is the line of `game.bb` (EE v4.1) that plays the file.

## 1. Intro

### intro1.ogg: line 774, intro slideshow before a solo game (skippable)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 1.4–5.4 | SCP-087-B is a building with highly unusual properties. | confirmed | |
| 5.6–11.7 | When two or more subjects enter, it appears to be an empty room with concrete walls and a large metal door. | confirmed | |
| 12.0–20.3 | Subjects who have entered SCP-087-B alone have described seeing a dark, brick-walled hallway at the wall opposite to the door via radio. | confirmed | |
| 20.5–24.2 | Radio signals seem to weaken extremely fast inside the object. | confirmed | |
| 24.4–28.3 | Opening the door becomes possible after the subjects have passed floor 7. | confirmed | |
| 28.5–33.3 | None of them has returned, and no further contact with them has been established. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.1–8.6 | SCP-087-B представляет из себя неосвещенную лабиринтообразную лестницу, конец которой так и не был найден. | confirmed | G: "SC-087Б" |
| 8.9–15.1 | Исследователи, изучающие объект в одиночку, описывали по радио, что видели длинный проход вниз, | confirmed | |
| 15.4–22.9 | по мере спуска по которому радиосоединение постепенно слабело и становилось невозможным после седьмого пролета. | confirmed | |
| 23.3–27.8 | Все последующие попытки восстановить связь оказывались неудачными. | confirmed | |
| 28.3–34.3 | У двух или более одновременно вошедших исследователей внутри объекта нарастает чувство тревоги, | confirmed | |
| 34.5–38.1 | однако вместо лестницы они наблюдают лишь бетонную комнату. | confirmed | |

### intro2.ogg: line 794, right after intro1

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 7.7–8.9 | Here we are. | confirmed | |
| 9.0–14.1 | Get in there and follow the instructions from the intercom, and you'll probably be fine. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 8.0–9.2 | Вот мы и пришли. | confirmed | |
| 9.5–13.9 | Иди в ту дверь и следуй всем инструкциям, и, возможно, останешься цел. | confirmed | NV Canary: "целым" |

## 2. Radio

### Radio/radio1.ogg: line 4402, floor 1 event (timer reaches 200)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.1–3.7 | You are now inside the SCP-087-D. | confirmed | Canary: "SCP 0870". Models hear "D"; check whether it is "B" |
| 3.7–6.2 | Please proceed with caution. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.2–3.6 | Вы находитесь внутри объекта 087-Б. | confirmed | |
| 3.9–6.2 | Пожалуйста, соблюдайте осторожность. | confirmed | |

### Radio/radio2.ogg: line 4407, event on floor 3 or 4

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.4–3.0 | The radio signal seems to be getting weaker. | confirmed | |
| 3.3–4.9 | Keep going. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.1–2.2 | Кажется, радиосигнал слабеет. | confirmed | W and G; NV: "слабее" |
| 2.5–3.9 | Продолжайте движение. | confirmed | |

### Radio/radio3.ogg: line 4414, event on floor 5 or 6

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 1.0–4.8 | Radio communication will become impossible after the sixth floor. | confirmed | W medium once: "sixth form" |
| 4.9–5.9 | Good luck. | needs a listen | "Good luck" is W only; Canary: "Good walk"; Parakeet drops it. RU has "Удачи!" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.2–3.6 | Радиосвязь станет невозможной после шестого этажа. | confirmed | |
| 3.9–4.8 | Удачи! | confirmed | |

### Radio/radio4.ogg (EN only): line 4421, 1-in-6 chance of an event on floor 8 or 9

No speech found. The spectrogram shows radio static with one burst at about 2.2–2.8 s. Parakeet and Canary give nothing or unrelated garbage after clean-up; Whisper gives its stock phrase.

### Radio/radio5.ogg: loaded at line 576, **never played** (no `RadioSFX(4)` call)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.1–3.5 | Subject 721, we're getting some signals from your radar. | needs a listen | "radar" is W only; Parakeet: "on your radio", Canary: "from your radio" |
| 3.7–4.9 | Can you hear us? | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.4 | Субъект 71. | confirmed | RU says 71, EN says 721 |
| 1.5–3.1 | Кажется, связь удалось восстановить. | confirmed | |
| 3.3–4.4 | Вы нас слышите? | confirmed | |

### Radio/radioEnding.ogg: line 4298, ending sequence (timer 5720)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.3–7.7 | At the moment, we still don't know what happens below the seventh floor, because this object completely blocks the radio signal. | confirmed | |
| 8.0–14.0 | We had already sent the fourth D-class, but all attempts to restore radio communications were in vain. | confirmed | |
| 14.2–15.7 | None of them returned. | confirmed | |
| 16.0–20.4 | Information on whether they are alive is unknown. | confirmed | |
| 20.7–29.9 | We will have to temporarily stop experimenting with SCP-087-B until we find other ways of remote transmission of information. | confirmed | |
| 30.2–36.4 | So far, we know little about this object, and we have to do a long study of its nature. | confirmed | |
| 36.7–38.3 | We'll meet again. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.1–6.1 | На данный момент непонятно, что случилось на седьмом этаже, так как объект полностью блокирует радиосигнал. | confirmed | |
| 7.4–13.0 | На место были отправлены четыре сотрудника класса D, но восстановить связь так и не удалось. | confirmed | |
| 13.2–14.9 | Никто из них не вернулся. | confirmed | |
| 15.2–18.2 | Данных о том, есть ли выжившие, нет. | confirmed | Canary: "если" |
| 19.3–26.4 | Нам придется приостановить эксперимент с SCP-087-B, пока мы не найдем другой источник связи. | confirmed | G: "ЭСП 087B" |
| 27.7–33.8 | Пока что данных об этом объекте слишком мало, и нам необходимо тщательно исследовать его природу. | confirmed | |
| 35.0–36.8 | Мы еще встретимся. | confirmed | |

### Radio/radioMusic.ogg (EN only): line 5175, radio prop in the broken-room event

**Sung song, not transcribed:** BTS, "Boy With Luv (feat. Halsey)" under static (identified by the owner, 2026-12-22). A commercial song; the port plays the instrumental "Your Call" by Kevin MacLeod instead (D-190), so no subtitles are needed.

## 3. Events

### Events/light.ogg: line 3992, click on button 5 in the last maze

No speech found in either language. Parakeet and Canary give nothing; Whisper gives only stock phrases. The RU file differs from the EN one (7.0 s against 7.4 s); both spectrograms look like a sound effect, but someone should listen once.

### Events/crush1.ogg: line 4028, ending (timer 4000)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–4.6 | You will not get this place. | needs a listen | W only: "get / leave / need / be in this place". Parakeet on a slowed-pitch cut: "You will not get the script" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–5.5 | Ты не пройдешь сюда. | confirmed | Parakeet, G: "(Не) пройдешь сюда" |

No further speech found from 7 s to the end (drone).

## 4. Monsters

### Monsters/behind.ogg: line 4450 (random-sound event, floors 52–90) and line 5038 (enemy appears behind, floors 46–52)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.4 | Behind you. | confirmed | Parakeet agrees only after clean-up |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.4 | Сзади! | confirmed | Spellings "Сзади / Зади / Сади / САДИ" (same sound) |

### Monsters/dontgoleft.ogg: line 4677, go-right event (timer 90)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.3–2.2 | Don't go left. | needs a listen | "left" comes from a single W run (second de-reverb setting); other W runs: "back", "last". NV gives nothing usable. The file name suggests "left" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.3–3.1 | Не иди влево! | confirmed | |

### Monsters/goright.ogg: line 4678, go-right event (timer 600)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.3–4.9 | Come on, get it right. | needs a listen | Only "Come on" is shared (W, and Canary after de-reverb: "Come on, get right"). Also W: "get a ride", "do it". No model produced "go right", although file name and RU dub point that way |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.4 | Сюда! | confirmed | |
| 1.9–4.2 | Иди вправо! | confirmed | |

### Monsters/youwillstayforever.ogg: line 4679, go-right event (timer 1100)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.4–6.8 | So, you are going to stay here forever. | confirmed | |
| 9.0–11.7 | I will leave you suffering. | confirmed | W and Canary after de-reverb. Others: "ease your suffering", "leave your suffering", "lose you suffering", "need you to suffer" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–6.6 | Итак, ты останешься здесь навеки. | confirmed | |
| 7.4–12.8 | Я поглощу твои страдания. | confirmed | W: "поглошу" |

### Monsters/youarebrave.ogg: line 4448, random-sound event (floors 52–90)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.4–6.7 | Your three friends have not reached this place. | confirmed | |
| 7.6–11.8 | You are brave but pitiful. | confirmed | W, and NV on a slowed-pitch cut ("Yes, you are brave but pitiful"). Also "careful", "fearful", "You are greatly pitiful" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.3–6.4 | Твои друзья не добрались сюда. | confirmed | |
| 7.4–11.8 | Храбрости тебе не занимать. | confirmed | |

### Monsters/wait.ogg: line 5267, wait event (floors 37–42, timer 100)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.4–1.5 | Wait for me. | confirmed | |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.4 | Подожди меня. | confirmed | |

### Monsters/no.ogg: line 2147, a glimpse figure vanishes in view (1-in-3 chance)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.1–0.9 | No! | confirmed | NV sometimes repeats it ("No, no, no"); probably the echo, check |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–0.8 | Нет! | confirmed | W medium and G. Canary also "Да, да, да", Parakeet "Yeah" |

### Monsters/dontlook.ogg: lines 3371 and 3417, red-mist chases (plays while the enemy is near)

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.8 | Don't look at me! | confirmed | W, and Canary only at 0.85 speed; raw Canary: "Don't you hurt me?" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–2.0 | Смотри на меня. / Не смотри на меня. | needs a listen | **Meaning flips.** Without "Не": Parakeet, Canary, G, W (first pass). With "Не": W large-v3 and medium (second pass). G on the full file: "Посмотри на меня". The same take in ambient21 reads clearly as "Не смотри на меня" |

The three later bursts (about 3.1–4.3, 5.4–6.9, 8.4–9.7 s in EN) gave no consistent words; treated as non-speech.

### Monsters/dontlook_reverb.ogg: lines 3372, 3418 (with dontlook) and 4065 (ending chase)

Waveform match shows it is the dontlook take with added reverb, so the subtitle should be the same as dontlook's.

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.8 | (no model output) | needs a listen | All models empty or stock phrases |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–2.0 | Смотри на меня. | needs a listen | W and Canary agree; W medium: "Не смотри на меня!"; G: "Посмотри на меня". Same negation doubt as dontlook |

## 5. Ambients

Line 1230 plays `AmbientSFX(Rand(1,30))` every 400–1000 ticks. Lines 569–572 load `AmbientSFX(i)` from `ambient(i+1)`, so **ambient2–ambient31 can all be drawn**: ambient21 and ambient31 included, ambient1 not.

### Ambients/ambient21.ogg

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.9 | (no reliable words) | needs a listen | Muffled. Canary guesses vary ("No, no, no", "I'm not sure", "I'm not a father"). Waveform matches the start of EN dontlook (0.70 band-passed correlation; unrelated files 0.06–0.09), so it is probably a muffled "Don't look at me". That is an inference, not a model reading |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.0–1.9 | Не смотри на меня. | confirmed | W and NV. Also matches the start of RU dontlook (0.50) |

### Ambients/ambient31.ogg

| EN time | EN text | Status | Other readings / note |
|---|---|---|---|
| 0.0–3.5 | (unintelligible) | needs a listen | No two agree: "I am here to die" (W after de-reverb), "I am you, yes", "Are you deaf?", "I'll do this", "I'm in Gilbert", "I am your guess" |

| RU time | RU text | Status | Other readings / note |
|---|---|---|---|
| 0.3–3.9 | (unintelligible) | needs a listen | "Я твоя смерть" (W after de-reverb), "Я твоя мера" / "Я твой я" (W, NV after pitch shift), "Мир. Твоё мир.", "Да, да, да" (Canary). Only "Я ..." recurs |

## Non-speech vocal sounds

Screams, laughs and breathing cannot be identified reliably without listening. What the evidence shows:

- `Ambients/ambient27` (1.5 s): short vocal-like sound; Parakeet "Huh?", Canary "Hello?", Whisper nothing.
- `Events/breath`: breathing by its name; no words.
- `Player/breath0`–`breath3`: breathing by name; not checked.
- `Monsters/dontlook` and `dontlook_reverb`, later bursts: no words; type unknown.

## Files with no speech found (EN)

Checked with Silero VAD and Parakeet in 30 s windows. "No speech found" does not rule out screams or heavily processed voices.

- `Ambients/`: ambient1–20 and 22–30, except ambient27 (above). ambient7 triggers the VAD at 0.0–0.9 s, but no model hears words.
- `Events/`: ambient_cave (Parakeet alone reads "Oh, hold on." around 56–86 s; Whisper and Canary do not; worth a listen), bell, bellEnding, breath, chase, columnmove, crush2, fireout, light, lightsOn, loudstep, match, metal, roar, stone, transition.
- `Horror/`: horror1–6.
- `Monsters/`: Derp/Ambient9, eyekiller.
- `Music/`: all eight tracks.
- Other: Button, death, PDExplosion, PDrumble, Other/spider, Radio/radio4.
- Not checked: `Player/`, `Monsters/step1`–`step4`.

## Check these by ear (most important first)

1. RU `dontlook` and `dontlook_reverb`: is there a "Не" before "смотри на меня"?
2. EN `goright`: second half ("go right"? "get it right"?).
3. EN `dontgoleft`: "left", "back" or "last"?
4. EN `crush1`: the whole line.
5. `ambient31`, EN and RU: any words at all?
6. EN `ambient21`: is it "Don't look at me"?
7. EN `radio5`: "radar" or "radio"? EN `radio1`: "087-D" or "087-B"? EN `radio3`: "Good luck"?
8. Confirmed only thanks to clean-up: EN `youwillstayforever` (last sentence), `youarebrave` ("brave but pitiful"), `dontlook`, `behind`.
9. `light` (both) and `ambient_cave` around 56–86 s: any voice?

## Source of these transcripts

The audio is `reference/original/scp087b-ee-v4.1/SFX/` and the Russian overlay. Models: faster-whisper large-v3 and
medium, NVIDIA Parakeet TDT 0.6b v3 and Canary 1b v2, GigaAM v3, all run locally. The raw model outputs were not
committed.
