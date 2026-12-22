for a in ['act_wait.h','act_attention.h','act_mental_trap.h','room_events_loop.h']:
    p=E+a; f(p); files[p]=re.sub(r'(playerlast[xz] = )(h\.Entity[XZ]\(s\.collider\));',r'\1tune::LP(\2);',files[p])
p='game/enemy_loop.h'; f(p); files[p]=re.sub(r'(playerlast[xz] = )(h\.Entity[XZ]\(s\.collider\));',r'\1tune::LP(\2);',files[p])
for a in ['act_trick1.h','act_trick2.h']: rep(E+a,'< 0.5f)','< tune::F("trick_r",tune::Or("origT")?0.25f:0.5f))',2)
rep('engine/scene/camera.cpp','const FrustumSize logic = LogicFrustumSize(c);','const FrustumSize logic = LogicFrustumSize(c);\n    if (tune::Or("origV")) return logic;')
# ---------------------------------------------------------------- balance numbers (every default = main)
def sub(p,pat,new,n=1):
    f(p); files[p],k=re.subn(pat,new,files[p]); assert k==n,(p,pat,k)
# ACT_173: where it stands, when it rushes, whether watching it holds it also close by
rep(E+'act_173.h','static_cast<float>(StartX) - 1.8f','static_cast<float>(StartX) - tune::F("a173_off",1.8f)')
rep(E+'act_173.h','static_cast<float>(StartX) + 1.8f','static_cast<float>(StartX) + tune::F("a173_off",1.8f)')
rep(E+'act_173.h','if (DistanceTo(s, h, *r) < 2.3f) {','if (DistanceTo(s, h, *r) < tune::F("a173_rush",2.3f) && !(tune::G("a173_watch",0)!=0 && h.EntityInView(r->collider, s.camera))) {')
rep(E+'act_173.h','r->speed = 0.1f;','r->speed = tune::F("a173_fast",0.1f);'); rep(E+'act_173.h','r->speed = 0.05f;','r->speed = tune::F("a173_slow",0.05f);')
L_=E+'room_events_loop.h'
rep(L_,'if (c.D2Of(red->collider) < 1.9f) {','if (c.D2Of(red->collider) < tune::F("b173_rush",1.9f) && !(tune::G("b173_watch",0)!=0 && h.EntityInView(red->collider, s.camera))) {')
rep(L_,'red->speed = 0.1f;','red->speed = tune::F("b173_fast",0.1f);'); rep(L_,'red->speed = 0.05f;','red->speed = tune::F("b173_slow",0.05f);')
# RUN, RUN_2, RUN_3, RUN_4: speed, delay, never next to the player
for a in ['act_run.h','act_run_2.h','act_run_3.h','act_run_4.h']:
    k=a[4:-2]
    rep(E+a,'e->speed = 0.035f;',f'e->speed = tune::F("{k}_v",0.035f);'); rep(E+a,'s.FloorTimer(i) == 100)',f's.FloorTimer(i) == tune::I("{k}_at",100))'); rep(E+a,'s.FloorTimer(i) > 100)',f's.FloorTimer(i) > tune::I("{k}_at",100))')
rep(E+'act_run.h','s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental());','const bool swap_ = Distance2(s, h, EndX, FloorY - 0.5f, FloorZ) < tune::F("run_fair",0.0f); if (swap_) first_angle = -first_angle;\n            s.CurrEnemy = h.CreateEnemy(swap_ ? StartX : EndX, FloorY - 0.5f, FloorZ, h.TexMental());')
# LIGHTS
rep(E+'act_lights.h','s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental());','s.CurrEnemy = h.CreateEnemy(Distance2(s, h, EndX, FloorY - 0.5f, FloorZ) < tune::F("lights_fair",0.0f) ? StartX : EndX, FloorY - 0.5f, FloorZ, h.TexMental());')
rep(E+'act_lights.h','e->speed = 0.013f;','e->speed = tune::F("lights_v",0.013f);')
# TRICK1 / TRICK2: the 173 leaves after a while (0 = never, as main), its speed
for a in ['act_trick1.h','act_trick2.h']:
    rep(E+a,'e->speed = 0.01f;','e->speed = tune::F("trick_v",0.01f);',2)
    sub(E+a,r'\} else \{\n        if \(Enemy \*e = Obj\(s, h, s\.CurrEnemy, (\d+)\)\) \{',r'} else {\n        if (tune::I("trick_life",0) > 0) { s.FloorTimer(PlayerFloor) = s.FloorTimer(PlayerFloor) + 1; if (s.FloorTimer(PlayerFloor) >= tune::I("trick_life",0)) { FreeEnemy(s, h, s.CurrEnemy, \1); s.FloorTimer(PlayerFloor) = 0; return; } }\n        if (Enemy *e = Obj(s, h, s.CurrEnemy, \1)) {')
# WAIT: speed, gives up
rep(E+'act_wait.h','e->speed = 0.022f;','e->speed = tune::F("wait_v",0.022f);')
rep(E+'act_wait.h','    if (s.FloorTimer(i) == 2) { // 3554','    if (tune::I("wait_life",0) > 0 && s.FloorTimer(i) >= tune::I("wait_life",0)) { if (s.enemies.Alive(s.CurrEnemy)) FreeEnemy(s, h, s.CurrEnemy, 3547); s.FloorTimer(i) = 0; }\n    if (s.FloorTimer(i) == 2) { // 3554')
# BEHIND
rep(E+'act_behind.h','e->speed = 0.3f;','e->speed = tune::F("behind_v",0.3f);')
# ATTENTION: speed, gives up (counted in FloorTimer while the player is on the floor)
rep(E+'act_attention.h','e->speed = 0.013f;','e->speed = tune::F("att_v",0.013f);')
rep(E+'act_attention.h','    if (s.FloorTimer(i) > 1) {                  // 3016','    if (s.FloorTimer(i) > 1 && tune::I("att_life",0) > 0) { s.FloorTimer(i) = s.FloorTimer(i) + 1; if (s.FloorTimer(i) >= tune::I("att_life",0)) { if (s.enemies.Alive(s.CurrEnemy)) FreeEnemy(s, h, s.CurrEnemy, 3019); s.FloorTimer(i) = 0; } }\n    if (s.FloorTimer(i) > 1) {                  // 3016')
rep(E+'act_mental_trap.h','e->speed = 0.02f; ','e->speed = tune::F("mtrap_v",0.02f); ')
rep(E+'act_maze.h','e->speed = 0.02f;','e->speed = tune::F("maze_v",0.02f);')
rep(E+'act_goright.h','speed = 0.015f;','speed = tune::F("gr_v",0.015f);',4)
rep(E+'act_sudden_attack.h','e->speed = 0.013f;','e->speed = tune::F("sud_v",0.013f);'); rep(E+'act_sudden_attack.h','e->speed = 0.02f; ','e->speed = tune::F("sud_far",0.02f); '); rep(E+'act_sudden_attack.h','s.FloorTimer(i) == 180)','s.FloorTimer(i) == tune::I("sud_at",180))')
rep(E+'act_trick3.h','c->speed = 0.01f;','c->speed = tune::F("t3_v",0.01f);',2)
rep(E+'act_hallwaytrap.h','c->speed = 0.012f;','c->speed = tune::F("hall_v",0.012f);',2)
rep(L_,'SetSpeed(s.enemies.Get(s.CurrEnemy), 0.013f);','SetSpeed(s.enemies.Get(s.CurrEnemy), tune::F("big_v",0.013f));')
rep(L_,'0.0166f','tune::F("ill_v",0.0166f)',4)
rep(L_,'e->speed = 0.02f;','e->speed = tune::F("trans_v",0.02f);')
# the endings
G_=E+'ending_loop.h'
rep(G_,'SetSpeed(s.enemies.Get(s.EnemyMental), 0.008f);','SetSpeed(s.enemies.Get(s.EnemyMental), tune::F("e1_mental",0.008f));')
rep(G_,'if (c.D2Of(red->collider) < 3.0f) {','if (tune::G("e1_watch",0)!=0 && h.EntityInView(red->collider, s.camera)) red->speed = 0.0f;\n        if (c.D2Of(red->collider) < tune::F("e1_rush",3.0f) && !(tune::G("e1_watch",0)>1 && h.EntityInView(red->collider, s.camera))) {')
rep(G_,'red->speed = 0.1f;','red->speed = tune::F("e1_red",0.1f);',2)
rep(G_,'        if (FT == 1800) { // 3972','        if (FT == 1800 && tune::I("e1_hold",0) > 0 && !(h.EntityX(s.collider) > 7.0f && h.EntityZ(s.collider) > 15.0f)) { if (++tune::hold < tune::I("e1_hold",0)) { --FT; h.MoveEntity(s.platform2, 0.0f, 0.00174f, 0.0f); } }\n        if (FT < 700) tune::hold = 0;\n        if (FT == 1800) { // 3972')
rep(G_,'0.013f','tune::F("e2_v",0.013f)',4)
# ---- second batch: hunters that lose the player, trap lengths
for a,k,ln in [('act_attention.h','att',0.2),('act_mental_trap.h','mtrap',0.2)]:
    rep(E+a,'if (distance < 0.2f) {',f'if (distance < 0.2f && tune::I("{k}_lose",0) > 0) {{ if (++tune::cnt >= tune::I("{k}_lose",0)) {{ FreeEnemy(s, h, s.CurrEnemy, 0); s.FloorTimer(i) = 0; tune::cnt = 0; }} }} else if (distance < 0.2f) {{ tune::cnt = 0;')
rep(E+'act_wait.h','if (distance < 0.1f) {','if (distance < 0.1f && tune::I("wait_lose",0) > 0) { if (++tune::cnt >= tune::I("wait_lose",0)) { FreeEnemy(s, h, s.CurrEnemy, 0); s.FloorTimer(i) = 0; tune::cnt = 0; } } else if (distance < 0.1f) { tune::cnt = 0;')
rep(E+'act_trick3.h','s.FloorTimer(PlayerFloor) == 200)','s.FloorTimer(PlayerFloor) == tune::I("t3_life",200))')
rep(E+'act_trick3.h','FloorY - 0.5f, 2.0f, h.TexClothwander()','FloorY - 0.5f, tune::F("t3_z",2.0f), h.TexClothwander()',2)
rep(E+'act_hallwaytrap.h','s.FloorTimer(PlayerFloor) == 200)','s.FloorTimer(PlayerFloor) == tune::I("hall_life",200))')
p=E+'act_goright.h'; f(p)
rep(p,'s.FloorTimer(PlayerFloor) == 2400)','s.FloorTimer(PlayerFloor) == 2400 || (tune::I("gr_life",0) > 0 && s.FloorTimer(PlayerFloor) == 4000 + tune::I("gr_life",0)))')
p=E+'elevator_loop.h'; f(p)
t_=files[p]; i_=t_.index('ElevatorPlayer(const Ctx'); a_,b_=t_[:i_],t_[i_:]
assert b_.count('FT == 470')==1 and b_.count('0.01f')>=1 and b_.count('0.05f')>=1,(b_.count('FT == 470'),b_.count('0.01f'),b_.count('0.05f'))
b_=b_.replace('FT == 470','FT == tune::I("elev_end",470)').replace('0.01f','tune::F("elev_v",0.01f)'); files[p]=a_+b_
# the big stairs: how long it hunts; the 173_2 place
rep(L_,'if (FT == 500) { // 3493','if (FT == tune::I("big_life",500)) { // 3493')
rep(L_,'if (c.D2Of(red->collider) < 0.8f) { // 3402','if (c.D2Of(red->collider) < 0.8f) { // 3402') if False else None
# ---- third batch
rep(E+'act_wait.h','} else if (s.FloorTimer(PlayerFloor) == 70) {','} else if (s.FloorTimer(PlayerFloor) == tune::I("wait_at",70)) {')
rep(E+'act_run_4.h','FloorZ + 6.0f','FloorZ + tune::F("run_4_z",6.0f)'); rep(E+'act_run_4.h','FloorZ - 6.0f','FloorZ - tune::F("run_4_z",6.0f)')
rep(E+'act_mental_trap.h','                e->speed = tune::F("mtrap_v",0.02f); ','                if (s.FloorTimer(i) == 2) tune::cnt2 = 0;\n                ++tune::cnt2;\n                e->speed = tune::cnt2 > tune::I("mtrap_stare",0) ? tune::F("mtrap_v",0.02f) : 0.0f; ')
rep(E+'act_attention.h','s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental());','tune::cnt = 0; s.CurrEnemy = h.CreateEnemy(EndX, FloorY - 0.5f, FloorZ, h.TexMental());')
for a in ['act_wait.h','act_mental_trap.h','act_attention.h']:
    f(E+a); n=files[E+a].count('e->dorotation = 1;'); assert n==1,(a,n); files[E+a]=files[E+a].replace('e->dorotation = 1;','e->dorotation = 1; tune::cnt = 0;')
rep(L_,'if (!h.EntityVisible(e->obj, s.camera)) {                // 3608','if (FT >= tune::I("trans_min",0) && !h.EntityVisible(e->obj, s.camera)) {                // 3608')
rep(G_,'        if (FT >= 600 && FT < 1800) {                                            // 3964 Platform2 move down','        for (int q_ = 0; q_ < tune::I("e1_lift",1); ++q_) if (FT >= 600 && FT < 1800) {                                            // 3964 Platform2 move down')
sub(G_,r'if \(dist < 0\.8f\) \{                         // 4194','if (dist < tune::F("e2_kill",0.8f)) {                         // 4194')
sub(L_,r'if \(dist < 0\.8f\) \{                         // 3726','if (dist < tune::F("ill_kill",0.8f)) {                         // 3726')
for a in ['act_trick1.h','act_trick2.h']:
    f(E+a); assert files[E+a].count('FloorZ - 2.0f, h.TexTex173()')==1 and files[E+a].count('FloorZ + 2.0f, h.TexTex173()')==1
    files[E+a]=files[E+a].replace('FloorZ - 2.0f, h.TexTex173()','FloorZ - tune::F("trick_z",2.0f), h.TexTex173()').replace('FloorZ + 2.0f, h.TexTex173()','FloorZ + tune::F("trick_z",2.0f), h.TexTex173()')
# ---- fourth batch: LIGHTS timing, the transition's hunter loses you (it then goes as if the button had been pressed)
p=E+'act_lights.h'; f(p)
rep(p,'s.FloorTimer(i) == 500)','s.FloorTimer(i) == tune::I("lights_life",500))')
rep(p,'s.FloorTimer(i) == 100)','s.FloorTimer(i) == tune::I("lights_at",100))'); rep(p,'s.FloorTimer(i) > 100)','s.FloorTimer(i) > tune::I("lights_at",100))')
rep(L_,'                if (distance < 0.1f) {                                  // 3665','                if (distance < 0.1f && tune::I("trans_lose",0) > 0) { if (++tune::cnt >= tune::I("trans_lose",0) && FT == 400) { FT = 401; h.PlaySound(c.snd.TransitionSFX); h.DeleteEnemy(s.CurrEnemy, true); tune::cnt = 0; return; } } else if (distance < 0.1f) {                                  // 3665')
rep(L_,'            if (h.EntityVisible(e.collider, s.camera)) { // 3655','            if (h.EntityVisible(e.collider, s.camera)) { tune::cnt = 0; // 3655')
