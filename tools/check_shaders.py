#!/usr/bin/env python3
"""Build check and staging of the baked game shaders (D-015, D-101, D-133).

The Shader Baker (tools/shader_baker/) writes one ``<program>.bin`` per program of
``src/engine/render/shader_programs.h`` plus ``manifest.json`` (the SHA-256 of every source, the vitaGL
commit, the size and SHA-256 of every binary). The maintainer commits them to ``tools/shader_baker/baked/``.

This tool decides, before the game package is built, whether those files still belong to the sources:

* every program of the table has a manifest entry and a binary, and the manifest lists nothing else;
* every shader source file of the table exists, and no source file in the shader folder is unused;
* the manifest records the SHA-256 of the current sources, so an edited shader is *stale*;
* the manifest was baked with the vitaGL commit that ``third_party/vitaGL`` pins now;
* each binary has the SHA-256 and size the manifest records and a valid envelope (the file format of
  tools/stage_boot_shader.py, checked by it).

Anything wrong stops the build with a message that names the program. There is no fallback and no
"build anyway": a stale binary is never shipped. With ``--stage DIR`` the checked binaries are copied to
``DIR/<program>.bin`` for the package (``app0:assets/shaders/<program>.bin``).

    python3 tools/check_shaders.py --list                 program names of the table, one per line
    python3 tools/check_shaders.py --list-files           every shader source path, one per line
    python3 tools/check_shaders.py --stage DIR [--vitagl-commit SHA]
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stage_boot_shader import stage  # noqa: E402

SHADER_DIR = ROOT / 'src/engine/render/shaders'
PROGRAM_TABLE = ROOT / 'src/engine/render/shader_programs.h'
BAKED_DIR = ROOT / 'tools/shader_baker/baked'
VITAGL_DIR = ROOT / 'third_party/vitaGL'
MANIFEST_FORMAT = 1
SOURCE_SUFFIXES = ('.vert', '.frag')
HOW_TO_BAKE = 'Re-bake with the Shader Baker and commit the new files: tools/shader_baker/README.md'

# One program per line in the table: {"name", "vertex file", "fragment file",
_PROGRAM_LINE = re.compile(r'^\s*\{"([a-z0-9_]+)",\s*"([a-z0-9_]+\.(?:vert|frag))",\s*"([a-z0-9_]+\.(?:vert|frag))",')


class Program:
    def __init__(self, name, vertex, fragment):
        self.name, self.vertex, self.fragment = name, vertex, fragment

    @property
    def sources(self):
        """Distinct source file names, vertex first (a stage shared by two programs is listed once)."""
        return [self.vertex] if self.vertex == self.fragment else [self.vertex, self.fragment]


def read_table(path=PROGRAM_TABLE):
    programs = []
    for line in Path(path).read_text(encoding='utf-8').splitlines():
        match = _PROGRAM_LINE.match(line)
        if match:
            programs.append(Program(*match.groups()))
    return programs


def sha256_of(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class SubmoduleNotInitialised(ValueError):
    """third_party/vitaGL is an empty folder: its commit cannot be read."""


def pinned_vitagl_commit(directory=VITAGL_DIR):
    # An uninitialised submodule is an empty folder inside the main repository, and `git -C <folder> rev-parse
    # HEAD` would then quietly return the main repository's commit. Read the commit only when the folder is the
    # top of its own checkout.
    top = subprocess.run(['git', '-C', str(directory), 'rev-parse', '--show-toplevel'],
                         capture_output=True, text=True)
    if top.returncode != 0 or Path(top.stdout.strip()).resolve() != Path(directory).resolve():
        raise SubmoduleNotInitialised(f'{directory} is not initialised: run '
                                      f'git submodule update --init third_party/vitaGL')
    result = subprocess.run(['git', '-C', str(directory), 'rev-parse', 'HEAD'],
                            capture_output=True, text=True)
    if result.returncode != 0:
        raise ValueError(f'could not read the vitaGL commit of {directory}: {result.stderr.strip()}')
    return result.stdout.strip()


def _short(digest):
    return digest[:12] if isinstance(digest, str) else str(digest)


def check(table=PROGRAM_TABLE, shader_dir=SHADER_DIR, baked_dir=BAKED_DIR, vitagl_commit=None):
    """Return a list of (program, message) problems; empty when everything is current. ``program`` is
    '(set)' for a problem that belongs to no single program."""
    problems = []
    programs = read_table(table)
    shader_dir, baked_dir = Path(shader_dir), Path(baked_dir)
    if not programs:
        return [('(set)', f'no program found in {table}')]
    names = [p.name for p in programs]
    for name in sorted({n for n in names if names.count(n) > 1}):
        problems.append((name, 'listed twice in the program table'))

    # Source files: all there, none unused.
    used = set()
    for program in programs:
        for source in program.sources:
            used.add(source)
            if not (shader_dir / source).is_file():
                problems.append((program.name, f'source {source} is missing from {shader_dir}'))
    for path in sorted(shader_dir.iterdir()) if shader_dir.is_dir() else []:
        if path.suffix in SOURCE_SUFFIXES and path.name not in used:
            problems.append(('(set)', f'{path.name} is in {shader_dir} but no program of the table uses it'))

    manifest_path = baked_dir / 'manifest.json'
    if not manifest_path.is_file():
        for program in programs:
            problems.append((program.name, f'never baked: {manifest_path} is missing. {HOW_TO_BAKE}'))
        return problems
    try:
        manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
        entries = {entry['name']: entry for entry in manifest['programs']}
        if manifest['format'] != MANIFEST_FORMAT:
            problems.append(('(set)', f'manifest format {manifest["format"]}, expected {MANIFEST_FORMAT}'))
        recorded_commit = manifest['vitagl_commit']
    except (ValueError, KeyError, TypeError) as error:
        problems.append(('(set)', f'{manifest_path} is not a valid manifest ({error!r}). {HOW_TO_BAKE}'))
        return problems

    if vitagl_commit is not None and recorded_commit != vitagl_commit:
        problems.append(('(set)', f'baked with vitaGL {_short(recorded_commit)}, third_party/vitaGL is at '
                                  f'{_short(vitagl_commit)}: every binary is stale. {HOW_TO_BAKE}'))
    for name in sorted(set(entries) - set(names)):
        problems.append((name, f'is in manifest.json but not in the program table. {HOW_TO_BAKE}'))

    for program in programs:
        entry = entries.get(program.name)
        if entry is None:
            problems.append((program.name, f'is in the program table but not in manifest.json: never baked. {HOW_TO_BAKE}'))
            continue
        recorded = entry.get('sources', {})
        for source in program.sources:
            path = shader_dir / source
            if not path.is_file():
                continue
            if source not in recorded:
                problems.append((program.name, f'manifest.json has no hash for {source}. {HOW_TO_BAKE}'))
            elif recorded[source] != sha256_of(path):
                problems.append((program.name, f'stale: {source} changed after the bake (manifest '
                                               f'{_short(recorded[source])}, now {_short(sha256_of(path))}). {HOW_TO_BAKE}'))
        for source in sorted(set(recorded) - set(program.sources)):
            problems.append((program.name, f'manifest.json lists {source}, which the table does not use. {HOW_TO_BAKE}'))
        binary = baked_dir / f'{program.name}.bin'
        if entry.get('binary') != f'{program.name}.bin':
            problems.append((program.name, f'manifest names the file {entry.get("binary")!r}, expected {program.name}.bin'))
        if not binary.is_file():
            problems.append((program.name, f'{binary.name} is missing from {baked_dir}. {HOW_TO_BAKE}'))
            continue
        data = binary.read_bytes()
        if entry.get('size') != len(data):
            problems.append((program.name, f'{binary.name} is {len(data)} bytes, manifest says {entry.get("size")}'))
        if entry.get('sha256') != hashlib.sha256(data).hexdigest():
            problems.append((program.name, f'{binary.name} does not match the SHA-256 in manifest.json (edited or '
                                           f'copied from another bake)'))
    return problems


def stage_programs(out_dir, table=PROGRAM_TABLE, shader_dir=SHADER_DIR, baked_dir=BAKED_DIR, vitagl_commit=None):
    """Run ``check``; if it is clean validate each envelope and copy the binaries to ``out_dir``. Returns the
    list of problems (nothing is written when it is not empty)."""
    problems = check(table, shader_dir, baked_dir, vitagl_commit)
    if problems:
        return problems
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    for program in read_table(table):
        try:
            stage(Path(baked_dir) / f'{program.name}.bin', out_dir / f'{program.name}.bin')
        except (OSError, ValueError) as error:
            problems.append((program.name, f'invalid baked binary: {error}. {HOW_TO_BAKE}'))
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--list', action='store_true', help='print the program names of the table')
    group.add_argument('--list-files', action='store_true', help='print the shader source paths of the table')
    group.add_argument('--stage', metavar='DIR', help='check, then copy the baked binaries to DIR')
    parser.add_argument('--vitagl-commit', help='the pinned vitaGL commit (default: git rev-parse HEAD of third_party/vitaGL)')
    args = parser.parse_args(argv)
    try:
        if args.list or args.list_files:
            programs = read_table()
            if not programs:
                sys.exit(f'[shaders] no program found in {PROGRAM_TABLE}')
            if args.list:
                print('\n'.join(p.name for p in programs))
            else:
                print('\n'.join(sorted({str(SHADER_DIR / s) for p in programs for s in p.sources})))
            return
        commit = args.vitagl_commit or pinned_vitagl_commit()
        problems = stage_programs(args.stage, vitagl_commit=commit)
    except (OSError, ValueError) as error:
        sys.exit(f'[shaders] {error}')
    if problems:
        lines = [f'[shaders] {program}: {message}' for program, message in problems]
        sys.exit('\n'.join(lines + ['[shaders] The game package was not built: a stale or missing baked shader is '
                                    'never shipped (D-015, D-133).']))
    print(f'[shaders] OK: {len(read_table())} baked programs checked and staged in {args.stage}')


if __name__ == '__main__':
    main()
