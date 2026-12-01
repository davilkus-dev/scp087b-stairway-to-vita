# Liberation Mono (font source)

Source font for the HUD and launcher text that the original game asked for as `GFX\Courier.ttf`
(a file the original never shipped). Approved by the owner on 2026-12-01 (D-103, plan P-03).

| | |
|---|---|
| Font | Liberation Mono Regular |
| Version | Liberation Fonts 2.1.5 (Debian package `fonts-liberation2` 1:2.1.5-3) |
| Upstream | https://github.com/liberationfonts/liberation-fonts |
| Licence | SIL Open Font License 1.1, full text in `COPYRIGHT-and-OFL.txt` |
| SHA-256 of `LiberationMono-Regular.ttf` | `395fa5ab8d40c8eba390ced528744ea75a7f69aabf3e68b6f925ca0e39a27370` |

Used offline only: the future font tool bakes it (antialiased, at 18 px for the HUD and 16 px for
the launcher-style texts) into a bitmap atlas with metrics (D-103). The TTF is not packaged in the
VPK. Redistributing the font requires keeping this licence file next to it. The font name
"Liberation" is a Reserved Font Name: do not ship a modified font under that name.
