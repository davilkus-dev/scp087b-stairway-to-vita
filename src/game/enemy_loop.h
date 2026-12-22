#pragma once

// The enemies and the glimpses of game.bb, as function templates over a `Host` (M5 step 5.2): CreateEnemy (2002-2040),
// UpdateEnemies (1943-2000) and UpdateGlimpses (2137-2155). Like player_loop.h the same source is compiled twice:
// game::Run instantiates it with game::SceneHost (game/scene_host.h: the scene, the collision world, the audio and the
// RNG), tests/test_hunt_loop.py with a recording host and compares every command and every Rand call with the original
// text run by tests/bb_interp.py (D-126: logic exact, proven).
//
// The Host interface is the Blitz command set itself, names as in Blitz (an entity is a scene::EntityId):
//   int   Rand(int from, int to)                                   the call ORDER is part of the result
//   float EntityX(e) / EntityY(e) / EntityZ(e) / EntityYaw(e) / EntityRoll(e)
//   float AnimTime(e)        void SetAnimTime(e, float)            (game/animate2.h needs these two)
//   bool  EntityVisible(a, b) / EntityInView(e, camera)            the collision world (D-139)
//   bool  EnemyVisible(enemy, camera)                              EntityVisible with the distance limit (D-163)
//   bool  EntityCollided(e, int type)                              EntityCollided(e, type) <> 0
//   void  PositionEntity(e, x, y, z) / MoveEntity(e, x, y, z) / TranslateEntity(e, x, y, z) / RotateEntity(e, p, y, r)
//   void  PointEntity(e, target) / ScaleEntity(e, x, y, z) / EntityType(e, int) / EntityRadius(e, x, y)
//   void  EntityTexture(e, scene::TextureId)
//   EntityId CreatePivot()   EntityId LoadMentalMesh()             LoadAnimMesh("GFX\npc\mental.b3d") (or kNoEntity)
//   void  FreeEntity(e)                                            the audio's EntityFreed first, then FreeEntity
//   void  EmitSound(audio::SoundId, e)
//
// Floats are 32-bit and every expression keeps the original's operand order and the type of each operand (the build
// uses -ffp-contract=off). A Field or variable without a `#` is an Int: a float stored there is rounded to nearest
// even (the four position Fields of ENEMIES are floats here: DEVIATION(D-182, OB-017), entities.h).

#include "core/blitz_math.h"
#include "core/blitz_primitives.h"
#include "game/animate2.h"
#include "game/collision_types.h"
#include "game/sound_ids.h"
#include "game/state.h"

#include <cmath>

namespace game {

// game.bb:2002-2040 CreateEnemy.ENEMIES(nx#, ny#, nz#, texture). The handle of the new enemy (HandlePool; the caller
// stores it in CurrEnemy, EnemyMental ...) or -1 (Null) when the pool, the animator pool or the entity pool is full:
// the original has no limit, the port logs it (game/enemies.cpp) and the event goes on with Null. The entities are made
// in the original's order (mesh, collider, sound emitter): the collision enumeration order decides ties.
template <class H> int CreateEnemy(GameState &s, H &h, float nx, float ny, float nz, scene::TextureId texture) {
    // 2003-2009: the commented-out `If CurrEnemy <> Null Then FreeEntity ...` is a comment.
    ny = ny + 0.2f;                     // 2012
    const int ref = s.enemies.Create(); // 2014 enemy.ENEMIES = New ENEMIES
    if (ref < 0) {
        return -1;
    }
    Enemy &enemy = *s.enemies.Get(ref);
    enemy.homeFloor = s.eventFloor; // port only (OB-045): which event it belongs to
    enemy.homeAct = s.eventAct;
    enemy.steptimer = 0.0f;         // 2016
    enemy.obj = h.LoadMentalMesh(); // 2018 LoadAnimMesh("GFX\npc\mental.b3d")
    if (enemy.obj == scene::kNoEntity) {
        s.enemies.Delete(ref);
        return -1;
    }
    h.ScaleEntity(enemy.obj, 0.15f, 0.15f, 0.15f); // 2019
    enemy.collider = h.CreatePivot();              // 2021
    if (enemy.collider == scene::kNoEntity) {
        h.FreeEntity(enemy.obj);
        s.enemies.Delete(ref);
        return -1;
    }
    h.PositionEntity(enemy.collider, nx, ny, nz);    // 2022
    h.PositionEntity(enemy.obj, nx, ny - 0.05f, nz); // 2023
    h.EntityType(enemy.collider, hit_player);        // 2024
    h.EntityRadius(enemy.collider, 0.2f, 0.5f);      // 2025
    enemy.soundemitter = h.CreatePivot();            // 2027
    if (enemy.soundemitter == scene::kNoEntity) {
        h.FreeEntity(enemy.collider);
        h.FreeEntity(enemy.obj);
        s.enemies.Delete(ref);
        return -1;
    }
    h.ScaleEntity(enemy.soundemitter, 0.6f, 0.6f, 0.6f); // 2028
    h.PositionEntity(enemy.soundemitter, nx, ny, nz);    // 2029
    enemy.dorotation = 1;                                // 2032 True
    // 2034-2035: the commented-out `collider2` is a comment
    h.EntityTexture(enemy.obj, texture); // 2037
    return ref;                          // 2039
}

// game.bb:1943-2000 UpdateEnemies. One pass over the enemies in creation order; nothing in the body creates or deletes
// an enemy.
template <class H> void UpdateEnemies(GameState &s, H &h, const Sounds &snd) {
    for (int ref = s.enemies.First(); ref >= 0; ref = s.enemies.Next(ref)) { // 1944 For enemy.ENEMIES = Each ENEMIES
        Enemy &enemy = *s.enemies.Get(ref);

        // 1946-1947: DEVIATION(D-182, OB-017): oldX / oldZ (and playerlastx / playerlastz below) keep the fraction; the
        // original's undeclared `#` rounded them to whole units.
        enemy.oldX = h.EntityX(enemy.collider);
        enemy.oldZ = h.EntityZ(enemy.collider);

        enemy.steptimer = enemy.steptimer + enemy.speed; // 1949
        h.PositionEntity(enemy.soundemitter, h.EntityX(enemy.collider), h.EntityY(enemy.collider),
                         h.EntityZ(enemy.collider)); // 1950

        if (enemy.steptimer >= 0.7f && s.KillTimer == 0) { // 1952 (And: both sides are plain reads)
            enemy.steptimer = enemy.steptimer - 0.7f;      // 1953
            // 1954 EmitSound MonsterStepSFX(Rand(0,3)), enemy\soundemitter
            const int step = h.Rand(0, 3);
            h.EmitSound(snd.MonsterStepSFX[step], enemy.soundemitter);
        }

        h.PositionEntity(enemy.obj, h.EntityX(enemy.collider), h.EntityY(enemy.collider) - 0.4f,
                         h.EntityZ(enemy.collider));                                                // 1957
        h.RotateEntity(enemy.obj, 0.0f, h.EntityYaw(enemy.collider), h.EntityRoll(enemy.collider)); // 1958

        h.MoveEntity(enemy.collider, 0.0f, 1.0f, 0.0f); // 1960
        h.MoveEntity(s.collider, 0.0f, 1.0f, 0.0f);     // 1961

        // 1963 (the commented-out `If EntityVisible(enemy\collider, camera) Then` is a comment)
        if (enemy.dorotation != 0) {
            h.PointEntity(enemy.collider, s.camera); // 1964
        }
        h.RotateEntity(enemy.collider, 0.0f, h.EntityYaw(enemy.collider), h.EntityRoll(enemy.collider)); // 1965
        h.MoveEntity(enemy.collider, 0.0f, 0.0f, enemy.speed);                                           // 1966
        const float cx = h.EntityX(s.collider), cy = h.EntityY(s.collider), cz = h.EntityZ(s.collider);
        if (core::blitz::Distance2(h.EntityX(enemy.collider), h.EntityY(enemy.collider), h.EntityZ(enemy.collider), cx,
                                   cy, cz) > 0.8f) {     // 1967
            if (s.DO_ANIMATION && enemy.speed > 0.00f) { // 1968
                Animate2(h, enemy.obj, h.AnimTime(enemy.obj), 0, 14, 10.0f * enemy.speed);
            }
            if (s.DO_ANIMATION && enemy.speed == 0.00f) { // 1969
                Animate2(h, enemy.obj, h.AnimTime(enemy.obj), 205, 299, 0.08f);
            }
        } else {
            if (s.DO_ANIMATION) { // 1971
                Animate2(h, enemy.obj, h.AnimTime(enemy.obj), 32, 44, 0.2f);
            }
        }

        // 1975-1979. And is bitwise and never short-circuits; EntityVisible is a plain read, so no side effect is
        // skipped.
        {
            const bool visible = h.EnemyVisible(enemy.collider, s.camera); // DEVIATION(D-163): distance limit first
            if (visible && s.BlurTimer < 160.0f && !s.EndingSceneMod) {    // 1975
                const float range = core::blitz::Distance2(h.EntityX(enemy.collider), h.EntityY(enemy.collider),
                                                           h.EntityZ(enemy.collider), h.EntityX(s.collider),
                                                           h.EntityY(s.collider), h.EntityZ(s.collider)); // 1976 range#
                s.BlurTimer = core::blitz::Min(core::blitz::Max(5.0f - range, 0.0f) * 80.0f, 160.0f);     // 1977
                // 1978 ZoomTimer = max(ZoomTimer+0.1+1.0*40.0/max(200.0,Abs(ZoomTimer)),-400.0)
                s.ZoomTimer = core::blitz::Max(
                    s.ZoomTimer + 0.1f + 1.0f * 40.0f / core::blitz::Max(200.0f, std::fabs(s.ZoomTimer)), -400.0f);
            }
        }

        // 1981-1987
        {
            const int notVisible = h.EnemyVisible(enemy.collider, s.camera) ? 0 : 1; // (Not EntityVisible(...))
            if ((notVisible & enemy.playerlastseen) != 0) {                          // 1981
                enemy.playerlastx = h.EntityX(s.collider);         // 1982: DEVIATION(D-182, OB-017), a float
                enemy.playerlastz = h.EntityZ(s.collider);         // 1983
                enemy.playerlastseen = 0;                          // 1984 False
            } else if (h.EnemyVisible(enemy.collider, s.camera)) { // 1985
                enemy.playerlastseen = 1;                          // 1986 True
            }
        }

        h.MoveEntity(enemy.collider, 0.0f, -1.0f, 0.0f); // 1989
        h.MoveEntity(s.collider, 0.0f, -1.0f, 0.0f);     // 1990

        if (h.EntityCollided(enemy.collider, hit_map)) { // 1992
            enemy.yspeed = 0.0f;                         // 1993 (Field yspeed#: 0 converts to 0.0)
        } else {
            enemy.yspeed = enemy.yspeed - 0.004f;                        // 1995
            h.TranslateEntity(enemy.collider, 0.0f, enemy.yspeed, 0.0f); // 1996
        }
    } // 1999 Next
}

// game.bb:2137-2155 UpdateGlimpses. `Delete g` is Erase here; the loop does not advance over an erased element, and the
// second `If` is skipped for it (`If g <> Null`: a deleted object is Null).
template <class H> void UpdateGlimpses(GameState &s, H &h, const Sounds &snd) {
    for (int k = 0; k < s.glimpses.Size();) { // 2138 For g.glimpses = Each GLIMPSES
        bool deleted = false;
        const scene::EntityId obj = s.glimpses[k].obj;
        // 2139 If PlayerFloor-1 > Int((-EntityY(g\obj)-0.5)/2) Then
        if (s.PlayerFloor - 1 > core::blitz::ToInt((-h.EntityY(obj) - 0.5f) / 2.0f)) {
            h.FreeEntity(obj);   // 2140
            s.glimpses.Erase(k); // 2141 Delete g
            deleted = true;
        }
        if (!deleted) { // 2144 If g <> Null Then
            // 2145 If PlayerFloor+1 >= Int((-EntityY(g\obj)-0.5)/2) Then
            if (s.PlayerFloor + 1 >= core::blitz::ToInt((-h.EntityY(obj) - 0.5f) / 2.0f)) {
                // 2146 If A Or (B And Rand(0,15) = 1) And EntityVisible(g\obj, camera) Then
                // One precedence level, left to right: ((A Or (B And R)) And C), every operand evaluated, so Rand(0,15)
                // is drawn on every tick for a glimpse inside the window. Distance2 and EntityVisible are plain reads.
                const float cy = h.EntityY(s.collider);
                const float d =
                    core::blitz::Distance2(h.EntityX(obj), cy, h.EntityZ(obj), h.EntityX(s.collider), cy,
                                           h.EntityZ(s.collider)); // Distance2(EntityX(g\obj), EntityY(collider), ...)
                const int condA = d < 2.4f ? 1 : 0;
                const int condB = d < 2.65f ? 1 : 0;
                const int condR = h.Rand(0, 15) == 1 ? 1 : 0;
                const int condC = h.EntityVisible(obj, s.camera) ? 1 : 0;
                if (((condA | (condB & condR)) & condC) != 0) {
                    // 2147 If EntityVisible(g\obj, camera) And EntityInView(g\obj, camera) And Rand(0,2)=1 Then
                    // EmitSound(NoSFX, g\obj): all three operands are evaluated, the Rand included.
                    const int v1 = h.EntityVisible(obj, s.camera) ? 1 : 0;
                    const int v2 = h.EntityInView(obj, s.camera) ? 1 : 0;
                    const int r2 = h.Rand(0, 2) == 1 ? 1 : 0;
                    if ((v1 & v2 & r2) != 0) {
                        h.EmitSound(snd.NoSFX, obj);
                    }
                    h.FreeEntity(obj);   // 2150
                    s.glimpses.Erase(k); // 2151 Delete g
                    deleted = true;
                }
            }
        }
        if (!deleted) {
            ++k;
        }
    }
}

} // namespace game
