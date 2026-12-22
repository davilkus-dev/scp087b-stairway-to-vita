"""Overlay of src/: copies of the files that can play the original's numbers where a repair changed them (orig=1, or
origX / origL / origT / origV). With none of those set the copies behave exactly like src/. The balance numbers need no
copies: they are the game's own table (src/game/balance.h, tune::Column)."""
import re,shutil,sys
from pathlib import Path
R=Path(__file__).resolve().parents[4]/'src'; O=Path(sys.argv[1]) # the folder for the copies; it is emptied first
if O.exists(): shutil.rmtree(O)
files={}
def f(p):
    if p not in files: files[p]=(R/p).read_text()
    return p
def rep(p,old,new,count=1):
    f(p); n=files[p].count(old); assert n>=1 and (count==0 or n==count),(p,old,n); files[p]=files[p].replace(old,new)
E='game/events/'
# the original's numbers that the repairs changed: StartX/EndX Int 8/0 where the repair did not compensate
for a in ['act_attention','act_lights','act_run','act_run_2','act_run_3','act_run_4','act_flash','act_charge173','act_spider','act_steps','act_breath','act_roar','act_173','act_behind','act_cell_2']:
    p=E+a+'.h'; f(p)
    if 'env.startX, EndX = env.endX' in files[p]:
        rep(p,'StartX = env.startX, EndX = env.endX;','StartX = tune::OX(env.startX), EndX = tune::OX(env.endX);',0)
# the last seen place as Ints, the trick radius, the 4:3 view
for p in [E+a for a in ('act_wait.h','act_attention.h','act_mental_trap.h','room_events_loop.h')]+['game/enemy_loop.h']:
    f(p); files[p]=re.sub(r'(playerlast[xz] = )(h\.Entity[XZ]\(s\.collider\));',r'\1tune::LP(\2);',files[p])
for a in ['act_trick1.h','act_trick2.h']: rep(E+a,'< 0.5f)','< (tune::Or("origT")?0.25f:0.5f))',2)
rep('engine/scene/camera.cpp','const FrustumSize logic = LogicFrustumSize(c);','const FrustumSize logic = LogicFrustumSize(c);\n    if (tune::Or("origV")) return logic;')
for p,t in files.items():
    q=O/p; q.parent.mkdir(parents=True,exist_ok=True)
    if '#include "tune.h"' not in t:
        if '#pragma once' in t: t=t.replace('#pragma once','#pragma once\n#include "tune.h"',1)
        else: t='#include "tune.h"\n'+t
    q.write_text(t)
print(len(files),'files')
