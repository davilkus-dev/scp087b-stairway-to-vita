"""Static mesh converter (M2 step 4): ``.x`` and ``.b3d`` -> entry type ``mesh``.

Everything here follows Blitz3D's own code, file and line quoted at each block
(``reference/blitz3d/``): ``loader_x.cpp`` and ``loader_b3d.cpp`` read the file,
``meshloader.cpp`` groups triangles into surfaces by brush, ``bbblitz3d.cpp`` ``bbLoadMesh`` /
``bbLoadAnimMesh`` decide what the game gets (``collapseMesh``: every frame becomes one mesh),
``meshmodel.cpp`` ``add`` / ``transform`` do the merging. Arithmetic is IEEE single precision
after every operation (``geom.h`` uses ``float``), so a vertex that goes through a frame
transform comes out as it does in the original; Python computes in double and rounds each
result to single (``xfile.f32``), which is exact for + - * / and sqrt.

What the output keeps: surfaces in Blitz order, vertices and triangles inside each surface in
Blitz order and count (nothing is welded, reordered or dropped), u16 indices, positions, UV
set 0, vertex colours (only when a vertex differs from white), UV set 1 (only when a brush
texture selects it), and the brush: colour, blend, fx and the packed texture entries it names.
What it drops (D-129): vertex normals (the game has no lights, see docs/ASSETS.md).

Skinned models (``mental.b3d``, step 5, D-130): ``loader_b3d.cpp`` ``readBone`` / ``readKeys`` /
``ANIM`` plus ``MeshLoader::addBone`` and the weight fix in ``endMesh`` give each vertex up to
four (bone, weight) pairs; the animator objects (the mesh, then every ``BONE`` node in file
order), their inverse bind transforms (``MeshModel::createBones``) and the merged key tracks
(``Animation``) are stored in a skin section. Nothing is resampled, reduced or baked.

Entry names: ``<path>.m`` for what ``LoadMesh`` returns (one collapsed mesh) and ``<path>.h``
for what ``LoadAnimMesh`` returns (the frame hierarchy is kept).
"""
import math
import struct
from collections import namedtuple
from pathlib import PurePosixPath

from . import paths, uses, xfile
from .xfile import f32

MESH_VERSION = 2                       # 1: static meshes (step 4); 2: skin section (step 5)
MAGIC = b'VMSH'
LOAD_COLLAPSED, LOAD_HIERARCHY = 0, 1

# gxscene.h:45-50 (blend), :33-42 (fx), :62 (tex flags), :30 (MAX_TEXTURES)
BLEND_REPLACE, BLEND_ALPHA, BLEND_MULTIPLY = 0, 1, 2
FX_VERTEXALPHA, FX_ALPHATEST = 0x20, 0x2000
TEX_COORDS2 = 1
MAX_TEXTURES = 8
MAX_STORED_TEXTURES = 2                # the data uses at most two (endingScene lightmaps)
MAX_SURFACE_VERTICES = 65535           # surface.h:29-31 Triangle::verts are unsigned short
EPSILON = f32(.000001)                 # geom.h:17

HEADER = struct.Struct('<4sHHHHIIIIIIIII')           # 48 bytes
NODE = struct.Struct('<hHHHI3f3f4f')                 # 52 bytes
SURFACE = struct.Struct('<IIII4BBBHBxxx' + 'IHBBHH' * MAX_STORED_TEXTURES + '4x')   # 56 bytes
VF_COLOUR, VF_UV1, VF_SKIN = 1, 2, 4
MAX_SURFACE_BONES = 4                  # surface.h:7
NO_BONE = 255                          # surface.h:20, meshloader.cpp:53, surface.cpp:129
SKIN_HEADER = struct.Struct('<IIIfIIII')                  # 32 bytes
SKIN_OBJECT = struct.Struct('<HH12f6I')                   # 76 bytes
POS_KEY = struct.Struct('<i3f')                           # 16 bytes: frame, x, y, z
ROT_KEY = struct.Struct('<i4f')                           # 20 bytes: frame, w, x, y, z


class MeshError(ValueError):
    pass


# ---------------------------------------------------------------- geom.h in float32
def vadd(a, b):
    return (f32(a[0] + b[0]), f32(a[1] + b[1]), f32(a[2] + b[2]))


def vsub(a, b):
    return (f32(a[0] - b[0]), f32(a[1] - b[1]), f32(a[2] - b[2]))


def vscale(a, s):
    return (f32(a[0] * s), f32(a[1] * s), f32(a[2] * s))


def vdiv(a, s):
    if s == 0:
        raise MeshError('division by zero in a transform (degenerate matrix)')
    return (f32(a[0] / s), f32(a[1] / s), f32(a[2] / s))


def vcross(a, b):                      # geom.h:93-95
    return (f32(f32(a[1] * b[2]) - f32(a[2] * b[1])),
            f32(f32(a[2] * b[0]) - f32(a[0] * b[2])),
            f32(f32(a[0] * b[1]) - f32(a[1] * b[0])))


def vlength(a):                        # geom.h:96-98
    return f32(math.sqrt(f32(f32(f32(a[0] * a[0]) + f32(a[1] * a[1])) + f32(a[2] * a[2]))))


def vnormalized(a):                    # geom.h:102-104
    return vdiv(a, vlength(a))


IDENTITY_M = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
ZERO = (0.0, 0.0, 0.0)
IDENTITY_T = (IDENTITY_M, ZERO)


def mat_vec(m, q):                     # geom.h:317-319, rows i, j, k are the basis vectors
    i, j, k = m
    return tuple(f32(f32(f32(i[n] * q[0]) + f32(j[n] * q[1])) + f32(k[n] * q[2]))
                 for n in range(3))


def mat_mul(a, b):                     # geom.h:320-326
    return tuple(mat_vec(a, col) for col in b)


def t_vec(t, q):                       # geom.h:410-412  Transform * Vector = m*q + v
    return vadd(mat_vec(t[0], q), t[1])


def t_mul(a, b):                       # geom.h:427-430
    return (mat_mul(a[0], b[0]), vadd(mat_vec(a[0], b[1]), a[1]))


def quat_normalized(q):                # geom.h:206-220
    w, (x, y, z) = q
    length = f32(math.sqrt(f32(f32(f32(f32(w * w) + f32(x * x)) + f32(y * y)) + f32(z * z))))
    if length == 0:
        raise MeshError('zero-length rotation quaternion')
    return (f32(w / length), vdiv((x, y, z), length))


def quat_matrix(q):                    # geom.h:264-271 Matrix(Quat)
    w, (x, y, z) = q
    xx, yy, zz = f32(x * x), f32(y * y), f32(z * z)
    xy, xz, yz = f32(x * y), f32(x * z), f32(y * z)
    wx, wy, wz = f32(w * x), f32(w * y), f32(w * z)

    def two(a):
        return f32(2 * a)
    return ((f32(1 - two(f32(yy + zz))), two(f32(xy - wz)), two(f32(xz + wy))),
            (two(f32(xy + wz)), f32(1 - two(f32(xx + zz))), two(f32(yz - wx))),
            (two(f32(xz - wy)), two(f32(yz + wx)), f32(1 - two(f32(xx + yy)))))


def mat_determinant(m):                # geom.h:293-295
    i, j, k = m

    def p(a, b):
        return f32(a * b)
    return f32(f32(f32(p(i[0], f32(p(j[1], k[2]) - p(j[2], k[1]))) -
                       p(i[1], f32(p(j[0], k[2]) - p(j[2], k[0])))) +
                   p(i[2], f32(p(j[0], k[1]) - p(j[1], k[0])))))


def mat_inverse(m):                    # geom.h:296-303 ``-Matrix`` (cofactors over the determinant)
    i, j, k = m
    det = mat_determinant(m)
    if det == 0:
        raise MeshError('a bone has a singular rest transform (determinant 0)')
    t = f32(f32(1.0) / det)

    def c(a, b, c_, d):                # t*(a*b - c*d), exactly the order of the original
        return f32(t * f32(f32(a * b) - f32(c_ * d)))

    def neg(x):
        return f32(-x)
    return ((c(j[1], k[2], j[2], k[1]), neg(c(i[1], k[2], i[2], k[1])), c(i[1], j[2], i[2], j[1])),
            (neg(c(j[0], k[2], j[2], k[0])), c(i[0], k[2], i[2], k[0]), neg(c(i[0], j[2], i[2], j[0]))),
            (c(j[0], k[1], j[1], k[0]), neg(c(i[0], k[1], i[1], k[0])), c(i[0], j[1], i[1], j[0])))


def t_inverse(t):                      # geom.h:410-414 ``-Transform``: m = -m, v = m * -v
    m = mat_inverse(t[0])
    return (m, mat_vec(m, tuple(f32(-x) for x in t[1])))


def orthogonalized(m):                 # geom.h:327-331
    i, j, k = m
    k = vnormalized(k)
    i = vnormalized(vcross(j, k))
    j = vcross(k, i)
    return (i, j, k)


def matrix_quat(p):                    # geom.h:526-556
    m = orthogonalized(p)
    i, j, k = m
    t = f32(f32(i[0] + j[1]) + k[2])
    if t > EPSILON:
        t = f32(f32(math.sqrt(f32(t + 1))) * 2)
        x = f32(f32(k[1] - j[2]) / t)
        y = f32(f32(i[2] - k[0]) / t)
        z = f32(f32(j[0] - i[1]) / t)
        w = f32(t / 4)
    elif i[0] > j[1] and i[0] > k[2]:
        t = f32(f32(math.sqrt(f32(f32(f32(i[0] - j[1]) - k[2]) + 1))) * 2)
        x = f32(t / 4)
        y = f32(f32(j[0] + i[1]) / t)
        z = f32(f32(i[2] + k[0]) / t)
        w = f32(f32(k[1] - j[2]) / t)
    elif j[1] > k[2]:
        t = f32(f32(math.sqrt(f32(f32(f32(j[1] - k[2]) - i[0]) + 1))) * 2)
        x = f32(f32(j[0] + i[1]) / t)
        y = f32(t / 4)
        z = f32(f32(k[1] + j[2]) / t)
        w = f32(f32(i[2] - k[0]) / t)
    else:
        t = f32(f32(math.sqrt(f32(f32(f32(k[2] - j[1]) - i[0]) + 1))) * 2)
        x = f32(f32(i[2] + k[0]) / t)
        y = f32(f32(k[1] + j[2]) / t)
        z = f32(t / 4)
        w = f32(f32(j[0] - i[1]) / t)
    return (w, (x, y, z))


class Node:
    """One entity of the loaded hierarchy (a Blitz ``MeshModel``): entity.cpp:75-93 and :145-155.
    Local position, scale and rotation are what ``Entity`` stores; the local transform is
    rebuilt from them (``getLocalTform``), so a matrix set with ``setLocalTform`` goes through
    scale extraction and ``matrixQuat`` exactly as in the original."""

    def __init__(self, name=''):
        self.name = name
        self.parent = None
        self.children = []
        self.pos = ZERO
        self.scl = (1.0, 1.0, 1.0)
        self.rot = (1.0, ZERO)
        self.surfaces = []             # MeshModel::Rep::surfaces (meshmodel.cpp:15)
        self.bone_no = None            # index in the animator's object list (``bones``), or None
        self.keys = {'pos': {}, 'scl': {}, 'rot': {}}      # Animation::Rep (animation.cpp:5-12)

    def set_parent(self, parent):      # entity.cpp:95-105 (appends as last child)
        self.parent = parent
        parent.children.append(self)

    def set_local_tform(self, t):      # entity.cpp:150-155
        m, v = t
        self.pos = v
        self.scl = (vlength(m[0]), vlength(m[1]), vlength(m[2]))
        self.rot = matrix_quat(m)

    def set_local_rotation(self, q):   # entity.cpp:145-148
        self.rot = quat_normalized(q)

    def local_tform(self):             # entity.cpp:75-85
        m = quat_matrix(self.rot)
        m = (vscale(m[0], self.scl[0]), vscale(m[1], self.scl[1]), vscale(m[2], self.scl[2]))
        return (m, self.pos)

    def world_tform(self):             # entity.cpp:87-93
        local = self.local_tform()
        return t_mul(self.parent.world_tform(), local) if self.parent else local


# ---------------------------------------------------------------- brushes and surfaces
class Tex:
    """A brush texture slot: the cached canvas (file + effective flags, cachedtexture.cpp:97-109),
    the texture's blend and flags (texture.cpp:56-66, :140-143)."""
    __slots__ = ('path', 'flags', 'blend', 'tflags', 'entry', 'missing')

    def __init__(self, path, flags, blend, tflags, entry, missing=False):
        self.path, self.flags, self.blend, self.tflags, self.entry = (
            path, flags, blend, tflags, entry)
        # the file does not exist: ``CachedTexture::Rep`` has no frames, ``Texture::getCanvas``
        # returns 0 (cachedtexture.cpp:30-41, texture.cpp:149-151), so the brush slot has no canvas
        self.missing = missing


class Brush:
    """brush.h / brush.cpp, only the parts the loaders use."""

    def __init__(self):
        self.color = (1.0, 1.0, 1.0)   # brush.cpp:16-21
        self.alpha = 1.0
        self.shininess = 0.0
        self.blend = 0                 # requested blend (rep->blend), not the effective one
        self.fx = 0
        self.tex = {}                  # slot -> Tex

    def effective(self):
        """(blend, fx) as ``Brush::getBlend`` leaves them in the render state (brush.cpp:155-188)."""
        fx = self.fx
        t0 = self.tex.get(0)
        # brush.cpp:132-135 (max_tex counts slots with a canvas), :143 (canvas flags of slot 0)
        fx = (fx | FX_ALPHATEST if (t0 and not t0.missing and t0.flags & uses.TEX_MASK)
              else fx & ~FX_ALPHATEST)
        max_tex = max((k for k, t in self.tex.items() if not t.missing), default=-1) + 1

        def transparent(t):            # texture.cpp:145-147, :60-62
            return bool(t and t.flags & uses.TEX_ALPHA and not t.flags & uses.TEX_MASK)
        if self.blend:
            if self.blend != BLEND_ALPHA:
                return self.blend, fx
            if any(transparent(self.tex.get(k)) for k in range(max_tex)):
                return BLEND_ALPHA, fx
        elif max_tex == 1 and transparent(self.tex.get(0)):
            return BLEND_ALPHA, fx
        if fx & FX_VERTEXALPHA or self.alpha < 1:
            return BLEND_ALPHA, fx
        return BLEND_REPLACE, fx

    def order_key(self, canvas_rank):
        """The bytes ``Brush::operator<`` compares (brush.cpp:209-211): ``memcmp`` of the render
        state ``gxScene::RenderState`` (gxscene.h:67-76): colour, shininess, alpha, blend, fx,
        then per texture slot canvas pointer, matrix pointer, blend, flags.

        DEVIATION(D-129): the canvas pointer is a heap address in the original, so the order of
        two brushes that differ only in their canvas is not a function of the files. Here the
        pointer is replaced by the rank of the canvas in creation order, big endian so that
        ``memcmp`` orders it numerically. Everything else is compared exactly as the original."""
        blend, fx = self.effective()
        max_tex = max((k for k, t in self.tex.items() if not t.missing), default=-1) + 1
        out = [struct.pack('<5f2i', *self.color, self.shininess, self.alpha, blend, fx)]
        for k in range(MAX_TEXTURES):
            t = self.tex.get(k)
            if t is None or k >= max_tex:  # brush.cpp:176-181: only slots below max_tex are filled
                out.append(b'\0' * 16)
            elif t.missing:                # no canvas: pointer 0, blend and flags as the texture has
                out.append(b'\0' * 8 + struct.pack('<ii', t.blend, t.tflags))
            else:
                out.append(struct.pack('>I', canvas_rank[(t.path, t.flags)]) +
                           b'\0\0\0\0' + struct.pack('<ii', t.blend, t.tflags))
        return b''.join(out)


class Vertex:
    """surface.h:11-27 (normals are not kept). ``bb`` / ``bw`` are ``bone_bones`` /
    ``bone_weights``: up to four (animator object, weight) pairs, 255 marks an empty slot.

    DEVIATION(D-130): ``Vertex::Vertex`` sets only ``bone_bones[0]=255`` (surface.h:19-22), and
    ``readVertices`` reuses one stack ``Vertex`` for every vertex (loader_b3d.cpp:155), so slots
    1-3 and all four weights hold whatever the stack held (docs/ORIGINAL_BUGS.md). This reads
    them as the code obviously means them: 255 and 0.0. ``n_inf`` counts the ``addBone`` calls
    (not kept in Blitz)."""
    __slots__ = ('coords', 'color', 'uv0', 'uv1', 'bb', 'bw', 'n_inf')

    def __init__(self):
        self.coords = ZERO
        self.color = 0xffffffff
        self.uv0 = (0.0, 0.0)
        self.uv1 = (0.0, 0.0)
        self.bb = [NO_BONE] * MAX_SURFACE_BONES
        self.bw = [0.0] * MAX_SURFACE_BONES
        self.n_inf = 0

    def copy(self):
        v = Vertex()
        v.coords, v.color, v.uv0, v.uv1 = self.coords, self.color, self.uv0, self.uv1
        v.bb, v.bw, v.n_inf = list(self.bb), list(self.bw), self.n_inf
        return v


class Surface:
    def __init__(self, brush, key):
        self.brush, self.key = brush, key
        self.verts, self.tris = [], []


def find_surface(surfaces, key):       # meshmodel.cpp:35-42
    for s in surfaces:
        if s.key == key:
            return s
    return None


class Loader:
    """State shared by the readers for one file: the canvas ranks and the load of ``MLMesh``
    (meshloader.cpp:6-30)."""

    def __init__(self, model_dir, name, disk_files=None):
        self.model_dir = model_dir     # e.g. 'gfx/map' (the model's folder, normalised)
        self.name = name
        self.disk_files = disk_files   # normalised paths of the media files, None = all exist
        self.missing_textures = []     # texture files named by the model that do not exist
        self.keys_overwritten = 0      # keys that a later KEYS chunk replaced (same frame)
        self.skin = None
        self.max_bones = 0
        self.canvas_rank = {}
        self.notes = []
        self.ml_verts = None
        self.ml_brushes = None         # key bytes -> (Brush, [triangles]), insertion ordered

    def texture(self, filename, raw_flags, blend, tflags):
        """``Texture::Texture`` + ``CachedTexture::CachedTexture``: the file is looked up next to
        the model by its lower-cased base name (cachedtexture.cpp:111-127), the flags get the
        global filter RGB|MIPMAP (texture.cpp:21-30, :79-83, bbblitz3d.cpp:1938)."""
        base = filename.replace('\\', '/').rsplit('/', 1)[-1].lower().strip()
        if not base:
            raise MeshError(f'{self.name}: empty texture file name')
        flags = uses.effective_flags(raw_flags)
        tpath = paths.normalise(f'{self.model_dir}/{base}' if self.model_dir else base)
        if self.disk_files is not None and tpath not in self.disk_files:
            # cachedtexture.cpp:111-128: the file next to the model, then the full name stored in
            # the model (a path on the developer's PC): neither exists, the texture has no frames
            self.missing_textures.append(f'{filename} (looked up as {tpath})')
            return Tex(tpath, flags, blend, tflags, None, missing=True)
        self.canvas_rank.setdefault((tpath, flags), len(self.canvas_rank) + 1)
        return Tex(tpath, flags, blend, tflags, f'{tpath}.t{flags}')

    # meshloader.cpp:32-81
    def begin_mesh(self):
        self.ml_verts, self.ml_brushes = [], {}

    def add_triangle(self, a, b, c, brush):
        key = brush.order_key(self.canvas_rank)
        entry = self.ml_brushes.get(key)
        if entry is None:
            entry = self.ml_brushes[key] = (brush, [])
        entry[1].append((a, b, c))

    def add_bone(self, n, w, b):       # meshloader.cpp:49-62
        if self.ml_verts is None:
            raise MeshError(f'{self.name}: a BONE chunk with vertices outside a mesh (the '
                            'original dereferences a null MLMesh)')
        if not 0 <= n < len(self.ml_verts):
            raise MeshError(f'{self.name}: a BONE names vertex {n} but the mesh has '
                            f'{len(self.ml_verts)}')       # the original indexes past the vector
        if not math.isfinite(w):
            raise MeshError(f'{self.name}: a BONE weight is not finite')
        if not 0 < b < NO_BONE:
            raise MeshError(f'{self.name}: bone number {b} does not fit the u8 slot (255 = none)')
        v = self.ml_verts[n]
        v.n_inf += 1
        i = 0
        while i < MAX_SURFACE_BONES:
            if v.bb[i] == NO_BONE or w > v.bw[i]:
                break
            i += 1
        if i == MAX_SURFACE_BONES:
            return                     # four stronger-or-equal weights already: dropped
        for k in range(MAX_SURFACE_BONES - 1, i, -1):
            v.bb[k], v.bw[k] = v.bb[k - 1], v.bw[k - 1]
        v.bb[i], v.bw[i] = b, f32(w)

    def fix_weights(self):             # meshloader.cpp:85-101, ``t=1.0f/t`` and ``w*=t`` in float
        max_bones = 0
        for v in self.ml_verts:
            if v.bb[0] == NO_BONE:
                continue
            t, j = f32(0.0), 0
            while j < MAX_SURFACE_BONES and v.bb[j] != NO_BONE:
                t = f32(t + v.bw[j])
                j += 1
            max_bones = max(max_bones, j)
            if not t > 0:
                raise MeshError(f'{self.name}: a vertex whose bone weights sum to {t}: the '
                                'original divides by it')
            t = f32(f32(1.0) / t)
            v.bw = [f32(w * t) for w in v.bw]
        return max_bones

    # meshloader.cpp:83-130
    def end_mesh(self, node):
        verts = self.ml_verts
        self.max_bones = self.fix_weights()
        for key in sorted(self.ml_brushes):            # std::map<Brush,Surf*> order
            brush, tris = self.ml_brushes[key]
            surf = find_surface(node.surfaces, key)
            if surf is None:
                surf = Surface(brush, key)
                node.surfaces.append(surf)
            vert_map = {}
            for tri in tris:
                ids = []
                for n in tri:
                    if not 0 <= n < len(verts):
                        raise MeshError(f'{self.name}: triangle uses vertex {n} but the mesh '
                                        f'has {len(verts)}')
                    if n not in vert_map:
                        vert_map[n] = len(surf.verts)
                        surf.verts.append(verts[n].copy())
                    ids.append(vert_map[n])
                surf.tris.append(tuple(ids))
        self.ml_verts = self.ml_brushes = None


# ---------------------------------------------------------------- loader_x.cpp
def _f(v):
    # DEVIATION(D-129): decimal text -> double -> single; DXFile's own conversion is not known
    return f32(float(v))


def _kind(obj):
    # DEVIATION(D-129): type names match case-insensitively (the DeleD files write
    # TextureFileName, the D3DRM template is TextureFilename); assumed from the game working
    return obj.type.lower()


def _resolve(loader, obj, defs):
    """Resolve a ``{ name }`` reference to the Material it names (loader_x.cpp:165-175)."""
    if isinstance(obj, xfile.XObject):
        return obj
    found = defs.get(obj.name)
    if not found:
        raise MeshError(f'{loader.name}: line {obj.line}: reference to unknown object '
                        f'{obj.name!r}')
    return found


def _x_material(loader, mat):
    """loader_x.cpp:119-147 parseMaterial."""
    d = mat.data
    if len(d) < 11 or any(isinstance(n, str) for n in d[:11]):
        raise MeshError(f'{loader.name}: line {mat.line}: malformed Material')
    brush = Brush()
    brush.color = (_f(d[0]), _f(d[1]), _f(d[2]))                      # :129
    if d[3]:                                                          # :130 (alpha 0 is ignored)
        brush.alpha = _f(d[3])
    for child in mat.children:
        if isinstance(child, xfile.XObject) and _kind(child) == 'texturefilename':   # :135
            if not child.data or not isinstance(child.data[0], str):
                raise MeshError(f'{loader.name}: line {child.line}: malformed TextureFilename')
            brush.tex[0] = loader.texture(child.data[0], 0, BLEND_MULTIPLY, 0)       # :138
            brush.color = (1.0, 1.0, 1.0)                                            # :139
    return brush


def _x_mesh(loader, mesh_obj, node, defs):
    """loader_x.cpp:184-289 parseMesh."""
    d = mesh_obj.data
    where = f'{loader.name}: Mesh at line {mesh_obj.line}'
    if not d or isinstance(d[0], str):
        raise MeshError(f'{where}: malformed')
    loader.begin_mesh()
    n_verts = int(d[0])
    pos = 1
    if len(d) < pos + 3 * n_verts + 1:
        raise MeshError(f'{where}: vertex list is shorter than its count')
    for k in range(n_verts):                                          # :200-209
        v = Vertex()
        v.coords = (_f(d[pos]), _f(d[pos + 1]), _f(d[pos + 2]))       # conv is off for .x
        loader.ml_verts.append(v)
        pos += 3
    n_faces = int(d[pos])
    pos += 1
    faces = []                                                        # :212-216
    for k in range(n_faces):
        if pos >= len(d):
            raise MeshError(f'{where}: face list is shorter than its count')
        cnt = int(d[pos])
        faces.append([cnt, d[pos + 1:pos + 1 + cnt], 0])
        if len(faces[-1][1]) != cnt:
            raise MeshError(f'{where}: face {k} is shorter than its count')
        pos += cnt + 1
    if pos != len(d):
        raise MeshError(f'{where}: {len(d) - pos} unexpected values after the face list')
    mats = []
    for child in mesh_obj.children:                                   # :221-270
        if not isinstance(child, xfile.XObject):
            continue
        kind = _kind(child)
        c = child.data
        if kind == 'meshmateriallist':                                # :226-232
            n_idx = int(c[1])
            if n_idx > len(faces):
                raise MeshError(f'{where}: material list has more face indices than faces')
            for k in range(n_idx):
                faces[k][2] = int(c[2 + k])
            for sub in child.children:                                # :149-177
                if isinstance(sub, xfile.XRef) or _kind(sub) == 'material':
                    mats.append(_x_material(loader, _resolve(loader, sub, defs)))
        elif kind == 'meshtexturecoords':                             # :233-243
            n = int(c[0])
            if n == n_verts:
                if len(c) != 1 + 2 * n:
                    raise MeshError(f'{where}: texture coordinate list has the wrong length')
                for k in range(n):
                    v = loader.ml_verts[k]
                    uv = (_f(c[1 + 2 * k]), _f(c[2 + 2 * k]))
                    v.uv0 = v.uv1 = uv                                # both sets, :240-241
            else:
                loader.notes.append(f'MeshTextureCoords count {n} != {n_verts} vertices: ignored '
                                    '(loader_x.cpp:235), all UVs are 0')
        elif kind == 'meshvertexcolors':                              # :244-254
            n = int(c[0])
            if n == n_verts:
                if len(c) != 1 + 5 * n:
                    raise MeshError(f'{where}: vertex colour list has the wrong length')
                for k in range(n):
                    idx = int(c[1 + 5 * k])
                    if not 0 <= idx < n_verts:
                        raise MeshError(f'{where}: vertex colour index {idx} out of range')
                    r, g, b = (_f(c[2 + 5 * k + m]) for m in range(3))
                    loader.ml_verts[idx].color = (0xff000000 | (int(f32(r * 255)) << 16) |
                                                  (int(f32(g * 255)) << 8) | int(f32(b * 255)))
            else:
                loader.notes.append(f'MeshVertexColors count {n} != {n_verts} vertices: ignored')
        # MeshNormals (:255-266) would set normals. DEVIATION(D-129): normals are dropped.
    if not mats:                                                      # :271
        mats.append(Brush())
    for cnt, idx, mat_index in faces:                                 # :273-284
        if cnt < 3:
            continue
        if not 0 <= mat_index < len(mats):
            raise MeshError(f'{where}: face uses material {mat_index} but the mesh has '
                            f'{len(mats)}')
        for j in range(2, cnt):
            loader.add_triangle(int(idx[0]), int(idx[j - 1]), int(idx[j]), mats[mat_index])
    loader.end_mesh(node)


def _x_frame(loader, frame, parent, defs):
    """loader_x.cpp:291-330 parseFrame."""
    e = Node(frame.name)
    for child in frame.children:
        if not isinstance(child, xfile.XObject):
            continue
        kind = _kind(child)
        if kind == 'frametransformmatrix':                            # :309-319
            d = child.data
            if len(d) != 16 or any(isinstance(n, str) for n in d):
                raise MeshError(f'{loader.name}: line {child.line}: malformed '
                                'FrameTransformMatrix')
            m = [f32(float(n)) for n in d]
            e.set_local_tform(((tuple(m[0:3]), tuple(m[4:7]), tuple(m[8:11])),
                               tuple(m[12:15])))
        elif kind == 'mesh':                                          # :320-321
            _x_mesh(loader, child, e, defs)
        elif kind == 'frame':                                         # :322-325
            t = _x_frame(loader, child, e, defs)
            t.set_parent(e)
    return e


def load_x(data, model_dir, name):
    """loader_x.cpp:332-370 parseFile (+ ``Loader_X::load``, conv is the identity for ``x``:
    bbblitz3d.cpp:1940). Returns (root Node, Loader)."""
    objs = xfile.parse(data)
    loader = Loader(model_dir, name)
    defs = {}
    for o in objs:                                                    # materials a mesh may name
        if isinstance(o, xfile.XObject) and _kind(o) == 'material':
            old = defs.get(o.name)
            if old is not None and (old.data != o.data or
                                    [(c.type, c.data) for c in old.children
                                     if isinstance(c, xfile.XObject)] !=
                                    [(c.type, c.data) for c in o.children
                                     if isinstance(c, xfile.XObject)]):
                raise MeshError(f'{name}: line {o.line}: two different Materials are named '
                                f'{o.name!r}; which one a reference means is not defined')
            defs.setdefault(o.name, o)
    root = Node()
    for o in objs:
        if not isinstance(o, xfile.XObject):
            continue
        kind = _kind(o)
        if kind == 'mesh':
            _x_mesh(loader, o, root, defs)
        elif kind == 'frame':
            _x_frame(loader, o, root, defs).set_parent(root)
        elif kind == 'animationset':
            raise MeshError(f'{name}: line {o.line}: animation data; the static mesh converter '
                            'does not handle it (step 5)')
    return root, loader


# ---------------------------------------------------------------- loader_b3d.cpp
class _B3D:
    def __init__(self, data, loader):
        self.b, self.pos, self.stack, self.loader = data, 0, [], loader
        self.textures, self.brushes = [], []
        self.bones = []                # loader_b3d.cpp:14 ``static vector<Object*> bones``
        self.skin = None

    def need(self, n):
        if self.pos + n > len(self.b):
            raise MeshError(f'{self.loader.name}: truncated .b3d file')

    def read_chunk(self):              # :30-35
        self.need(8)
        tag = self.b[self.pos:self.pos + 4]
        size = struct.unpack_from('<I', self.b, self.pos + 4)[0]
        self.pos += 8
        if self.pos + size > len(self.b):
            raise MeshError(f'{self.loader.name}: chunk {tag!r} runs past the end of the file')
        self.stack.append(self.pos + size)
        return tag

    def exit_chunk(self):              # :37-40
        self.pos = self.stack.pop()

    def chunk_size(self):              # :42-44
        return self.stack[-1] - self.pos

    def int(self):
        self.need(4)
        v = struct.unpack_from('<i', self.b, self.pos)[0]
        self.pos += 4
        return v

    def floats(self, n):
        self.need(4 * n)
        v = struct.unpack_from(f'<{n}f', self.b, self.pos)
        self.pos += 4 * n
        return v

    def string(self):                  # :82-90
        z = self.b.find(b'\0', self.pos)
        if z < 0:
            raise MeshError(f'{self.loader.name}: unterminated string in .b3d')
        s = self.b[self.pos:z].decode('cp1252')
        self.pos = z + 1
        return s

    def textures_chunk(self):          # :92-114
        while self.chunk_size():
            name = self.string()
            flags = self.int()
            blend = self.int()
            pos = self.floats(2)
            scl = self.floats(2)
            rot = self.floats(1)[0]
            if (pos[0] != 0 or pos[1] != 0) or (scl[0] != 1 or scl[1] != 1) or rot != 0:
                raise MeshError(f'{self.loader.name}: texture {name!r} has a position, scale or '
                                'rotation; the mesh format stores no texture matrix')
            self.textures.append(self.loader.texture(
                name, flags & 0xffff, blend, TEX_COORDS2 if flags & 0x10000 else 0))

    def brushes_chunk(self):           # :116-145
        n_texs = self.int()
        if not 0 <= n_texs <= MAX_TEXTURES:
            raise MeshError(f'{self.loader.name}: brush with {n_texs} textures')
        tex_id = [-1] * MAX_TEXTURES
        while self.chunk_size():
            self.string()
            col = self.floats(4)
            shi = self.floats(1)[0]
            blend = self.int()
            fx = self.int()
            for k in range(n_texs):
                tex_id[k] = self.int()
            b = Brush()
            b.color = (col[0], col[1], col[2])
            b.alpha = col[3]
            b.shininess = shi
            b.blend = blend
            b.fx = fx
            for k in range(MAX_TEXTURES):
                if tex_id[k] < 0:
                    continue
                if tex_id[k] >= len(self.textures):
                    raise MeshError(f'{self.loader.name}: brush names texture {tex_id[k]}')
                b.tex[k] = self.textures[tex_id[k]]
            self.brushes.append(b)

    def vertices_chunk(self):          # :147-172
        flags = self.int()
        tc_sets = self.int()
        tc_size = self.int()
        if not (0 <= tc_sets <= 8 and 0 <= tc_size <= 4):
            raise MeshError(f'{self.loader.name}: vertex format with {tc_sets} UV sets of '
                            f'{tc_size} floats')
        tc = [0.0] * 4                 # declared once, so a short set keeps the previous values
        t = Vertex()                   # one Vertex reused for every read (stale fields kept)
        while self.chunk_size():
            t.coords = self.floats(3)
            if flags & 1:
                self.floats(3)         # normal: read and dropped (DEVIATION(D-129))
            if flags & 2:
                r, g, b, a = (min(max(c, 0.0), 1.0) for c in self.floats(4))   # readColor :74-80
                t.color = ((int(f32(a * 255)) << 24) | (int(f32(r * 255)) << 16) |
                           (int(f32(g * 255)) << 8) | int(f32(b * 255)))
            for k in range(tc_sets):
                got = self.floats(tc_size)
                tc[:tc_size] = got
                if k < 2:
                    if k == 0:
                        t.uv0 = (tc[0], tc[1])
                    else:
                        t.uv1 = (tc[0], tc[1])
            self.loader.ml_verts.append(t.copy())
        return flags

    def triangles_chunk(self):         # :174-182
        brush_id = self.int()
        if brush_id >= len(self.brushes):
            raise MeshError(f'{self.loader.name}: triangles use brush {brush_id}')
        b = self.brushes[brush_id] if brush_id >= 0 else Brush()
        while self.chunk_size():
            self.need(12)
            a, b2, c = struct.unpack_from('<3i', self.b, self.pos)
            self.pos += 12
            self.loader.add_triangle(a, b2, c, b)

    def mesh_chunk(self):              # :184-198
        while self.chunk_size():
            tag = self.read_chunk()
            if tag == b'VRTS':
                self.vertices_chunk()
            elif tag == b'TRIS':
                self.triangles_chunk()
            else:                      # the original skips it; D-015: nothing is skipped unseen
                raise MeshError(f'{self.loader.name}: unknown chunk {tag!r} inside MESH')
            self.exit_chunk()

    def bone_chunk(self, node):        # :200-224 ``readBone``
        self.bones.append(node)        # bones.push_back; the bone number is bones.size() (1-based)
        node.bone_no = len(self.bones)
        while self.chunk_size():
            vert = self.int()
            weight = self.floats(1)[0]
            self.loader.add_bone(vert, weight, node.bone_no)

    def keys_chunk(self, keys):        # :226-246 ``readKeys``; Animation::setKey is ``keys[time]=v``
        flags = self.int()
        if flags & ~7:
            raise MeshError(f'{self.loader.name}: KEYS flags {flags}: the original reads only '
                            'position, scale and rotation')
        size = 4 * (1 + 3 * bool(flags & 1) + 3 * bool(flags & 2) + 4 * bool(flags & 4))
        if self.chunk_size() % size:
            raise MeshError(f'{self.loader.name}: a KEYS chunk is not a whole number of keys')
        while self.chunk_size():
            frame = self.int()
            for bit, kind, n in ((1, 'pos', 3), (2, 'scl', 3), (4, 'rot', 4)):
                if flags & bit:
                    if frame in keys[kind]:
                        self.loader.keys_overwritten += 1
                    keys[kind][frame] = self.floats(n)

    def anim_chunk(self):              # :277-281: ``readInt(); anim_len=readInt(); readFloat();``
        if self.chunk_size() != 12:
            raise MeshError(f'{self.loader.name}: ANIM chunk of {self.chunk_size()} bytes')
        flags = self.int()
        frames = self.int()
        fps = self.floats(1)[0]
        return flags, frames, fps

    def seqs_chunk(self):              # not a case of the switch at :263-286: ignored by Blitz
        name = self.string()
        if self.chunk_size() != 12:
            raise MeshError(f'{self.loader.name}: SEQS chunk with {self.chunk_size()} bytes after '
                            'the name')
        first, last, extra = self.int(), self.int(), self.int()
        self.loader.notes.append(f'SEQS {name!r} frames {first}-{last} (third int {extra}): '
                                 'not read by the original loader')

    def object(self, parent):          # :248-316
        name = self.string()
        pos = self.floats(3)
        scl = self.floats(3)
        rot = self.floats(4)
        obj, mesh_node, mesh_brush = None, False, -1
        keys = {'pos': {}, 'scl': {}, 'rot': {}}       # ``Animation keys;``
        anim_len, anim = 0, None
        while self.chunk_size():
            tag = self.read_chunk()
            if tag == b'MESH':
                if obj is not None:
                    raise MeshError(f'{self.loader.name}: node {name!r}: a MESH chunk after a '
                                    'child NODE (the original drops the children)')
                self.loader.begin_mesh()
                obj = Node()
                mesh_node = True
                mesh_brush = self.int()
                self.mesh_chunk()
            elif tag == b'BONE':
                if obj is not None:    # :272 ``obj=readBone()`` replaces whatever obj was
                    raise MeshError(f'{self.loader.name}: node {name!r}: BONE after another '
                                    'chunk that creates the entity')
                obj = Node()
                self.bone_chunk(obj)
            elif tag == b'KEYS':
                self.keys_chunk(keys)
            elif tag == b'ANIM':
                anim = self.anim_chunk()
                anim_len = anim[1]
            elif tag == b'SEQS':
                self.seqs_chunk()
            elif tag == b'NODE':
                if obj is None:
                    obj = Node()
                self.object(obj)
            else:
                raise MeshError(f'{self.loader.name}: unknown chunk {tag!r} inside NODE '
                                f'{name!r}')
            self.exit_chunk()
        if obj is None:
            obj = Node()
        obj.name = name
        obj.pos = pos
        obj.scl = scl
        obj.rot = quat_normalized((rot[0], tuple(rot[1:4])))
        obj.keys = keys                # obj->setAnimation( keys )
        if mesh_node:
            self.loader.end_mesh(obj)
            if mesh_brush != -1:
                if not 0 <= mesh_brush < len(self.brushes):
                    raise MeshError(f'{self.loader.name}: node {name!r} names brush {mesh_brush}')
                obj.node_brush = self.brushes[mesh_brush]       # meshmodel render brush
        if mesh_node and self.bones:   # :304-308
            if parent is not None:
                raise MeshError(f'{self.loader.name}: the skinned mesh {name!r} is not the root '
                                'of the file')
            if anim is None or anim_len <= 0:
                raise MeshError(f'{self.loader.name}: skinned mesh without a positive ANIM frame '
                                'count')
            self.skin = self.build_skin(obj, anim)
            self.bones = []
        elif anim_len:
            raise MeshError(f'{self.loader.name}: node {name!r} has ANIM but no skinned mesh '
                            '(an Animator over a plain tree is not supported)')
        if parent is not None:
            obj.set_parent(parent)
        return obj

    def build_skin(self, mesh, anim):
        """``bones.insert(bones.begin(),mesh); new Animator(bones,anim_len); mesh->createBones()``
        (:304-308, animator.cpp:26-30, meshmodel.cpp:198-209). Called when the mesh node is
        finished, so the tree is complete but ``mesh`` has no parent; the rest transforms are
        taken now, before ``bbLoadAnimMesh`` poses the objects at time 0."""
        objects = [mesh] + self.bones
        # every node of the tree must be an animator object if it has keys (otherwise the
        # original never plays them and leaves them behind in the entity)
        member = {id(o) for o in objects}

        def walk(n):
            if id(n) not in member and any(n.keys.values()):
                raise MeshError(f'{self.loader.name}: node {n.name!r} has KEYS but no BONE: '
                                'the original never plays them')
            for c in n.children:
                walk(c)
        walk(mesh)
        for o in objects:
            n = o
            while n.parent is not None:
                n = n.parent
            if n is not mesh:
                raise MeshError(f'{self.loader.name}: bone {o.name!r} is not below the mesh')
        inverse = [t_inverse(o.world_tform()) for o in objects]     # -bones[k]->getWorldTform()
        return {'objects': objects, 'inverse': inverse, 'anim_flags': anim[0],
                'frames': anim[1], 'fps': anim[2]}


def load_b3d(data, model_dir, name, disk_files=None):
    """loader_b3d.cpp:318-360. Returns (root Node, Loader); ``loader.skin`` is the skin data of
    a file with a bone mesh, else None."""
    loader = Loader(model_dir, name, disk_files)
    r = _B3D(data, loader)
    if r.read_chunk() != b'BB3D':
        raise MeshError(f'{name}: not a .b3d file')
    if r.int() > 1:
        raise MeshError(f'{name}: .b3d version above 1')
    obj = None
    while r.chunk_size():
        tag = r.read_chunk()
        if tag == b'TEXS':
            r.textures_chunk()
        elif tag == b'BRUS':
            r.brushes_chunk()
        elif tag == b'NODE':
            if obj is not None:
                raise MeshError(f'{name}: a second top-level NODE (the original keeps the last)')
            obj = r.object(None)
        else:
            raise MeshError(f'{name}: unknown top-level chunk {tag!r}')
        r.exit_chunk()
    if obj is None:
        raise MeshError(f'{name}: no NODE chunk')
    if r.bones:
        raise MeshError(f'{name}: BONE chunks that no mesh claimed')
    loader.skin = r.skin
    return obj, loader


# ---------------------------------------------------------------- LoadMesh (collapse)
def transform_node(node, t):
    """meshmodel.cpp:73-84: every vertex goes through ``t * v`` (normals are not kept)."""
    if t == IDENTITY_T:
        # t*v = ((x*1 + y*0) + z*0) + 0: x unless x is -0.0, which the final +0 turns into +0.0
        # (a test compares this shortcut with the full arithmetic)
        for s in node.surfaces:
            for v in s.verts:
                v.coords = (v.coords[0] + 0.0, v.coords[1] + 0.0, v.coords[2] + 0.0)
        return
    for s in node.surfaces:
        for v in s.verts:
            v.coords = t_vec(t, v.coords)


def add_mesh(dest, src_surfaces):
    """meshmodel.cpp:51-71 ``Rep::add``: surfaces with an equal brush are merged; triangles are
    appended first (indices shifted by the vertices already there), then the vertices."""
    for src in src_surfaces:
        s = find_surface(dest, src.key)
        if s is None:
            s = Surface(src.brush, src.key)
            dest.append(s)
        base = len(s.verts)
        for a, b, c in src.tris:
            s.tris.append((a + base, b + base, c + base))
        for v in src.verts:
            s.verts.append(v.copy())


def collapse(root):
    """bbblitz3d.cpp:168-179 ``collapseMesh``: children first (first child, then the next, each
    one depth first), then the node itself; each node's mesh is transformed by its world
    transform and added to the result. Returns the surface list of the new mesh."""
    out = []

    def walk(e):
        for child in e.children:
            walk(child)
        transform_node(e, e.world_tform())
        add_mesh(out, e.surfaces)
    walk(root)
    return out


# ---------------------------------------------------------------- entry writer
def _rgba8(brush):
    # DEVIATION(D-129): the brush colour and alpha are floats in the original
    def q(x):
        return min(max(int(math.floor(x * 255 + 0.5)), 0), 255)
    r, g, b = brush.color
    return q(r), q(g), q(b), q(brush.alpha)


def quantise_weights(bb, bw):
    """DEVIATION(D-130): Blitz keeps four f32 weights (surface.h:17); the entry stores four u8.
    A vertex with at least one bone gets weights that sum to exactly 255 (largest remainder:
    floor(w*255), the missing units go to the largest fractional parts, ties to the lower slot),
    so the skinned position stays on the weighted hull; unused slots are 0. A vertex with no bone
    keeps four zeros (Blitz does not touch its weights, meshloader.cpp:89). Error per weight is
    below 1/255."""
    n = sum(1 for b in bb if b != NO_BONE)
    if n == 0:
        return [0] * MAX_SURFACE_BONES
    exact = [float(w) * 255 for w in bw[:n]]
    q = [int(math.floor(x)) for x in exact]
    order = sorted(range(n), key=lambda k: (-(exact[k] - q[k]), k))
    for k in order[:255 - sum(q)]:
        q[k] += 1
    return q + [0] * (MAX_SURFACE_BONES - n)


def pack_skin(skin, node_index):
    """The skin section (docs/ASSETS.md, "Skinned mesh"): header, one record per animator object
    (the mesh first, then every BONE node in file order) and the three key arrays, each track a
    contiguous run sorted by frame (``map<int,Quat>`` order, animation.cpp:9)."""
    objects = skin['objects']
    arrays = {'pos': bytearray(), 'scl': bytearray(), 'rot': bytearray()}
    counts = {'pos': 0, 'scl': 0, 'rot': 0}
    recs = []
    for o, (inv_m, inv_v) in zip(objects, skin['inverse']):
        ranges = []
        for kind in ('pos', 'scl', 'rot'):
            track = o.keys[kind]
            ranges += [counts[kind], len(track)]
            for frame in sorted(track):
                v = track[frame]
                arrays[kind] += (ROT_KEY if kind == 'rot' else POS_KEY).pack(frame, *v)
            counts[kind] += len(track)
        recs.append(SKIN_OBJECT.pack(node_index[id(o)], 1 if o is objects[0] else 0,
                                     *inv_m[0], *inv_m[1], *inv_m[2], *inv_v, *ranges))
    out = bytearray(SKIN_HEADER.pack(len(objects), skin['frames'], skin['anim_flags'],
                                     skin['fps'], counts['pos'], counts['scl'], counts['rot'], 0))
    out += b''.join(recs)
    out += arrays['pos'] + arrays['scl'] + arrays['rot']
    return bytes(out), counts


def pack_entry(nodes, load_kind, skin=None):
    """nodes: list of (Node, parent_index, [Surface]) in storage order. Returns (bytes, stats)."""
    surfaces = []
    for _, _, surfs in nodes:
        surfaces.extend(surfs)
    strings = bytearray()

    def string(s):
        raw = s.encode('ascii')
        off = len(strings)
        strings.extend(raw)
        return off, len(raw)
    node_blob = bytearray()
    first = 0
    for node, parent, surfs in nodes:
        off, ln = string(node.name)
        node_blob += NODE.pack(parent, first, len(surfs), ln, off, *node.pos, *node.scl,
                               node.rot[0], *node.rot[1])
        first += len(surfs)
    nodes_off = HEADER.size
    surf_off = nodes_off + len(node_blob)
    # surface records need string offsets and data offsets: build texture strings first
    surf_recs, blocks = [], []
    stats = {'vertex_colour_surfaces': 0, 'uv1_surfaces': 0, 'textures': [],
             'missing_textures': []}
    for s in surfaces:
        blend, fx = s.brush.effective()
        if s.brush.shininess != 0:
            raise MeshError(f'surface with shininess {s.brush.shininess}: needs normals')
        texs = sorted(s.brush.tex.items())
        if len([1 for _, t in texs if not t.missing]) > MAX_STORED_TEXTURES:
            raise MeshError(f'brush with {len(texs)} textures; the format stores '
                            f'{MAX_STORED_TEXTURES}')
        # DEVIATION(D-129): UV set 1 only where a texture selects it, colours only where not white
        has_uv1 = any(t.tflags & TEX_COORDS2 for _, t in texs)
        has_col = any(v.color != 0xffffffff for v in s.verts)
        vflags = (VF_COLOUR if has_col else 0) | (VF_UV1 if has_uv1 else 0) | (
            VF_SKIN if skin else 0)
        stats['vertex_colour_surfaces'] += has_col
        stats['uv1_surfaces'] += has_uv1
        tex_recs = []
        for slot, t in texs:
            if t.missing:              # no canvas: the brush has no texture in this slot
                stats['missing_textures'].append(f'{t.path} (slot {slot})')
                continue
            off, ln = string(t.entry)
            tex_recs += [off, ln, slot, t.blend, t.tflags, 0]
            stats['textures'].append(t.entry)
        while len(tex_recs) < 6 * MAX_STORED_TEXTURES:
            tex_recs += [0, 0, 0, 0, 0, 0]
        texs = [(slot, t) for slot, t in texs if not t.missing]
        body = bytearray()
        for v in s.verts:
            body += struct.pack('<3f2f', *v.coords, *v.uv0)
            if has_col:
                c = v.color
                body += bytes(((c >> 16) & 255, (c >> 8) & 255, c & 255, (c >> 24) & 255))
            if has_uv1:
                body += struct.pack('<2f', *v.uv1)
            if skin:                   # bone_bones[4] (u8, 255 = none), 4 u8 weights (D-130)
                body += struct.pack('<8B', *v.bb, *quantise_weights(v.bb, v.bw))
        vbytes = bytes(body)
        ibytes = b''.join(struct.pack('<3H', *t) for t in s.tris)
        ibytes += b'\0' * (-len(ibytes) % 4)
        surf_recs.append((s, blend, fx, vflags, texs, tex_recs))
        blocks.append((vbytes, ibytes))
    strings_off = surf_off + SURFACE.size * len(surfaces)
    skin_off, skin_blob = 0, b''
    skin_at = strings_off + len(strings) + (-len(strings) % 4)
    if skin:
        node_index = {id(n): i for i, (n, _, _) in enumerate(nodes)}
        skin_blob, key_counts = pack_skin(skin, node_index)
        skin_off = skin_at
        stats['key_counts'] = key_counts
    data_off = skin_at + len(skin_blob)
    cursor = data_off
    surf_blob = bytearray()
    for (s, blend, fx, vflags, texs, tex_recs), (vb, ib) in zip(surf_recs, blocks):
        voff = cursor
        ioff = voff + len(vb)
        cursor = ioff + len(ib)
        surf_blob += SURFACE.pack(len(s.verts), len(s.tris), voff, ioff, *_rgba8(s.brush),
                                  blend, vflags, fx, len(texs), *tex_recs)
    total_verts = sum(len(s.verts) for s in surfaces)
    total_tris = sum(len(s.tris) for s in surfaces)
    out = bytearray(HEADER.pack(MAGIC, MESH_VERSION, load_kind, len(nodes), len(surfaces),
                                total_verts, total_tris, nodes_off, surf_off, strings_off,
                                len(strings), data_off, cursor, skin_off))
    out += node_blob
    out += surf_blob
    out += strings
    out += b'\0' * (skin_at - len(out))
    out += skin_blob
    for vb, ib in blocks:
        out += vb
        out += ib
    assert len(out) == cursor, (len(out), cursor)
    stats.update(vertices=total_verts, triangles=total_tris, surfaces=len(surfaces),
                 nodes=len(nodes), size=len(out),
                 max_surface_vertices=max((len(s.verts) for s in surfaces), default=0),
                 vertex_attrs=sorted(
                     {'pos', 'uv0'} | ({'colour'} if stats['vertex_colour_surfaces'] else set()) |
                     ({'uv1'} if stats['uv1_surfaces'] else set())))
    return bytes(out), stats


def _flatten(root):
    """Hierarchy order for a LoadAnimMesh entry: parent before children, children in order."""
    out = []

    def walk(e, parent):
        idx = len(out)
        out.append((e, parent, e.surfaces))
        for c in e.children:
            walk(c, idx)
    walk(root, -1)
    return out


def _skin_stats(skin, nodes):
    """Numbers about the skinned mesh for the manifest and the report (nothing here is stored)."""
    verts = [v for _, _, ss in nodes for s in ss for v in s.verts]
    by_count = {}
    for v in verts:
        n = sum(1 for b in v.bb if b != NO_BONE)
        by_count[n] = by_count.get(n, 0) + 1
    over = [v for v in verts if v.n_inf > MAX_SURFACE_BONES]
    dropped = [v for v in verts if v.n_inf > sum(1 for b in v.bb if b != NO_BONE)]
    return {'objects': len(skin['objects']), 'bones': len(skin['objects']) - 1,
            'frames': skin['frames'], 'anim_flags': skin['anim_flags'], 'fps': skin['fps'],
            'vertices_by_kept_influences': {str(k): by_count[k] for k in sorted(by_count)},
            'vertices_over_4_influences': len(over),
            'vertices_losing_influences': len(dropped),
            'max_influences_in_file': max((v.n_inf for v in verts), default=0),
            'weight_u8_max_error': max((abs(q / 255 - w) for v in verts
                                        for q, w in zip(quantise_weights(v.bb, v.bw), v.bw)),
                                       default=0.0)}


def convert_bytes(data, original, mode, texture_entries, disk_files=None):
    """Convert one model file. ``original`` is its on-disk path ('GFX/map/radio.x'), ``mode`` is
    ``LoadMesh`` or ``LoadAnimMesh``, ``texture_entries`` the set of packed texture entry names
    that exist. ``disk_files`` (optional) is the set of normalised media paths that exist next to
    the models: a texture file named by a model that is not in it is a texture without frames
    (it has no canvas, see ``Loader.texture``); without it every texture file must exist.
    Returns {'path', 'data', 'meta0', 'meta1', 'stats', 'notes'}."""
    base = paths.normalise(original)
    model_dir = str(PurePosixPath(base).parent)
    model_dir = '' if model_dir == '.' else model_dir
    ext = base.rsplit('.', 1)[-1]
    if ext == 'x':
        root, loader = load_x(data, model_dir, original)
    elif ext == 'b3d':
        root, loader = load_b3d(data, model_dir, original, disk_files)
    else:
        raise MeshError(f'{original}: unsupported model format')
    skin = loader.skin
    if mode == 'LoadMesh':
        if skin:
            raise MeshError(f'{original}: a skinned mesh loaded with LoadMesh (collapseMesh '
                            'would drop the bones)')
        surfs = collapse(root)
        node = Node()
        nodes = [(node, -1, surfs)]
        kind, suffix = LOAD_COLLAPSED, '.m'
    elif mode == 'LoadAnimMesh':
        for e, _, _ in _flatten(root):
            if getattr(e, 'node_brush', None) is not None:
                raise MeshError(f'{original}: a node brush on a hierarchy that is kept')
        nodes = _flatten(root)
        kind, suffix = LOAD_HIERARCHY, '.h'
    else:
        raise MeshError(f'{original}: unknown load command {mode}')
    for _, _, ss in nodes:
        for s in ss:
            if len(s.verts) > MAX_SURFACE_VERTICES:
                raise MeshError(f'{original}: a surface needs {len(s.verts)} vertices, the limit '
                                f'is {MAX_SURFACE_VERTICES} (u16 indices, surface.h:29-31)')
    blob, stats = pack_entry(nodes, kind, skin)
    missing = sorted({t for t in stats['textures'] if t not in texture_entries})
    if missing:
        raise MeshError(f'{original}: texture entries that do not exist: {", ".join(missing)}')
    stats['textures'] = sorted(set(stats['textures']))
    if skin:
        stats['skin'] = _skin_stats(skin, nodes)
        stats['skin']['keys_overwritten'] = loader.keys_overwritten
        stats['skin']['key_counts'] = stats.pop('key_counts')
    notes = list(loader.notes)
    for t in stats['missing_textures']:
        notes.append(f'texture file {t} does not exist: the brush has no texture there '
                     '(cachedtexture.cpp:30-41)')
    return {'path': base + suffix, 'data': blob, 'meta0': stats['vertices'],
            'meta1': stats['triangles'], 'stats': stats, 'notes': notes}


def convert_file(job):
    """Picklable job for ``cli``: (source path, original path, mode, texture entry names,
    media files that exist or None)."""
    source, original, mode, texture_entries, disk_files = job
    with open(source, 'rb') as f:
        data = f.read()
    return convert_bytes(data, original, mode, frozenset(texture_entries),
                         None if disk_files is None else frozenset(disk_files))


# ---------------------------------------------------------------- what the code loads
MeshUse = namedtuple('MeshUse', 'mode file where')
# mode: 'LoadMesh' (collapsed) or 'LoadAnimMesh' (hierarchy kept); file: on-disk spelling;
# where: 'game.bb:2221 LoadMesh'
MESH_LOADERS = ('LoadMesh', 'LoadAnimMesh')


def collect_uses(inventory):
    """{file: [MeshUse]} for every .x/.b3d file ``game.bb`` loads, from the inventory's call sites
    (``server.bb`` is the multiplayer server and is not ported, D-104). A model file reached by
    any other command stops the build (no default, D-015)."""
    found = {}
    for ref in inventory['references']:
        files = [f for f in ref['matches'] if f.lower().endswith(('.x', '.b3d', '.3ds'))]
        if not files:
            continue
        where = f"{ref['source']}:{ref['line']}"
        if ref['loader'] not in MESH_LOADERS:
            raise MeshError(f"{where}: {ref['path']} is reached by {ref['loader']}, which is "
                            'not LoadMesh or LoadAnimMesh; the mesh converter cannot classify it')
        if ref['source'] != 'game.bb':
            continue
        for f in files:
            use = MeshUse(ref['loader'], f, f"{where} {ref['loader']}")
            if use not in found.setdefault(f, []):
                found[f].append(use)
    return found
