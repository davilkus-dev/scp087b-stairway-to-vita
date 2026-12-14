#!/usr/bin/env python3
"""Build and run the host differential test of the collision and entity maths (standard library only).

    python3 tests/blitz_audit/run_collision_audit.py [--compiler g++] [--keep DIR]

It copies the unmodified Blitz3D sources it needs from reference/blitz3d/blitz3d/ into a temporary folder (reference/
itself is only read), puts tests/blitz_audit/shim/std.h next to them in place of the DirectX-dependent std.h, extracts
the collision part of world.cpp by line markers, compiles those with the port's src/engine/collision, src/engine/scene
and src/core/b3d_geom.h, and runs tests/blitz_audit/collision_diff.cpp: the same random scenes go to both and every
number is compared bit for bit. A throwaway report tool, not part of the game build or of the unittest suite."""

import argparse
import hashlib
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
REF = ROOT / "reference" / "blitz3d" / "blitz3d"
HERE = pathlib.Path(__file__).resolve().parent
COPIES = ["geom.h", "geom.cpp", "entity.h", "entity.cpp", "object.h", "object.cpp", "animator.h", "animator.cpp",
          "animation.h", "animation.cpp", "collision.h", "collision.cpp", "meshcollider.h", "meshcollider.cpp",
          "frustum.h", "frustum.cpp"]
PORT = ["engine/collision/collision.cpp", "engine/collision/mesh_collider.cpp", "engine/collision/world.cpp",
        "engine/scene/scene.cpp", "engine/scene/brush.cpp", "engine/scene/camera.cpp", "engine/scene/frustum.cpp",
        "engine/anim/anim_instance.cpp", "engine/anim/skin_model.cpp", "engine/assets/mesh_entry.cpp"]


def world_part():
    lines = (REF / "world.cpp").read_text(encoding="latin-1").splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("static vector<Object*> _enabled,_visible;"))
    old = next(i for i, l in enumerate(lines) if l.strip() == "/*" and "OLD VERSION" in lines[i + 2])
    update = next(i for i, l in enumerate(lines) if l.startswith("void World::update("))
    render = next(i for i, l in enumerate(lines) if l.startswith("/****************************** Render"))
    return "\n".join(lines[start:old] + lines[update:render]) + "\n"


def bb_extract():
    """The entity commands of bbblitz3d.cpp, as written: EntityParent, the EntityX..EntityRoll block, the TForm and Delta
    commands, EntityDistance and the transformation block up to AlignToVector."""
    lines = (ROOT / "reference" / "blitz3d" / "bbruntime" / "bbblitz3d.cpp").read_text(encoding="latin-1").splitlines()

    def find(prefix):
        return next(i for i, l in enumerate(lines) if l.startswith(prefix))

    parts = [(find("void  bbEntityParent("), find("int  bbCountChildren(")),
             (find("float  bbEntityX("), find("float  bbGetMatElement(")),
             (find("void  bbTFormPoint("), find("void  bbResetEntity(")),
             (find("float  bbEntityDistance("), find("void  bbNameEntity("))]
    return "\n".join("\n".join(lines[a:b]) for a, b in parts) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", default="g++")
    ap.add_argument("--keep", default=None)
    ap.add_argument("--nan-skip", action="store_true",
                    help="control run: change the one comparison of Collision::triangleCollide the way the port does "
                         "(D-139: `!(x < 0)` for `x >= 0`) in the temporary COPY of collision.cpp")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(args.keep) if args.keep else pathlib.Path(tmp)
        out.mkdir(parents=True, exist_ok=True)
        bl = out / "bl"
        bl.mkdir(exist_ok=True)
        for name in COPIES:
            shutil.copyfile(REF / name, bl / name)
            assert hashlib.sha256((REF / name).read_bytes()).digest() == hashlib.sha256((bl / name).read_bytes()).digest()  # unmodified copy
        for name in ("std.h", "stats.h", "world_decl.h"):
            shutil.copyfile(HERE / "shim" / name, bl / name)
        if args.nan_skip:
            text = (bl / "collision.cpp").read_text(encoding="latin-1")
            marker = text.index("// NEW VERSION")
            old = "if( p.n.dot( line.d )>=0 ) return false;"
            at = text.index(old, marker)
            text = text[:at] + "if( !( p.n.dot( line.d )<0 ) ) return false;" + text[at + len(old):]
            (bl / "collision.cpp").write_text(text, encoding="latin-1")
            print("control run: patched the copy of collision.cpp at char", at)
        (bl / "world_part.cpp").write_text('#include "std.h"\n#include "world_decl.h"\n#include "collision.h"\n'
                                           'extern float stats3d[10];\n' + world_part(), encoding="latin-1")
        (bl / "bb_extract.inc").write_text(bb_extract(), encoding="latin-1")
        flags = ["-std=c++17", "-O1", "-ffp-contract=off", "-fno-fast-math", "-w", "-I", str(bl), "-I", str(ROOT / "src")]
        exe = out / "collision_diff"
        srcs = [str(bl / n) for n in ("geom.cpp", "entity.cpp", "object.cpp", "animator.cpp", "animation.cpp", "collision.cpp",
                                      "meshcollider.cpp", "frustum.cpp", "world_part.cpp")]
        srcs += [str(ROOT / "src" / p) for p in PORT]
        subprocess.run([args.compiler] + flags + [str(HERE / "collision_diff.cpp")] + srcs + ["-o", str(exe)], check=True)
        exe2 = out / "entity_diff"
        core = [str(bl / n) for n in ("geom.cpp", "entity.cpp", "object.cpp", "animator.cpp", "animation.cpp", "collision.cpp")]
        srcs2 = core + [str(ROOT / "src" / p) for p in PORT if "collision/" not in p]
        subprocess.run([args.compiler] + flags + [str(HERE / "entity_diff.cpp")] + srcs2 + ["-o", str(exe2)], check=True)
        rc = subprocess.run([str(exe)]).returncode
        rc2 = subprocess.run([str(exe2)]).returncode
        sys.exit(rc or rc2)


if __name__ == "__main__":
    main()
