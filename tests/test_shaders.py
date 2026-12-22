"""Host tests for the shader set (M3 step 3.1, D-133). Nothing here compiles a shader: the shaders can only be
compiled on the developer's Vita (tools/shader_baker/). These tests check what a host can:

* the program table, the shader sources, the baker's package list and the game's source list agree;
* each shader source declares the attributes, uniforms and varyings the table (and the renderer) expects,
  and every declared uniform is used (the compiler drops unused ones, which the baker would report);
* tools/check_shaders.py accepts a consistent bake and names the program of every kind of stale or missing
  file, and the manifest the baker's C++ writer produces is accepted by it (compiled on the host);
* SHA-256 of the baker (tools/shader_baker/sha256.h) matches hashlib (compiled on the host);
* the converted packs need exactly the baked world variants (the real pipeline output).

The two host compilations test header-only plain C++ (no Vita, no vitaGL): they are not a build of the game
(D-110). They are skipped, and the skip says so, if no C++ compiler is installed.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import check_shaders  # noqa: E402
import shader_variants  # noqa: E402
from assets import cli, plan  # noqa: E402

SHADER_DIR = ROOT / 'src/engine/render/shaders'
TABLE = ROOT / 'src/engine/render/shader_programs.h'
BAKER_DIR = ROOT / 'tools/shader_baker'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

_ENTRY = re.compile(r'\{\s*"(\w+)",\s*"([\w.]+)",\s*"([\w.]+)",\s*\{([^}]*)\},\s*\{([^}]*)\}\s*\}', re.S)
RESERVED = {'texture', 'matrix', 'sampler', 'half', 'fixed', 'input', 'output', 'sample', 'shader', 'vector',
            'int', 'float', 'bool', 'static', 'const', 'in', 'out', 'inout', 'discard', 'main'}


def parse_full_table():
    """[(name, vertex, fragment, [attributes], [uniforms])] from the C++ table, with the real limits."""
    text = TABLE.read_text()
    body = text[text.index('kPrograms[] = {'):]
    programs = []
    for name, vertex, fragment, attrs, unis in _ENTRY.findall(body):
        programs.append((name, vertex, fragment, re.findall(r'"(\w+)"', attrs), re.findall(r'"(\w+)"', unis)))
    return programs


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


# Reserved words of the Vita's shader compiler (SceShaccCg, the compiler behind libshacccg.suprx that the Shader Baker runs).
# Where the list comes from (nothing ships the compiler's own list): (1) the first bake of world_skinned (M4 step 4.2) failed with
# "expected an identifier but found keyword 'row'" for a local variable called `row`, so `row` is one; (2) vitaGL renames `texture`,
# `sampler` and `matrix` because they are "reserved keywords in CG" (third_party/vitaGL/source/custom_shaders.c:2882); (3) the
# remaining words are the reserved words of NVIDIA's Cg language (Cg Toolkit reference manual, "Reserved words"; written from
# memory, not checked against the text here), which SceShaccCg derives from. A word below is never legal in our sources, as an
# identifier or otherwise: the dialect uses `float` types only (no `half` / `fixed`), no `discard`, no structs, no `matrix` types.
FORBIDDEN_WORDS = (
    'row', 'column', 'row_major', 'column_major', 'packed', 'sampler', 'texture', 'matrix', 'vector', 'string', 'half', 'fixed',
    'double', 'technique', 'pass', 'interface', 'register', 'struct', 'class', 'template', 'typedef', 'namespace', 'asm',
    'asm_fragment', 'auto', 'bool', 'break', 'case', 'catch', 'char', 'compile', 'const', 'const_cast', 'continue', 'decl',
    'default', 'delete', 'discard', 'do', 'dword', 'emit', 'enum', 'explicit', 'extern', 'friend', 'get', 'goto', 'inline',
    'long', 'mutable', 'new', 'operator', 'private', 'protected', 'public', 'reinterpret_cast', 'short', 'signed', 'sizeof',
    'snorm', 'static', 'static_cast', 'switch', 'this', 'throw', 'try', 'typeid', 'typename', 'union', 'unorm', 'unsigned',
    'using', 'virtual', 'volatile', 'while',
)
# Keywords our sources do use, only in their own place: the parameter qualifiers (`float4 out name : SEM`, never a name) and
# the language words below. Everything else that looks like a word must not be one of FORBIDDEN_WORDS.
ALLOWED_KEYWORDS = ('uniform', 'void', 'float', 'int', 'return', 'if', 'else', 'for', 'in', 'out', 'inout', 'true', 'false')
TYPE_WORDS = r'(?:float[1-4]?(?:x[1-4])?|int[1-4]?|sampler2D)'


def main_signature(text):
    """The parameter strings of main(...)."""
    start = text.index('main(') + len('main(')
    depth, end = 1, start
    while depth:
        depth += {'(': 1, ')': -1}.get(text[end], 0)
        end += 1
    return [p.strip() for p in text[start:end - 1].split(',') if p.strip()]


def declared_uniforms(text):
    return re.findall(r'^\s*uniform\s+(\w+)\s+(\w+)\s*(?:\[[^\]]*\])?\s*(?::\s*(\w+))?\s*;', text, re.M)


def vertex_interface(text):
    """(attributes in order, [(type, name, semantic)] of the outputs)."""
    attributes, outputs = [], []
    for param in main_signature(text):
        match = re.fullmatch(r'(\w+)\s+out\s+(\w+)\s*:\s*(\w+)', param)
        if match:
            outputs.append(match.groups())
        else:
            plain = re.fullmatch(r'(\w+)\s+(\w+)', param)
            assert plain, f'cannot read vertex parameter {param!r}'
            attributes.append(plain.group(2))
    return attributes, outputs


def fragment_inputs(text):
    return [re.fullmatch(r'(\w+)\s+(\w+)\s*:\s*(\w+)', p).groups() for p in main_signature(text)]


class TestTableSourcesAndPackaging(unittest.TestCase):
    def setUp(self):
        self.table = parse_full_table()

    def test_table_is_parsed_whole(self):
        # The same lines check_shaders.py reads; the Id enum and kPrograms must have the same length
        # (the C++ static_assert checks it too).
        self.assertEqual([p[0] for p in self.table], [p.name for p in check_shaders.read_table()])
        text = TABLE.read_text()
        enum = re.search(r'enum class Id : unsigned \{([^}]*)\}', text, re.S).group(1)
        self.assertEqual(len(re.findall(r'\w+', enum)) - 1, len(self.table))  # minus Count
        limits = {k: int(v) for k, v in re.findall(r'constexpr std::size_t (kMax\w+) = (\d+);', text)}
        for name, _, _, attrs, unis in self.table:
            self.assertLessEqual(len(attrs), limits['kMaxAttributes'], name)
            self.assertLessEqual(len(unis), limits['kMaxUniforms'], name)
            self.assertEqual(len(set(attrs)), len(attrs), name)
            self.assertEqual(len(set(unis)), len(unis), name)
        self.assertEqual(len({p[0] for p in self.table}), len(self.table))

    def test_sources_exist_and_none_is_unused(self):
        used = {s for p in self.table for s in (p[1], p[2])}
        on_disk = {f.name for f in SHADER_DIR.iterdir() if f.suffix in ('.vert', '.frag')}
        self.assertEqual(used, on_disk)
        self.assertTrue(all('never baked' in m for _, m in check_shaders.check(baked_dir=Path('/nonexistent'))))
        self.assertFalse([p for p in check_shaders.check(baked_dir=Path('/nonexistent'))
                          if 'is missing from' in p[1] and 'source' in p[1]])

    def test_baker_vpk_and_game_source_lists(self):
        used = {s for p in self.table for s in (p[1], p[2])}
        cmake = (ROOT / 'tools/graphics_probe/CMakeLists.txt').read_text()
        listed = set(re.search(r'set\(GAME_SHADER_SOURCES\n(.*?)\n\)', cmake, re.S).group(1).split())
        self.assertEqual(listed, used)
        top = (ROOT / 'CMakeLists.txt').read_text()
        self.assertEqual(top.count('src/engine/render/shader_registry.cpp'), 1)
        self.assertIn('--stage "${GAME_SHADER_DIR}"', top)
        self.assertIn('assets/shaders/${program}.bin', top)

    def test_sources_follow_the_documented_dialect(self):
        for name, vertex, fragment, attributes, uniforms in self.table:
            with self.subTest(program=name):
                vtext = strip_comments((SHADER_DIR / vertex).read_text())
                ftext = strip_comments((SHADER_DIR / fragment).read_text())
                self.assertTrue(re.search(r'\bvoid\s+main\(', vtext), vertex)
                self.assertTrue(re.search(r'\bfloat4\s+main\(', ftext), fragment)
                for text in (vtext, ftext):
                    self.assertNotIn('discard', text)   # no variant discards (D-133)
                    self.assertNotIn('#', text)         # no preprocessor: nothing the host cannot read
                v_attributes, v_outputs = vertex_interface(vtext)
                self.assertEqual(v_attributes, attributes)
                position = [o for o in v_outputs if o[2] == 'POSITION']
                self.assertEqual([(o[0]) for o in position], ['float4'])
                varyings = sorted((t, s) for t, _, s in v_outputs if s != 'POSITION')
                self.assertEqual(varyings, sorted((t, s) for t, _, s in fragment_inputs(ftext)))
                declared = {}
                for text in (vtext, ftext):
                    for kind, uname, semantic in declared_uniforms(text):
                        self.assertNotIn(uname, declared, f'{uname} is declared in both stages')
                        self.assertNotIn(uname, RESERVED)
                        declared[uname] = (kind, semantic)
                        # Declaration plus at least one use: the compiler drops unused uniforms.
                        self.assertGreaterEqual(len(re.findall(rf'\b{uname}\b', text)), 2, f'{uname} is unused')
                self.assertEqual(sorted(declared), sorted(uniforms))
                samplers = sorted((s, n) for n, (k, s) in declared.items() if k == 'sampler2D')
                self.assertEqual([s for s, _ in samplers], [f'TEXUNIT{i}' for i in range(len(samplers))])
                self.assertEqual([n for _, n in samplers], [f'tex{i}' for i in range(len(samplers))])
                for param in main_signature(vtext) + main_signature(ftext):
                    self.assertNotIn(param.split()[-1] if ':' not in param else param.split(':')[0].split()[-1],
                                     RESERVED)

    def test_all_programs_share_the_attribute_names_the_renderer_will_use(self):
        # position first (3 floats in the world programs, 2 in the 2D and full-screen ones), then uv0, then uv1.
        # world_skinned (M4 step 4.2, D-140) has no second UV set: attributes 2 and 3 are the bone numbers and weights.
        # world_ffp_bump (OB-002, D-183) neither: they are the tangent and bitangent.
        order = ['position', 'uv0', 'uv1']
        for name, _, _, attrs, _ in self.table:
            if name == 'world_skinned':
                self.assertEqual(attrs, ['position', 'uv0', 'boneIds', 'boneWeights'], name)
            elif name == 'world_ffp_bump':
                self.assertEqual(attrs, ['position', 'uv0', 'tangent', 'bitangent'], name)
            else:
                self.assertEqual(attrs, order[:len(attrs)], name)

    def test_no_shader_uses_a_reserved_word_of_the_vita_compiler_as_an_identifier(self):
        # M4 step 4.2: `int row` stopped the first bake of world_skinned. The words are listed above with their source.
        for path in sorted(SHADER_DIR.iterdir()):
            if path.suffix not in ('.vert', '.frag'):
                continue
            code = strip_comments(path.read_text())
            words = set(re.findall(r'[A-Za-z_][A-Za-z0-9_]*', code))
            self.assertEqual(sorted(words & set(FORBIDDEN_WORDS)), [], path.name)
            # `in`, `out`, `inout` are qualifiers: they may only stand next to a type (`float4 out name`, `in float x`), never
            # as a name of their own.
            for word in ('in', 'out', 'inout'):
                for m in re.finditer(rf'\b{word}\b', code):
                    before = code[:m.start()].rstrip()
                    after = code[m.end():].lstrip()
                    ok = re.search(TYPE_WORDS + r'$', before) or re.match(TYPE_WORDS + r'\b', after)
                    self.assertTrue(ok, f'{path.name}: "{word}" is not next to a type')
        # the checker catches the case of the first bake
        self.assertIn('row', set(re.findall(r'[A-Za-z_]\w*', 'int row = 1;')) & set(FORBIDDEN_WORDS))

    def test_game_never_compiles_a_shader(self):
        for path in (ROOT / 'src').rglob('*'):
            if path.suffix in ('.cpp', '.h'):
                text = strip_comments(path.read_text())   # the comments say "no glCompileShader"
                for call in ('glCompileShader', 'glShaderSource', 'glCreateShader', 'glBegin', 'GL_LIGHTING'):
                    self.assertNotIn(call, text, f'{path} uses {call} (D-101)')


# Programs whose first bake is awaited (see TestStaleCheck.test_committed_bake_is_current). Empty once committed.
PENDING_BAKE = ('world_ffp_bump',)  # OB-002 (D-183)


class TestStaleCheck(unittest.TestCase):
    """check_shaders.py on a fixture: real sources and table, fake (valid envelope) binaries."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.shaders = root / 'shaders'
        shutil.copytree(SHADER_DIR, self.shaders)
        self.table = root / 'shader_programs.h'
        shutil.copy2(TABLE, self.table)
        self.baked = root / 'baked'
        self.baked.mkdir()
        self.out = root / 'staged'
        self.commit = 'a' * 40
        self.programs = check_shaders.read_table(self.table)
        entries = []
        for program in self.programs:
            payload = (program.name * 20).encode()
            checksum = 2166136261
            for byte in payload:
                checksum = ((checksum ^ byte) * 16777619) & 0xffffffff
            data = struct.pack('<4sII', b'VBP1', len(payload), checksum) + payload
            (self.baked / f'{program.name}.bin').write_bytes(data)
            entries.append({'name': program.name, 'binary': f'{program.name}.bin', 'size': len(data),
                            'sha256': hashlib.sha256(data).hexdigest(),
                            'sources': {s: check_shaders.sha256_of(self.shaders / s) for s in program.sources}})
        self.manifest = {'format': 1, 'baker': 'DAVG00088', 'vitagl_commit': self.commit, 'programs': entries}
        self.write_manifest()

    def write_manifest(self):
        (self.baked / 'manifest.json').write_text(json.dumps(self.manifest))

    def check(self):
        return check_shaders.check(self.table, self.shaders, self.baked, self.commit)

    def messages(self):
        return [f'{p}: {m}' for p, m in self.check()]

    def test_consistent_set_passes_and_stages_every_binary(self):
        self.assertEqual(self.check(), [])
        self.assertEqual(check_shaders.stage_programs(self.out, self.table, self.shaders, self.baked, self.commit), [])
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), sorted(f'{p.name}.bin' for p in self.programs))
        for program in self.programs:
            self.assertEqual((self.out / f'{program.name}.bin').read_bytes(),
                             (self.baked / f'{program.name}.bin').read_bytes())

    def test_edited_source_is_stale_and_names_every_program_that_uses_it(self):
        with open(self.shaders / 'ui_2d.vert', 'a') as f:
            f.write('// edited\n')
        problems = self.check()
        self.assertEqual(sorted(p for p, _ in problems), ['ui_2d', 'ui_text'])  # the stage ui_text shares
        self.assertTrue(all('stale' in m and 'ui_2d.vert' in m for _, m in problems))
        self.assertTrue(all('README.md' in m for _, m in problems))
        self.assertFalse(self.out.exists())
        self.assertTrue(check_shaders.stage_programs(self.out, self.table, self.shaders, self.baked, self.commit))
        self.assertFalse(self.out.exists())     # nothing is staged from a stale set

    def test_vitagl_commit_change_makes_everything_stale(self):
        problems = check_shaders.check(self.table, self.shaders, self.baked, 'b' * 40)
        self.assertEqual(len(problems), 1)
        self.assertIn('vitaGL', problems[0][1])
        self.assertIn('stale', problems[0][1])

    def test_missing_manifest_and_missing_binary(self):
        (self.baked / 'world_ffp.bin').unlink()
        self.assertTrue(any(m.startswith('world_ffp: ') and 'world_ffp.bin is missing' in m for m in self.messages()))
        (self.baked / 'manifest.json').unlink()
        problems = self.check()
        self.assertEqual([p for p, _ in problems], [p.name for p in self.programs])   # every program is named
        self.assertTrue(all('never baked' in m for _, m in problems))

    def test_binary_edits_and_wrong_sizes_are_found(self):
        path = self.baked / 'sign_text.bin'
        data = bytearray(path.read_bytes())
        data[-1] ^= 1
        path.write_bytes(bytes(data))
        self.assertTrue(any(m.startswith('sign_text: ') and 'SHA-256' in m for m in self.messages()))
        self.manifest['programs'][2]['sha256'] = hashlib.sha256(bytes(data)).hexdigest()   # a re-hashed corruption
        self.write_manifest()
        self.assertEqual(self.check(), [])  # the manifest agrees, the envelope check finds the damage
        problems = check_shaders.stage_programs(self.out, self.table, self.shaders, self.baked, self.commit)
        self.assertEqual([p for p, _ in problems], ['sign_text'])
        self.assertIn('checksum', problems[0][1])

    def test_program_set_must_match_in_both_directions(self):
        removed = self.manifest['programs'].pop(0)
        self.manifest['programs'].append({**removed, 'name': 'ghost', 'binary': 'ghost.bin'})
        self.write_manifest()
        msgs = self.messages()
        self.assertTrue(any(m.startswith('world_ffp: ') and 'never baked' in m for m in msgs))
        self.assertTrue(any(m.startswith('ghost: ') and 'not in the program table' in m for m in msgs))

    def test_unused_source_and_unlisted_hash(self):
        (self.shaders / 'extra.frag').write_text('float4 main() { return 0; }\n')
        self.assertTrue(any('extra.frag' in m and 'no program' in m for m in self.messages()))
        (self.shaders / 'extra.frag').unlink()
        del self.manifest['programs'][0]['sources']['world_ffp.frag']
        self.write_manifest()
        self.assertTrue(any(m.startswith('world_ffp: ') and 'no hash for world_ffp.frag' in m for m in self.messages()))

    def test_cli_message_names_the_program_and_exits_non_zero(self):
        # The repository itself: either a consistent committed bake, or a stop that names the programs.
        result = subprocess.run([sys.executable, str(ROOT / 'tools/check_shaders.py'), '--stage', str(self.out),
                                 '--vitagl-commit', self.commit], capture_output=True, text=True)
        baked = ROOT / 'tools/shader_baker/baked/manifest.json'
        if baked.exists():
            self.skipTest('a bake is committed; test_committed_bake_is_current covers it')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('[shaders]', result.stderr)
        for program in self.programs:
            self.assertIn(f'[shaders] {program.name}: never baked', result.stderr)
        self.assertIn('never shipped', result.stderr)

    def test_committed_bake_is_current(self):
        if not (ROOT / 'tools/shader_baker/baked/manifest.json').exists():
            self.skipTest('no bake committed yet: the owner bakes on the Vita, the maintainer commits the files')
        try:
            commit = check_shaders.pinned_vitagl_commit()
        except check_shaders.SubmoduleNotInitialised as error:
            self.skipTest(str(error))
        problems = check_shaders.check(vitagl_commit=commit)
        # Programs that are in the table but whose bake is not committed yet (the owner bakes on the Vita, the
        # maintainer commits the files and then empties this set): M4 step 4.2 adds world_skinned. Anything else is stale.
        unexpected = [(program, m) for program, m in problems
                      if not (program in PENDING_BAKE and 'never baked' in m)]
        self.assertEqual(unexpected, [])

    def test_uninitialised_submodule_is_reported_not_misread(self):
        # An empty folder inside this repository must not yield this repository's own commit.
        with tempfile.TemporaryDirectory(dir=ROOT / 'build' if (ROOT / 'build').is_dir() else ROOT) as empty:
            with self.assertRaises(check_shaders.SubmoduleNotInitialised) as caught:
                check_shaders.pinned_vitagl_commit(empty)
            self.assertIn('git submodule update --init third_party/vitaGL', str(caught.exception))


@unittest.skipUnless(CXX, 'no C++ compiler on this host: the two host compilations are skipped')
class TestBakerHeadersOnTheHost(unittest.TestCase):
    """tools/shader_baker/sha256.h and manifest.h are plain C++; compile them for a host test."""

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        root = Path(cls.temp.name)
        (root / 'sha.cpp').write_text('''
#include "sha256.h"
#include <cstdio>
#include <string>
int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        std::string data(static_cast<size_t>(std::atoi(argv[i])), '\\0');
        for (size_t k = 0; k < data.size(); ++k) data[k] = static_cast<char>((k * 131 + 7) & 0xff);
        // Feed in uneven pieces to exercise the block buffering.
        sha256::Hasher hasher;
        size_t at = 0, step = 1;
        while (at < data.size()) { size_t n = std::min(step, data.size() - at); hasher.Update(data.data() + at, n); at += n; step = step * 3 + 1; }
        std::puts(hasher.Finish().c_str());
    }
}
''')
        (root / 'manifest.cpp').write_text('''
#include "manifest.h"
#include <cstdio>
#include <cstdlib>
int main(int argc, char **argv) {
    // argv: commit, then per program: name vertexFile vertexSha fragmentFile fragmentSha size sha
    std::vector<shader_manifest::Entry> entries;
    for (int i = 2; i + 6 < argc + 0; i += 7) {
        shader_manifest::Entry e;
        e.name = argv[i]; e.binary = e.name + ".bin";
        e.vertexFile = argv[i + 1]; e.vertexSha = argv[i + 2];
        e.fragmentFile = argv[i + 3]; e.fragmentSha = argv[i + 4];
        e.size = static_cast<size_t>(std::atoi(argv[i + 5])); e.sha256 = argv[i + 6];
        entries.push_back(e);
    }
    std::fputs(shader_manifest::Make(argv[1], entries).c_str(), stdout);
}
''')
        for name in ('sha', 'manifest'):
            subprocess.run([CXX, '-std=c++17', '-Wall', '-Wextra', '-O1', '-I', str(BAKER_DIR), '-o', str(root / name),
                            str(root / f'{name}.cpp')], check=True)
        cls.root = root

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_sha256_matches_hashlib_around_block_boundaries(self):
        sizes = [0, 1, 3, 55, 56, 57, 63, 64, 65, 119, 120, 128, 1000, 4097]
        out = subprocess.run([str(self.root / 'sha')] + [str(n) for n in sizes], capture_output=True, text=True,
                             check=True).stdout.split()
        for size, got in zip(sizes, out):
            data = bytes((k * 131 + 7) & 0xff for k in range(size))
            self.assertEqual(got, hashlib.sha256(data).hexdigest(), f'{size} bytes')
        self.assertEqual(out[0], 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855')

    def test_baker_manifest_is_read_by_the_checker(self):
        with tempfile.TemporaryDirectory() as temp:
            baked = Path(temp) / 'baked'
            baked.mkdir()
            programs = check_shaders.read_table()
            args = ['c' * 40]
            for program in programs:
                payload = program.name.encode() * 9
                checksum = 2166136261
                for byte in payload:
                    checksum = ((checksum ^ byte) * 16777619) & 0xffffffff
                data = struct.pack('<4sII', b'VBP1', len(payload), checksum) + payload
                (baked / f'{program.name}.bin').write_bytes(data)
                args += [program.name, program.vertex, check_shaders.sha256_of(SHADER_DIR / program.vertex),
                         program.fragment, check_shaders.sha256_of(SHADER_DIR / program.fragment),
                         str(len(data)), hashlib.sha256(data).hexdigest()]
            text = subprocess.run([str(self.root / 'manifest')] + args, capture_output=True, text=True,
                                  check=True).stdout
            (baked / 'manifest.json').write_text(text)
            parsed = json.loads(text)
            self.assertEqual((parsed['format'], parsed['vitagl_commit']), (1, 'c' * 40))
            self.assertEqual([p['name'] for p in parsed['programs']], [p.name for p in programs])
            self.assertEqual(check_shaders.check(baked_dir=baked, vitagl_commit='c' * 40), [])
            # ui_text shares ui_2d.vert: one source hash, not two.
            ui_text = next(p for p in parsed['programs'] if p['name'] == 'ui_text')
            self.assertEqual(sorted(ui_text['sources']), ['ui_2d.vert', 'ui_text.frag'])
            # One changed byte in a source is found.
            args2 = list(args)
            args2[args2.index('world_ffp') + 2] = '0' * 64
            (baked / 'manifest.json').write_text(subprocess.run([str(self.root / 'manifest')] + args2,
                                                                capture_output=True, text=True, check=True).stdout)
            problems = check_shaders.check(baked_dir=baked, vitagl_commit='c' * 40)
            self.assertEqual([p for p, _ in problems], ['world_ffp'])


@unittest.skipUnless(plan.GAME_DIR.is_dir(), 'reference/original not present')
class TestWorldVariantsOfTheRealData(unittest.TestCase):
    """Runs the real asset pipeline (about 30 s) and enumerates what the world shader has to do."""

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.out = Path(cls.temp.name)
        cli.build(plan.GAME_DIR, plan.OVERLAY_DIR, cls.out, jobs=os.cpu_count() or 1)
        cls.counts, cls.unsupported, cls.details = shader_variants.enumerate_variants(cls.out)
        cls.textures = shader_variants.read_textures(cls.out)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_every_surface_is_covered_by_a_baked_program(self):
        self.assertEqual(self.unsupported, [])
        programs = {p.name for p in check_shaders.read_table()}
        self.assertTrue({shader_variants.WORLD_1TEX, shader_variants.WORLD_2TEX_UV2} <= programs)
        self.assertEqual(dict(self.counts), {'world_ffp': 115, 'world_ffp_lm': 17, 'world_skinned': 1})

    def test_the_variants_that_are_not_baked_are_not_needed(self):
        # No texture is masked, none needs another blend than multiply, no surface has vertex colours,
        # fx bits or zero textures (outside the skinned mesh whose texture the game sets per instance).
        surfaces = shader_variants.read_all_surfaces(self.out)
        static = [s for s in surfaces if not s.skinned]
        self.assertEqual(len(static), 132)
        self.assertFalse([s for s in static if s.vertex_flags & 1 or s.fx != 0 or s.blend != 0])
        self.assertEqual({t['blend'] for s in static for t in s.textures}, {2})
        self.assertEqual(sorted({s.texture_count for s in static}), [1, 2])
        self.assertFalse([name for name, info in self.textures.items() if info['flags'] & shader_variants.TEXFLAG_MASK])
        lightmapped = [s for s in static if s.texture_count == 2]
        self.assertTrue(all(s.mesh == 'gfx/endingscene.b3d.m' and s.vertex_flags & 2 for s in lightmapped))
        self.assertTrue(all(not s.textures[0]['uv_set2'] and s.textures[1]['uv_set2'] for s in lightmapped))

    def test_alpha_textures_are_the_four_glimpse_sprites(self):
        alpha = sorted(n for n, i in self.textures.items() if i['flags'] & shader_variants.TEXFLAG_ALPHA)
        self.assertEqual(alpha, [f'gfx/npc/glimpse{k}.png.t11' for k in range(1, 5)])


if __name__ == '__main__':
    unittest.main()
