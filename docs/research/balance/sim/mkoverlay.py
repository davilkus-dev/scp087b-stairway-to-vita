"""Overlay of src/game event headers with the numbers read from tune.h. Defaults = main, so an empty tune set must replay main bit for bit."""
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
# --- the original's numbers that the repairs changed (orig=1): StartX/EndX Int 8/0 where the repair did not compensate, 4:3 view, trick radius
for a in ['act_attention','act_lights','act_run','act_run_2','act_run_3','act_run_4','act_flash','act_charge173','act_spider','act_steps','act_breath','act_roar','act_173','act_behind','act_cell_2']:
    p=E+a+'.h'; f(p)
    if 'env.startX, EndX = env.endX' in files[p]:
        rep(p,'StartX = env.startX, EndX = env.endX;','StartX = tune::OX(env.startX), EndX = tune::OX(env.endX);',0)
rep(E+'room_events_loop.h','namespace game::set_pieces {','namespace game::set_pieces {',0) if 'namespace game::set_pieces {' in (R/(E+'room_events_loop.h')).read_text() else None
exec((Path(__file__).parent/'tunables.py').read_text())
for p,t in files.items():
    q=O/p; q.parent.mkdir(parents=True,exist_ok=True)
    if '#include "tune.h"' not in t:
        if '#pragma once' in t: t=t.replace('#pragma once','#pragma once\n#include "tune.h"',1)
        else: t='#include "tune.h"\n'+t
    q.write_text(t)
print(len(files),'files')
