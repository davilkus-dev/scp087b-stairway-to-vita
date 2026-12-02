"""Test-only pose evaluator for skinned ``mesh`` entries (docs/ASSETS.md, "Skinned mesh").

Writes out, in Python doubles, the sampling and skinning rules the engine will have to port,
straight from the Blitz3D source (file:line at each rule). It shares no code with
``tools/assets/mesh.py``: it reads the decoded entry from ``tests/mesh_reader.py``. It is the
reference the bounding-box report is made with, and what a later independent implementation
(the engine) is compared against. Doubles, not float32: results can differ from the
original's by float rounding (about 1e-6 relative).
"""
import bisect
import math

EPSILON = 1e-6                                   # geom.h:17


def quat_dot(a, b):                              # geom.h:209-211, quats are (w, x, y, z)
    return a[1] * b[1] + a[2] * b[2] + a[3] * b[3] + a[0] * b[0]


def quat_slerp(a, b, t):                         # geom.h:221-232 ``Quat::slerpTo``
    q = b
    d = quat_dot(a, b)
    ca = 1 - t
    if d < 0:
        q = tuple(-x for x in b)
        d = -d
    if d < 1 - EPSILON:
        om = math.acos(d)
        si = math.sin(om)
        t = math.sin(t * om) / si
        ca = math.sin(ca * om) / si
    return tuple(a[n] * ca + q[n] * t for n in range(4))


def quat_normalized(q):                          # geom.h:218-220
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q)


def sample_track(track, time, rotation):
    """animation.cpp:22-48 ``getLinearValue`` / ``getSlerpValue``. ``track`` = [(frame, values)]
    sorted by frame (``map<int,Quat>``); ``next = upper_bound((int)time)``: before the first key
    the first value, after the last key the last value, between two keys the interpolation with
    ``delta = (time - curr.frame) / (next.frame - curr.frame)`` using the float ``time``."""
    frames = [f for f, _ in track]
    i = bisect.bisect_right(frames, int(time))   # (int)time truncates toward zero
    if i == 0:
        return track[0][1]
    if i == len(track):
        return track[-1][1]
    (f0, v0), (f1, v1) = track[i - 1], track[i]
    delta = (time - f0) / (f1 - f0)
    if rotation:
        return quat_slerp(v0, v1, delta)
    return tuple((v1[n] - v0[n]) * delta + v0[n] for n in range(3))


def set_anim_time(time, frames):
    """animator.cpp:137-154 ``setAnimTime``: ``_time = fmod(time, seq_len)``, then a negative
    result gets ``seq_len`` added."""
    t = math.fmod(time, frames)
    return t + frames if t < 0 else t


# ---- matrices: Blitz's Matrix holds the images of the X, Y, Z axes in i, j, k (geom.h:262-263)
def mat_from_quat(q):                            # geom.h:264-271
    w, x, y, z = q
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    return ((1 - 2 * (yy + zz), 2 * (xy - wz), 2 * (xz + wy)),
            (2 * (xy + wz), 1 - 2 * (xx + zz), 2 * (yz - wx)),
            (2 * (xz - wy), 2 * (yz + wx), 1 - 2 * (xx + yy)))


def mat_vec(m, v):                               # geom.h:317-319
    i, j, k = m
    return tuple(i[n] * v[0] + j[n] * v[1] + k[n] * v[2] for n in range(3))


def mat_mul(a, b):                               # geom.h:320-326
    return tuple(mat_vec(a, col) for col in b)


def t_mul(a, b):                                 # geom.h:427-430
    return (mat_mul(a[0], b[0]), tuple(x + y for x, y in zip(mat_vec(a[0], b[1]), a[1])))


def t_vec(t, v):                                 # geom.h:410-412
    return tuple(x + y for x, y in zip(mat_vec(t[0], v), t[1]))


def local_tform(pos, scl, rot):                  # entity.cpp:75-85
    m = mat_from_quat(rot)
    return (tuple(tuple(c * s for c in row) for row, s in zip(m, scl)), pos)


def pose_nodes(mesh, time):
    """World transform of every node of the entry at animation ``time`` (already reduced with
    ``set_anim_time``). Objects with a track of a kind take the sampled value for that kind
    (animator.cpp:82-99 ``updateAnim``: a kind without keys leaves the node's own value);
    rotations are normalised (entity.cpp:145-148). ``time=None`` is the rest pose as loaded."""
    skin = mesh['skin']
    by_node = {o['node']: o for o in skin['objects']}
    world = []
    for i, n in enumerate(mesh['nodes']):
        pos, scl, rot = n['pos'], n['scale'], n['rot']
        o = by_node.get(i)
        if o is not None and time is not None:
            if o['pos']:
                pos = sample_track(o['pos'], time, False)
            if o['scl']:
                scl = sample_track(o['scl'], time, False)
            if o['rot']:
                rot = quat_normalized(sample_track(o['rot'], time, True))
        loc = local_tform(pos, scl, rot)
        world.append(loc if n['parent'] < 0 else t_mul(world[n['parent']], loc))
    return world


def skin_vertices(mesh, time):
    """Skinned positions of every vertex (all surfaces, in order) at ``time``, as the original
    makes them (surface.cpp:127-148 ``getMesh(bones)``, meshmodel.cpp:239-247): every animator
    object k has the matrix ``world_k * inverse_bind_k``; a vertex with no bone uses object 0
    (the mesh), one bone uses that object's matrix alone (its weight is not read), two or more
    add ``matrix * position * weight`` over the kept slots (weights u8 / 255)."""
    skin = mesh['skin']
    world = pose_nodes(mesh, time)
    mats = []
    for o in skin['objects']:
        inv = (o['inverse'][0:3], o['inverse'][3])
        mats.append(t_mul(world[o['node']], inv))
    out = []
    for s in mesh['surfaces']:
        for p, b4, w4 in zip(s['positions'], s['bones'], s['weights']):
            n = sum(1 for b in b4 if b != 255)
            if n == 0:
                out.append(t_vec(mats[0], p))
            elif n == 1:
                out.append(t_vec(mats[b4[0]], p))
            else:
                acc = [0.0, 0.0, 0.0]
                for k in range(n):
                    q = t_vec(mats[b4[k]], p)
                    for a in range(3):
                        acc[a] += q[a] * (w4[k] / 255)
                out.append(tuple(acc))
    return out


def bbox(points):
    lo = tuple(min(p[a] for p in points) for a in range(3))
    hi = tuple(max(p[a] for p in points) for a in range(3))
    return lo, hi
