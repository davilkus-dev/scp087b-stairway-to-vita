"""M3 step 3.6 item 8 and M4 step 4.2 (D-140): are the logos of ``GFX/scp.jpg`` (loading) and ``GFX/scpdone.jpg`` (done), in
English and in the Russian overlay, pixel-identical outside the label lines? They are not (JPEG noise only), the owner accepted
that, and the English ``scp.jpg`` ships as the one logo of both screens in both languages. Standard library + Pillow, reads
``reference/original`` only. ``python3 tests/logo_report.py [out_dir]`` prints the numbers and writes ``side_<lang>.png`` (the
two images next to each other) and ``diff_<lang>_x25.png`` (the absolute difference times 25) into ``out_dir`` (default
``build/d138``).
"""
import math
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ORIGINAL = ROOT / 'reference/original'
LANGUAGES = {'en': 'scp087b-ee-v4.1', 'ru': 'scp087b-ee-v4.1-ru-overlay'}
COVER_TOP = 344          # the converter covers the prompt line of scpdone.jpg from this row (textures.PROMPT_COVERS)


def load_pair(lang):
    base = ORIGINAL / LANGUAGES[lang] / 'GFX'
    return Image.open(base / 'scp.jpg').convert('RGB'), Image.open(base / 'scpdone.jpg').convert('RGB')


def load_logo(lang, name):
    return Image.open(ORIGINAL / LANGUAGES[lang] / 'GFX' / name).convert('RGB')


def compare(lang):
    """Numbers for rows 0..COVER_TOP - 1 (everything above the label rectangle) of scp.jpg and scpdone.jpg of one language."""
    return compare_images(*load_pair(lang))


def compare_shipped(lang):
    """The shipped logo (the English scp.jpg) against what the player of ``lang`` used to see: that language's scp.jpg."""
    return compare_images(load_logo('en', 'scp.jpg'), load_logo(lang, 'scp.jpg'))


def file_sizes():
    """Bytes of the four files, by (language, name): the English scp.jpg is the largest (the least JPEG noise)."""
    return {(lang, name): (ORIGINAL / LANGUAGES[lang] / 'GFX' / name).stat().st_size
            for lang in LANGUAGES for name in ('scp.jpg', 'scpdone.jpg')}


def compare_images(a, b):
    pa, pb = a.load(), b.load()
    width, _ = a.size
    differing = peak = squares = 0
    rows = set()
    for y in range(COVER_TOP):
        for x in range(width):
            d = max(abs(pa[x, y][i] - pb[x, y][i]) for i in range(3))
            if d:
                differing += 1
                rows.add(y)
            peak = max(peak, d)
            squares += sum((pa[x, y][i] - pb[x, y][i]) ** 2 for i in range(3))
    mse = squares / (width * COVER_TOP * 3)
    return {'size': a.size, 'sizes_equal': a.size == b.size, 'pixels': width * COVER_TOP, 'differing': differing,
            'max_difference': peak, 'psnr_db': 10 * math.log10(255 * 255 / mse) if mse else float('inf'),
            'first_row': min(rows) if rows else None, 'last_row': max(rows) if rows else None}


def write_pictures(lang, out_dir):
    a, b = load_pair(lang)
    pa, pb = a.load(), b.load()
    side = Image.new('RGB', (a.width * 2 + 8, a.height), (60, 0, 60))
    side.paste(a, (0, 0))
    side.paste(b, (a.width + 8, 0))
    diff = Image.new('RGB', a.size)
    pd = diff.load()
    for y in range(a.height):
        for x in range(a.width):
            d = max(abs(pa[x, y][i] - pb[x, y][i]) for i in range(3))
            pd[x, y] = (min(255, d * 25),) * 3
    out_dir.mkdir(parents=True, exist_ok=True)
    side.save(out_dir / f'side_{lang}.png')
    diff.save(out_dir / f'diff_{lang}_x25.png')


def main(argv):
    out_dir = Path(argv[1]) if len(argv) > 1 else ROOT / 'build/d138'
    for lang in LANGUAGES:
        r = compare(lang)
        print(f"{lang}: rows 0..{COVER_TOP - 1}: {r['differing']} of {r['pixels']} pixels differ "
              f"(rows {r['first_row']}..{r['last_row']}), max difference {r['max_difference']}, PSNR {r['psnr_db']:.1f} dB")
        write_pictures(lang, out_dir)
    for lang in LANGUAGES:
        r = compare_shipped(lang)
        print(f"shipped logo (en scp.jpg) against the {lang} scp.jpg: {r['differing']} of {r['pixels']} pixels differ, "
              f"max difference {r['max_difference']}, PSNR {r['psnr_db']:.1f} dB")
    print('file sizes:', ', '.join(f'{lang} {name} {size}' for (lang, name), size in file_sizes().items()))
    print(f'pictures in {out_dir}')


if __name__ == '__main__':
    main(sys.argv)
