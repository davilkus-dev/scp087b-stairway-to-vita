#!/usr/bin/env python3
"""Independent twin of SCP-087-B's map generation, made by INTERPRETING the original game.bb / server.bb text.

    python3 tests/generation_twin.py <seed:int> <section>        # section: upper | lower | second

The BASIC is never copied here: the selected line ranges of reference/original/scp087b-ee-v4.1/source/{game,server}.bb
are read at run time (Windows-1252, CRLF) and executed by tests/bb_interp.py with Blitz3D semantics. The dump is the
contract with the C++ side (see generate() for the exact line format). Host tool only; nothing here ran on a PS Vita.

Evaluation order of sibling operands follows the x86 back end by default (see bb_interp's docstring); pass
eval_order="ltr" / --eval-order ltr for plain left to right, and for_bound_once / --for-bound once for the reading
"a For upper bound is evaluated once" (the compiler evaluates it on every check, stmtnode.cpp:350).
"""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_fixes_3  # noqa: E402
import bb_fixes_6  # noqa: E402
from bb_interp import Interp  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIR = ROOT / "reference/original/scp087b-ee-v4.1/source"

# (file, first line, last line, text the first line must start with) in the order the compiler sees them: server.bb is
# included at game.bb:26. These are declarations, constants, the call sites (game.bb:707,715-721,847) and the functions.
SEGMENTS = (
    ("game.bb", 23, 24, "Global MapString$"),
    ("server.bb", 4, 6, "Const GAME_SOLO"),
    ("server.bb", 25, 27, "Global flooramount = 210"),
    ("server.bb", 40, 40, "Global Server%"),
    ("game.bb", 50, 51, "Global area$"),
    ("game.bb", 392, 393, "Global font1"),
    ("game.bb", 395, 400, "Const hit_map"),
    ("game.bb", 444, 470, "Type ENEMIES"),
    ("game.bb", 493, 493, "Dim FloorNumberTexture"),
    ("game.bb", 499, 501, "Global sign"),
    ("game.bb", 507, 514, "Const ACT_STEPS"),
    ("game.bb", 631, 635, "Dim GlimpseTextures"),
    ("game.bb", 707, 707, "Global AmbientTimer"),
    ("game.bb", 715, 721, "If PlayState <> GAME_CLIENT"),
    ("game.bb", 847, 847, "Global MatchTimer"),
    ("game.bb", 1870, 1880, "Function min#"),
    ("game.bb", 2042, 2119, "Function CreateFloor.FLOORS(mesh, floornum)"),
    ("game.bb", 2129, 2135, "Function CreateGlimpse.GLIMPSES("),
    ("game.bb", 2157, 2182, "Function CreateGlimpses()"),
    ("game.bb", 2219, 2797, "Function CreateMap(floors)"),
)
# The statements run after SeedRnd, in this order (game.bb:707, 715-721, 847); everything before them is set-up.
SEEDED_LINES = {("game.bb", n) for n in (707, *range(715, 722), 847)}

SECTIONS = {  # game.bb:50-51: options.ini area / sector
    "upper": ("The First", "Upper"),
    "lower": ("The First", "Lower"),
    "second": ("The Second", "Upper"),
}
FLOORS_DUMPED = 211  # flooramount + 1 (server.bb:25-27: Dim FloorActions(flooramount))

_OPTIONS = {}
_CACHE = {}


def load_source_lines():
    files = {}
    out = []
    for name, first, last, expect in SEGMENTS:
        if name not in files:
            source = (SOURCE_DIR / name).read_bytes().decode("cp1252").replace("\r", "").split("\n")
            files[name] = bb_fixes_6.apply(name, bb_fixes_3.apply(name, source))
        lines = files[name]
        if not lines[first - 1].startswith(expect):
            raise RuntimeError(f"{name}:{first} is not '{expect}...' (the original source changed?)")
        out.extend((name, n, lines[n - 1]) for n in range(first, last + 1))
    return out


def _ini_string(_file, _section, parameter):
    # GetINIString (game.bb:5564) reads options.ini; the driver answers area / sector from the chosen section.
    return _OPTIONS.get(parameter.lower(), "")


def _interp(eval_order, for_bound_once):
    key = (eval_order, for_bound_once)
    if key not in _CACHE:
        _CACHE[key] = Interp(load_source_lines(), extra_builtins=[("$GetINIString$file$section$parameter", _ini_string)],
                             eval_order=eval_order, for_bound_once=for_bound_once)
    return _CACHE[key]


def generate(seed, section, eval_order="x86", for_bound_once=False):
    """Return the dump for `seed` and `section` as text. Lines, separated by single spaces, '\\n' line ends:

        seed=<seed> section=<section>
        ambient_timer=<n>              AmbientTimer = Rand(500,2000)        (game.bb:707)
        match_timer=<n>                MatchTimer = Rand(15600,30000)       (game.bb:847)
        rng_after_map=<state>          RNG state right after CreateMap returned
        rng_after_glimpses=<state>     right after CreateGlimpses (equal to rng_after_map when it was not called)
        rng_final=<state>              after MatchTimer
        act <i> <FloorActions(i)> <FloorTimer(i)>        for i in 0..210
        floor <floornum> <room> <signhex>                one per CreateFloor call, in call order; room = mesh file name
                                                         lower-cased with '/'; signhex = hex of the sign text, '-' if
                                                         CreateFloor returned before drawing it
        glimpse <x> <y> <z> <tex>                        one per CreateGlimpse call; x y z are %.9g of the float32
                                                         arguments, tex the index k of GlimpseTextures(k)
        mapstring <MapString>
    """
    if section not in SECTIONS:
        raise ValueError(f"section must be one of {sorted(SECTIONS)}")
    area, sector = SECTIONS[section]
    it = _interp(eval_order, for_bound_once)
    it.reset()
    _OPTIONS.clear()
    _OPTIONS.update(area=area, sector=sector)

    floors, glimpses, rng = [], [], {}
    textures = None

    def before_floor(args):
        mesh, floornum = args
        name = it.handle_name(mesh)
        if name is None:
            raise RuntimeError(f"CreateFloor({mesh}, {floornum}): the mesh handle was not made by LoadMesh")
        floors.append([floornum, name.lower().replace("\\", "/"), len(it.rt.text_log)])

    def after_floor(_args, _result):
        rec = floors[-1]
        texts = it.rt.text_log[rec[2]:]
        if not texts:
            rec[2] = "-"
        elif not texts[-1]:
            raise RuntimeError(f"CreateFloor({rec[0]}) drew an empty sign text")
        else:
            rec[2] = texts[-1].encode("latin-1").hex()

    def before_glimpse(args):
        nx, ny, nz, texture = args
        glimpses.append((nx, ny, nz, textures.index(texture)))

    def after_map(_args, _result):
        rng["after_map"] = it.rng

    def after_glimpses(_args, _result):
        rng["after_glimpses"] = it.rng

    # set-up: declarations and constants (no RNG), then game state
    it.run_main(lambda f, n: (f, n) not in SEEDED_LINES)
    it.set_global("PlayState", it.get_global("GAME_SOLO"))
    textures = it.get_array("GlimpseTextures")[:4]  # the four handles LoadTexture returned for glimpse1..4.png
    it.hook("CreateFloor", before_floor, after_floor)
    it.hook("CreateGlimpse", before_glimpse)
    it.hook("CreateMap", None, after_map)
    it.hook("CreateGlimpses", None, after_glimpses)
    it.seed_rnd(seed)
    it.run_main(lambda f, n: (f, n) in SEEDED_LINES)
    rng.setdefault("after_glimpses", rng["after_map"])

    actions, timers = it.get_array("FloorActions"), it.get_array("FloorTimer")
    out = [f"seed={seed} section={section}",
           f"ambient_timer={it.get_global('AmbientTimer')}",
           f"match_timer={it.get_global('MatchTimer')}",
           f"rng_after_map={rng['after_map']}",
           f"rng_after_glimpses={rng['after_glimpses']}",
           f"rng_final={it.rng}"]
    out += [f"act {i} {actions[i]} {timers[i]}" for i in range(FLOORS_DUMPED)]
    out += [f"floor {num} {room} {sign}" for num, room, sign in floors]
    out += ["glimpse %.9g %.9g %.9g %d" % g for g in glimpses]
    out.append("mapstring " + it.get_global("MapString"))
    return "\n".join(out) + "\n"


def explain_order(eval_order="x86"):
    """The sites where the evaluation order was decided by the tile model (list of dicts)."""
    return list(_interp(eval_order, False).order_log)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("seed", type=int)
    ap.add_argument("section", choices=sorted(SECTIONS))
    ap.add_argument("--eval-order", choices=("x86", "ltr"), default="x86")
    ap.add_argument("--for-bound", choices=("each", "once"), default="each")
    ap.add_argument("--explain-order", action="store_true", help="also print the operand-order decisions (stderr)")
    args = ap.parse_args(argv)
    text = generate(args.seed, args.section, args.eval_order, args.for_bound == "once")
    sys.stdout.write(text)
    if args.explain_order:
        for site in explain_order(args.eval_order):
            print(site, file=sys.stderr)


if __name__ == "__main__":
    main()
