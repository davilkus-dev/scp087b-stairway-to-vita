"""Convert every mesh the game loads with the REAL converter (tools/assets/mesh.py) and list the sound lengths."""
import sys, os, struct, json, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parents[4]
OUT = Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(ROOT/'tools'))
from assets import mesh
import asset_inventory
class Any(frozenset):
    def __contains__(self, x): return True
BASE = ROOT/'reference/original/scp087b-ee-v4.1'
def files():
    m = {}
    for p in BASE.rglob('*'):
        if p.is_file(): m[p.relative_to(BASE).as_posix().lower()] = p
    return m
F = files()
import re
src = (BASE/'source/game.bb').read_bytes().decode('cp1252').replace('\r','')
uses = {}
for line in src.split('\n'):
    code = line.split(';')[0]
    for mm in re.finditer(r'(LoadMesh|LoadAnimMesh)\s*\(\s*"([^"]+)"', code, re.I):
        uses.setdefault(mm.group(2).replace('\\','/').lower(), set()).add('LoadAnimMesh' if mm.group(1).lower()=='loadanimmesh' else 'LoadMesh')
idx = []
for name, modes in sorted(uses.items()):
    p = F.get(name)
    if p is None: print('missing', name); continue
    for mode in sorted(modes):
        r = mesh.convert_bytes(p.read_bytes(), p.relative_to(BASE).as_posix(), mode, Any(), set(F))
        fn = r['path'].replace('/', '__')
        (OUT/fn).write_bytes(r['data'])
        idx.append((r['path'], fn, r['meta0'], r['meta1']))
(OUT/'meshes.txt').write_text(''.join(f'{a} {b} {c} {d}\n' for a,b,c,d in idx))
snd = []
for k, p in sorted(F.items()):
    if k.startswith('sfx/') and k.endswith('.ogg'):
        d = float(subprocess.run(['ffprobe','-v','error','-show_entries','format=duration','-of','csv=p=0',str(p)],capture_output=True,text=True).stdout.strip())
        snd.append(f'{d:.3f} {k}')
(OUT/'sounds.txt').write_text('\n'.join(snd)+'\n')
print(len(idx),'meshes',len(snd),'sounds')
