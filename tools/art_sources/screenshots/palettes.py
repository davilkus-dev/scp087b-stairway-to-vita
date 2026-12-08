#!/usr/bin/env python3
"""Bone palettes of GFX/npc/mental.b3d, as the original poses it, for the web port's GLB of the same model (M7 step 7.5, D-158).

The poses come from this repository's Blitz-exact evaluator (tests/skin_pose.py: the rules of D-140, verified on the Vita), run on
the model as tools/assets converts it from reference/ (read only). The web port's GLB is the same mesh, de-indexed and mirrored in z:
GLB corner k is b3d triangle k // 3, corner (2, 1, 0)[k % 3], z negated; every vertex has one bone, and each GLB joint maps to one
b3d bone object. Both facts are checked here (the script stops if they do not hold). A palette entry is that object's
`world * inverse bind` conjugated by the z mirror, as a column-major 4x4 matrix: what render_scenes.js hands to the web port's
renderer instead of its own rig's pose.

Usage (from the repository root):  python3 tools/art_sources/screenshots/palettes.py <web port mental GLB> <out.json> <frame> ...
"""
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import cli, mesh, plan  # noqa: E402
import mesh_reader  # noqa: E402
import skin_pose  # noqa: E402

MIRROR = (1, 1, -1)
CORNER = (2, 1, 0)


def load_b3d():
    data = (plan.GAME_DIR / 'GFX/npc/mental.b3d').read_bytes()
    r = mesh.convert_bytes(data, 'GFX/npc/mental.b3d', 'LoadAnimMesh', frozenset(), frozenset(cli._media_files(plan.GAME_DIR)))
    return mesh_reader.read_entry(r['data'], (r['meta0'], r['meta1']), frozenset())


def load_glb(path):
    b = Path(path).read_bytes()
    jl = struct.unpack_from('<I', b, 12)[0]
    doc = json.loads(b[20:20 + jl])
    binoff = 20 + jl + 8

    def acc(i):
        a = doc['accessors'][i]
        v = doc['bufferViews'][a['bufferView']]
        n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        fmt = {5126: 'f', 5123: 'H', 5121: 'B', 5125: 'I'}[a['componentType']]
        off = binoff + v.get('byteOffset', 0) + a.get('byteOffset', 0)
        stride = v.get('byteStride', n * struct.calcsize(fmt))
        return [struct.unpack_from('<' + fmt * n, b, off + k * stride) for k in range(a['count'])]

    prim = doc['meshes'][0]['primitives'][0]
    at = prim['attributes']
    return doc, acc(at['POSITION']), acc(at['JOINTS_0']), acc(at['WEIGHTS_0'])


def joint_map(m, P, J, W):
    surf = m['surfaces'][0]
    corners = [x for t in surf['indices'] for x in (t if isinstance(t, (tuple, list)) else (t,))]
    if len(corners) != len(P):
        raise SystemExit(f'corner count {len(corners)} != GLB vertices {len(P)}')
    jmap = {}
    for k, q in enumerate(P):
        t, c = divmod(k, 3)
        v = corners[t * 3 + CORNER[c]]
        p = surf['positions'][v]
        if abs(p[0] - q[0]) + abs(p[1] - q[1]) + abs(-p[2] - q[2]) > 1e-3:
            raise SystemExit(f'GLB vertex {k} is not b3d vertex {v} mirrored')
        if sum(1 for w in W[k] if w > 1e-6) != 1:
            raise SystemExit(f'GLB vertex {k} has more than one bone')
        j = J[k][max(range(4), key=lambda i: W[k][i])]
        if jmap.setdefault(j, surf['bones'][v][0]) != surf['bones'][v][0]:
            raise SystemExit(f'GLB joint {j} maps to two b3d bones')
    return jmap


def palette(m, jmap, joints, frame):
    skin = m['skin']
    world = skin_pose.pose_nodes(m, skin_pose.set_anim_time(frame, 305))
    out = []
    for j in range(joints):
        o = skin['objects'][jmap[j]]
        basis, tr = skin_pose.t_mul(world[o['node']], (o['inverse'][0:3], o['inverse'][3]))
        col = []
        for c in range(3):   # Blitz basis vectors are the columns (geom.h mat_vec)
            col += [basis[c][r] * MIRROR[r] * MIRROR[c] for r in range(3)] + [0]
        col += [tr[r] * MIRROR[r] for r in range(3)] + [1]
        out.append(col)
    return out


if __name__ == '__main__':
    glb, target, frames = sys.argv[1], sys.argv[2], [float(f) for f in sys.argv[3:]]
    m = load_b3d()
    doc, P, J, W = load_glb(glb)
    jmap = joint_map(m, P, J, W)
    joints = len(doc['skins'][0]['joints'])
    Path(target).write_text(json.dumps({f'{f:.1f}': palette(m, jmap, joints, f) for f in frames}))
    print(f'{target}: {len(frames)} frames, {joints} joints, every GLB corner and joint matched')
