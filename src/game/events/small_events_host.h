#pragma once

// The Host of the small floor events (M5 step 5.3): SceneHost (the Blitz entity, light, audio and RNG commands of step
// 5.2) plus the few commands and handles only these events use. The event templates (events/act_<name>.h,
// `Act<Name>AllT` / `Act<Name>PlayerT`) are written over a host `H`; the game instantiates them with this class
// (act_<name>.cpp), tests/test_events_53.py with a recording host and compares every command and every Rand / Rnd
// call with the original text of the same Cases (docs/ARCHITECTURE.md "The small floor events").
//
// The Host interface the templates use, by the Blitz names (`e` is a scene::EntityId):
//   int Rand(from, to)  float Rnd(from, to)                       the call ORDER is part of the result
//   float EntityX/Y/Z(e)   bool EntityVisible(a, b)   bool EntityInView(e, camera)
//   void PositionEntity / MoveEntity / TranslateEntity / TurnEntity / RotateEntity (e, a, b, c)   ScaleEntity(e, x, y,
//   z) void EntityType(e, type)   void EntityTexture(e, texture)   void EntityFX(e, fx)   void SetAnimTime(e, t) void
//   FreeEntity(e)   void FreeEnemyEmitter(e)               (the emitter pivot of a deleted enemy, DEVIATION(D-143))
//   void AmbientLight(r, g, b)   void CameraFogRange(near, far)   void UpdateBlur(power)
//   ChannelId PlaySound(sound)   ChannelId EmitSound(sound, e)   bool ChannelPlaying(ch)   void ChannelVolume(ch, v)
//   void StopChannel(ch)
//   int CreateEnemy(x, y, z, texture)  (the handle, -1 = Null)    EntityId CreateObject()
//   EntityId LoadSpider()  EntityId LoadRadio()  TextureId LoadBrickwallScaled()   what the events load while they run
//   TextureId TexMental() TexTex173() TexEyekiller() TexClothwander() TexUnknown() TexBrickwall() TexBrickwallA2()
//   int Brightness()   void NullObject(int line)
//
// Header only apart from the loaders (small_events_host.cpp, the one file of the events that reads render:: types).

#include "game/enemies.h"
#include "game/objects.h"
#include "game/scene_host.h"

namespace game {

class SmallEventsHost : public SceneHost {
  public:
    explicit SmallEventsHost(GameContext &g) : SceneHost(g) {}

    // --- commands SceneHost does not have
    void TurnEntity(scene::EntityId e, float p, float y, float r) { g_.scene.TurnEntity(e, p, y, r); }
    void EntityFX(scene::EntityId e, int fx) { g_.scene.EntityFX(e, fx); }
    bool ChannelPlaying(audio::ChannelId channel) { return g_.audio.ChannelPlaying(channel); }
    // `ch = EmitSound(sound, entity)`: SceneHost's EmitSound drops the channel.
    audio::ChannelId EmitSound(audio::SoundId sound, scene::EntityId e) {
        return g_.audio.EmitSound(sound, g_.scene, e);
    }

    // --- the game's own objects
    int CreateEnemy(float nx, float ny, float nz, scene::TextureId texture) {
        return game::CreateEnemy(g_, nx, ny, nz, texture); // game.bb:2002-2040
    }
    scene::EntityId CreateObject() { return game::CreateObject(g_); } // game.bb:2121-2126
    // The emitter pivot of an enemy the event deleted (the event freed `collider` and `obj` in its own order).
    // DEVIATION(D-143): the original leaks it.
    void FreeEnemyEmitter(scene::EntityId e) { FreeEntity(e); }

    // --- what the events load while they run (small_events_host.cpp)
    scene::EntityId LoadSpider(); // LoadAnimMesh("GFX\map\spider.x"), kNoEntity if the pack lacks it
    scene::EntityId LoadRadio();  // LoadMesh("GFX\map\radio.x") with its collider
    // `brick = LoadTexture("GFX\brickwall.jpg") : ScaleTexture brick,2.5,2` of ACT_WAIT: one texture made at load
    // (GameResources::brickwallWait), the same picture; nothing else uses it.
    scene::TextureId LoadBrickwallScaled() { return g_.res.brickwallWait; }

    // --- the textures of game.bb:496-499 and 625-629 (Globals of the original)
    scene::TextureId TexMental() const { return g_.res.mental; }
    scene::TextureId TexTex173() const { return g_.res.tex173; }
    scene::TextureId TexEyekiller() const { return g_.res.eyekiller; }
    scene::TextureId TexClothwander() const { return g_.res.clothwandertex; }
    scene::TextureId TexUnknown() const { return g_.res.unknownTex; }
    scene::TextureId TexBrickwall() const { return g_.res.brickwalltexture; }
    scene::TextureId TexBrickwallA2() const { return g_.res.brickwalltexture_a2; }

    int Brightness() const { return g_.cfg.Brightness; }

    // A field of a Null / deleted enemy: the original stops there ("Object does not exist"). The event skips the
    // statement (D-144 item 1); the first time per source line it is written to boot.log so that the owner sees it.
    void NullObject(int line);
};

} // namespace game
