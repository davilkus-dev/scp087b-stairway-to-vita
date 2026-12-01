> Historical comparison of the supplied EN/RU originals. Staging paths below refer to the earlier source-study workspace. The current converted asset map is `public/assets/manifest.json`.

# Exact EN / RU asset comparison

All comparisons remove only the ZIP root-directory name. Paths, case, original bytes, and SHA-256 identities are preserved in `audit/manifest.json` and `audit/inventory.json`.

## Counts

| Result | Count |
| --- | ---: |
| EN file entries | 248 |
| RU file entries | 249 |
| Same-path identical files | 213 |
| Same-path changed images | 15 |
| Same-path changed audio | 20 |
| RU-only files | 1 |
| Distinct physical payloads after global byte deduplication | 281 |

## Changed images

Every pair below also has different decoded RGBA pixels. All original image dimensions match between locales.

| Original logical path | Dimensions | EN bytes | RU bytes |
| --- | --- | ---: | ---: |
| `GFX/intro1.jpg` | 1920 × 1080 | 485,384 | 564,374 |
| `GFX/intro2.jpg` | 1920 × 1080 | 233,918 | 907,015 |
| `GFX/intro3.jpg` | 1920 × 1080 | 196,140 | 826,169 |
| `GFX/intro4.jpg` | 1920 × 1080 | 130,809 | 765,403 |
| `GFX/intro5.jpg` | 1920 × 1080 | 68,876 | 632,497 |
| `GFX/launcher.jpg` | 640 × 480 | 41,681 | 49,765 |
| `GFX/launcher_a1.png` | 640 × 480 | 304,876 | 232,241 |
| `GFX/launcher_a1_s1.png` | 640 × 480 | 307,542 | 243,426 |
| `GFX/launcher_a1_s2.png` | 640 × 480 | 307,526 | 243,183 |
| `GFX/launcher_a2.png` | 640 × 480 | 320,023 | 237,061 |
| `GFX/launcher_s1.png` | 640 × 480 | 194,248 | 238,307 |
| `GFX/launcher_s2.png` | 640 × 480 | 194,107 | 238,114 |
| `GFX/map/label.jpg` | 512 × 512 | 231,247 | 109,435 |
| `GFX/scp.jpg` | 640 × 480 | 45,097 | 27,295 |
| `GFX/scpdone.jpg` | 640 × 480 | 33,651 | 30,736 |

## Changed audio

All pairs contain different decoded audio, not merely different container metadata. Durations below are seconds. Common-rate PCM hashes are retained in `audit/localized-audio-comparison.json`.

| Original logical path | EN seconds | RU seconds | EN bytes | RU bytes |
| --- | ---: | ---: | ---: | ---: |
| `SFX/Ambients/ambient21.ogg` | 2.312 | 4.011 | 10,281 | 26,409 |
| `SFX/Ambients/ambient31.ogg` | 4.576 | 5.000 | 57,607 | 30,588 |
| `SFX/Events/crush1.ogg` | 18.790 | 18.790 | 314,288 | 302,148 |
| `SFX/Events/light.ogg` | 7.378 | 7.003 | 127,463 | 121,231 |
| `SFX/Monsters/behind.ogg` | 3.170 | 3.002 | 28,294 | 44,750 |
| `SFX/Monsters/dontgoleft.ogg` | 3.613 | 4.400 | 60,647 | 72,172 |
| `SFX/Monsters/dontlook.ogg` | 11.215 | 11.776 | 66,550 | 134,972 |
| `SFX/Monsters/dontlook_reverb.ogg` | 11.215 | 11.776 | 103,069 | 174,544 |
| `SFX/Monsters/goright.ogg` | 5.248 | 4.801 | 101,475 | 80,059 |
| `SFX/Monsters/no.ogg` | 1.794 | 1.743 | 18,505 | 35,966 |
| `SFX/Monsters/wait.ogg` | 2.492 | 2.401 | 42,110 | 35,547 |
| `SFX/Monsters/youarebrave.ogg` | 13.595 | 14.003 | 183,765 | 189,198 |
| `SFX/Monsters/youwillstayforever.ogg` | 13.886 | 14.014 | 251,610 | 192,585 |
| `SFX/Radio/radio1.ogg` | 6.243 | 6.396 | 135,158 | 83,326 |
| `SFX/Radio/radio2.ogg` | 5.337 | 4.052 | 116,559 | 66,560 |
| `SFX/Radio/radio3.ogg` | 8.803 | 5.135 | 370,981 | 83,610 |
| `SFX/Radio/radio5.ogg` | 6.461 | 5.502 | 126,852 | 90,633 |
| `SFX/Radio/radioEnding.ogg` | 38.469 | 38.282 | 647,496 | 482,075 |
| `SFX/intro1.ogg` | 36.386 | 39.001 | 571,134 | 625,721 |
| `SFX/intro2.ogg` | 23.288 | 23.288 | 372,868 | 386,309 |

## Identical media

All 64 model paths, all four source files, all eight music files under `SFX/Music/`, all 16 player step/run files, and all other files not listed above are byte-identical when present in both releases. In particular, `SFX/Radio/radio4.ogg` and `SFX/Radio/radioMusic.ogg` are shared. Do not create RU copies simply because an audio file is under Radio or Ambients.

## Different filenames with identical bytes

Each pair below is also identical between releases. Only the first canonical payload is stored; both logical names remain valid through the manifest.

| Stored canonical logical name | Alias logical name |
| --- | --- |
| `GFX/concretefloor.jpg` | `GFX/concretewall.jpg` |
| `GFX/concretefloor_a2.jpg` | `GFX/concretewall_a2.jpg` |
| `GFX/map/Spinnen_Bein_tex_COLOR_.jpg` | `GFX/map/Spinnen_Bein_tex_COLOR_.png` |

## RU-only file

`Инфо.txt` is retained at `originals/locales/ru/Инфо.txt`. It identifies the localization contributors and says that voices/textures were translated, while in-game text such as buttons was not.

## Dynamic resolution

Resolve original logical path + requested locale through `audit/manifest.json`. Identical paths map to the same physical file. Changed paths map to the corresponding locale folder. The future runtime manifest will additionally select the image/audio encoding and converted asset URL.

No original payload was re-encoded, renamed internally, or deleted during deduplicated staging. Models that need parser normalization are only normalized in memory by the offline validator.
