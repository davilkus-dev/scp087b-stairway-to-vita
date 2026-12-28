# SCP-087-B Extended Edition+ for PS Vita

**An unlit stairwell that goes down further than it should. Go down. There is no way back up.**

A native PS Vita port of **SCP-087-B Extended Edition v4.1**, the fan-made horror game based on
[SCP-087](https://scp-wiki.wikidot.com/scp-087). It keeps the PC original's
randomly generated stairwell, events, monsters, sounds and both endings. The controls, menus and
performance are made for the Vita.

### Why the plus?

**Extended Edition+** is the Extended Edition as it was meant to be:

- **Restored:** things that were made for the original but never worked or were never switched on.
- **Cleaned up:** more than a dozen bugs of the original game itself, in its endings, sounds, enemies and events.
- **Rebalanced:** monsters give you a chance to react, and both endings can be won. It is still a hard game, and *Classic balance* in
  the settings brings the original's numbers back.

It is still the same game: the same stairwell, events, monsters and endings. The plus starts with version 1.1.0. Inside the
game the title stays *Extended Edition*.

<p align="center">
  <img src="tools/art_sources/screenshots/shot_0_scp173.png" width="49%" alt="SCP-173 on the stairs">
  <img src="tools/art_sources/screenshots/shot_1_entrance.png" width="49%" alt="The entrance of the stairwell">
  <img src="tools/art_sources/screenshots/shot_2_descent.png" width="49%" alt="Going down the stairwell">
  <img src="tools/art_sources/screenshots/shot_3_floor13.png" width="49%" alt="A floor deep in the stairwell">
</p>

**[⬇ Download the latest version (VPK)](https://github.com/davilkus-dev/scp087b-stairway-to-vita/releases/latest)**

## Features

- **The whole game:** the endless stairwell, every event and monster, both areas and both endings of
  Extended Edition v4.1.
- **Made for the Vita:** analog-stick movement and looking, 60 fps in Performance mode, or 30 fps in
  Battery saver mode for longer play.
- **Monsters animated by the GPU** (GPU skinning). The original did this work on the processor.
- **English and Russian**, including the Russian edition's texts, pictures and voice lines. The language follows your
  console, or you can pick one in the menu.
- **Sections and progress:** start in any section you have already reached. Your settings,
  unlocked sections and endings are saved automatically in the system's saved data.
- **Settings:** new or classic balance, brightness, display gamma, look sensitivity and inversion, volumes, intro skip.
- **A full e-manual** in English and Russian: open the game's LiveArea and choose *Manual*.
- New main menu music: *Endless Staircase* by Glenn Leroi.

## What you need

- A **PS Vita** that can run homebrew (HENkaku / Ensō, h-encore or HENlo).
- **VitaShell** to install the VPK.
- Some free space on the memory card.

Tested on a PS Vita Slim (PCH-2000). The PS Vita 1000 and the PS TV should work too, but have not
been tested yet. No plugins or system changes are needed: this is a normal, safe homebrew app.

## Install

1. Download the `.vpk` file from the
   [latest release](https://github.com/davilkus-dev/scp087b-stairway-to-vita/releases/latest).
2. Copy it to your Vita, for example to `ux0:data/`, with VitaShell's **USB** mode (press SELECT
   in VitaShell) or **FTP** mode.
3. In VitaShell, find the file, press **X** and confirm the installation.
4. Close VitaShell. The **SCP-087-B** bubble is on your home screen.

**Updating:** install the new VPK the same way, over the old one. Do not delete the old
bubble first: the Vita deletes your settings and progress together with it.

**Removing:** delete the bubble from the home screen (hold it, then *Delete*). Your settings and progress go with it.

## Questions and answers

**Is there a PS Vita port of SCP-087-B?**
Yes, this is it: a native PS Vita port of SCP-087-B Extended Edition, free to download as a VPK from the
[latest release](https://github.com/davilkus-dev/scp087b-stairway-to-vita/releases/latest). It is homebrew, so it is not on the PlayStation Store.

**Do I need the PC game or any extra files?**
No. Everything is in the VPK.

**Is this a remake?**
No. It is the original game's logic rewritten for the Vita, with its own rooms, events, monsters and sounds. It does not use Unity or an emulator.

**Can I finish it?**
Yes, both endings can be reached. The new balance is fairer than the original's; *Classic balance* in the settings brings the old numbers back.

**Does it run on the PS Vita 1000 and the PS TV?**
It should, but only the PS Vita Slim (PCH-2000) has been tested. Reports are welcome.

**Does it save my progress?**
It saves your settings, the sections you have reached and the endings you have seen. A run in progress is not saved yet.

**Is there multiplayer?**
Not yet.

**Is this SCP – Containment Breach?**
No. SCP-087-B is an earlier, much smaller game by the same author, Regalis: you walk down an endless, dark stairwell, and you are not alone.

## Controls

| Button | Action |
|---|---|
| Left stick or D-pad | Move |
| Right stick | Look around |
| L (hold) | Run (on PS TV also L3) |
| R or Cross (hold) | Press buttons in the world |
| START | Pause menu |
| Cross or Circle (as the system sets it) | Confirm, skip screens |

Skip the intro: hold the confirm button for 1 second or press it three times. The touchscreen works
in the menus, but you never need it.

Running drains your stamina. Listen carefully: sounds tell you more than your eyes do.

## Known issues

- Multiplayer of the original is not included.

Found something else? Please [open an issue](https://github.com/davilkus-dev/scp087b-stairway-to-vita/issues)
and say what happened and where. If you can, attach the log files from
`ux0:data/DAVG00087/` (`boot.log`, `platform.log`, `save.log`).

## Credits

- **SCP-087-B** (2012): Regalis (Joonas Rikkonen), [CC BY-SA 3.0](https://www.scpcbgame.com/scp-087-b.html)
- **SCP-087-B Extended Edition**: JackFastGame
- **Russian version** of the Extended Edition: Дмитрий Сазанов (audio translation, textures), Татьяна Низова (translation
  help), Олег Сиряк (sign texture fix); voices: Дмитрий Сазанов, Анатолий Кононов, Иван Бадиков, Вячеслав Калимулин
- **SCP: Containment Breach** ([source](https://github.com/Regalis11/scpcb)) by Joonas Rikkonen (Regalis) and
  contributors: sounds, textures and the radio model, some edited, CC BY-SA 3.0
- **PS Vita port**: Davilkus Games
- **Based on** ["SCP-087"](https://scp-wiki.wikidot.com/scp-087) by Zaeyde, from the SCP Wiki, CC BY-SA 3.0
- **Music**: Kevin MacLeod ([incompetech.com](https://incompetech.com)), *Gathering Darkness*, *Ice Demon*, *Giant Wyrm*,
  *Satiate* (strings) and *Your Call*, all edited (*Your Call*: radio filter and static),
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- **Main menu music**: Glenn Leroi, *SCP-087-B song (Endless Staircase) (extended version)*
  ([YouTube](https://www.youtube.com/@GlennLeroi))
- **Libraries**: vitaGL and vitaShaRK (Rinnegatamante), SoLoud (Jari Komppa), parts of Blitz3D
  (Blitz Research), Liberation Mono font, VitaSDK
- **Sign font**: Floor 173, © 2026 Davilkus Games, SIL Open Font License 1.1

## Licence

This port is released under
[Creative Commons Attribution-ShareAlike 4.0](LICENSE) (CC BY-SA 4.0), © Davilkus Games. The SCP
Foundation content and the material from SCP-087-B (2012) and SCP: Containment Breach are under CC BY-SA 3.0, Kevin
MacLeod's music under CC BY 4.0 and Glenn Leroi's track under CC BY-SA 3.0. Libraries and fonts keep their own licences: see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This is an unofficial, non-commercial fan project. It is not affiliated with or endorsed by the SCP
Wiki or Sony Interactive Entertainment. "PlayStation" and "PS Vita" are trademarks of Sony
Interactive Entertainment Inc.

## Русский

**SCP-087-B Extended Edition+ (Расширенное издание+) для PS Vita** — нативный порт фанатской хоррор-игры
SCP-087-B Extended Edition v4.1: та же бесконечная лестница, события, монстры и обе концовки, с
управлением и меню для Vita. Игра полностью на русском (тексты, надписи и голос); язык берётся из
настроек консоли или выбирается в меню.

**Почему «плюс»?** Восстановлено то, что было задумано в оригинале, но не работало или не было включено, и исправлено больше
десятка ошибок самой оригинальной игры, и переработан баланс: у вас есть время среагировать на монстров, и обе концовки можно
пройти. Игра всё ещё сложная, а *Классический баланс* в настройках возвращает числа оригинала. «Плюс» начинается с версии 1.1.0.
В самой игре название остаётся прежним.

**Установка:** нужна PS Vita с поддержкой homebrew (HENkaku / Ensō, h-encore или HENlo) и
VitaShell. Скачайте `.vpk` из [последнего релиза](https://github.com/davilkus-dev/scp087b-stairway-to-vita/releases/latest),
скопируйте его на Vita (например, в `ux0:data/`) через USB или FTP в VitaShell, выберите файл,
нажмите **X** и подтвердите установку. Обновление ставьте поверх старой версии и не удаляйте её
заранее: вместе с игрой Vita удаляет настройки и прогресс.

**Есть ли порт SCP-087-B на PS Vita?** Да, это он: бесплатный нативный порт SCP-087-B Extended Edition, один файл `.vpk`, версия для ПК
не нужна. Обе концовки можно пройти. Мультиплеера и сохранения посреди забега пока нет. Проверено на PS Vita Slim (PCH-2000).

**Управление:** левый стик или крестовина — ходьба, правый стик — обзор, L (удерживать) — бег,
R или Cross (удерживать) — нажать кнопку в мире, START — пауза.

**Авторы:**

- **SCP-087-B** (2012): Regalis (Joonas Rikkonen), [CC BY-SA 3.0](https://www.scpcbgame.com/scp-087-b.html)
- **SCP-087-B Extended Edition**: JackFastGame
- **Русская версия** Extended Edition: Дмитрий Сазанов (перевод аудио, текстуры), Татьяна Низова (помощь с переводом),
  Олег Сиряк (исправление текстуры таблички); озвучивание: Дмитрий Сазанов, Анатолий Кононов, Иван Бадиков,
  Вячеслав Калимулин
- **SCP: Containment Breach** ([исходный код](https://github.com/Regalis11/scpcb)), Joonas Rikkonen (Regalis) и другие
  участники проекта: звуки, текстуры и модель радио, часть с изменениями, CC BY-SA 3.0
- **По мотивам** [«SCP-087»](https://scp-wiki.wikidot.com/scp-087), автор Zaeyde, SCP Wiki, CC BY-SA 3.0
- **Музыка**: Kevin MacLeod ([incompetech.com](https://incompetech.com)), *Gathering Darkness*, *Ice Demon*, *Giant Wyrm*,
  *Satiate* (версия для струнных) и *Your Call*, все с изменениями (*Your Call*: фильтр радио и помехи),
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- **Музыка главного меню**: Glenn Leroi, *SCP-087-B song (Endless Staircase) (extended version)*
  ([YouTube](https://www.youtube.com/@GlennLeroi)), CC BY-SA 3.0
- **Шрифт табличек**: Floor 173, © 2026 Davilkus Games, SIL Open Font License 1.1

Об ошибках пишите в [issues](https://github.com/davilkus-dev/scp087b-stairway-to-vita/issues)
(можно на русском), по возможности приложите логи из `ux0:data/DAVG00087/`.

---

Developers: building, testing and the project's structure are described in
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).
