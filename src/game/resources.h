#pragma once

// The textures of game.bb:496-499, 625-635 and 659-663 as scene textures (`Scene::AddTexture` of the loaded GPU texture
// with the flags of its pack entry), and the room meshes of CreateMap looked up by their original names. M5 step 5.1.
//
// LAYERING: resources.cpp is the one file of game/ that includes engine/render headers (render::ResourceSet,
// render::Mesh, render::Texture) to read what the loader made. It calls no vitaGL function; game/ headers stay free of
// GL types. Event steps ask for what they need through `set` (FindMesh / FindTexture by pack path), e.g.
//     g.res.set->FindMesh("gfx/map/radio.x.m")
// and make their own Scene textures with AddTexture where the original called LoadTexture.

#include "engine/anim/skin_model.h"
#include "engine/scene/scene.h"
#include "game/floor_stack.h"
#include "game/game_log.h"
#include "game/generation.h"

namespace render {
class ResourceSet;
struct Mesh;
} // namespace render

namespace game {

struct GameResources {
    const render::ResourceSet *set = nullptr;
    // 496-499, 625-629: LoadTexture("GFX\\brickwall.jpg") ... (the NPC textures are 512 x 512 in the packs, D-118)
    scene::TextureId brickwalltexture = scene::kNoTexture, brickwalltexture_a2 = scene::kNoTexture,
                     whitetexture = scene::kNoTexture;
    // M5 step 5.4: what the set pieces load with LoadTexture in their own lines: `LoadTexture("GFX\\sign.jpg")` of the
    // buttons (a file texture with the pack entry's flags, not the sign canvas) and the brick of the elevator's doors,
    // loaded anew and `ScaleTexture`d 2 x 1 (game.bb:2910-2911, 2966-2967); a shared texture each (the original leaks
    // one per call).
    scene::TextureId signButton = scene::kNoTexture, elevatorBrick = scene::kNoTexture;
    scene::TextureId mental = scene::kNoTexture, tex173 = scene::kNoTexture, eyekiller = scene::kNoTexture,
                     clothwandertex = scene::kNoTexture, unknownTex = scene::kNoTexture;
    // 631-635: LoadTexture("GFX\\npc\\glimpseN.png", 1 + 2)
    scene::TextureId GlimpseTextures[4] = {scene::kNoTexture, scene::kNoTexture, scene::kNoTexture, scene::kNoTexture};
    // 2285 and 2293: the door and the label of CreateMap, 659: the vignette's fog.jpg
    scene::TextureId doorTexture = scene::kNoTexture, labelTexture = scene::kNoTexture, fogTexture = scene::kNoTexture;
    // The shared sign: gfx/sign.jpg (flags of a never-mipmapped canvas, game/floor_sign.h) and its glyph font.
    SignResources sign;
    // 2018: LoadAnimMesh("GFX\\npc\\mental.b3d"): the one skinned mesh of CreateEnemy (the pack entry
    // `gfx/npc/mental.b3d.h`), its geometry (the rest-pose box EntityInView tests, D-139) and the skin model that
    // Scene::LoadAnimMesh gives every enemy an animator of. Shared by all enemies; nothing is copied.
    const render::Mesh *mentalMesh = nullptr;
    const anim::SkinModel *mentalSkin =
        nullptr; // mentalMesh->skinModel (resources.cpp reads it: no render header here)
    scene::ModelGeometry mentalGeometry;
    // M5 step 5.3: what the small events load while they run. `LoadAnimMesh("GFX\\map\\spider.x")` (4428, ACT_SPIDER;
    // no animator), `LoadMesh("GFX\\map\\radio.x")` (5174, ACT_BROKENROOM) with its collider, and the `brick =
    // LoadTexture( "GFX\\brickwall.jpg") : ScaleTexture brick,2.5,2` of ACT_WAIT (5016-5017), made once at load: the
    // same picture.
    const render::Mesh *spiderMesh = nullptr;
    const render::Mesh *radioMesh = nullptr;
    scene::ModelGeometry radioGeometry;
    scene::TextureId brickwallWait = scene::kNoTexture;
    // Blitz CreateCube (the door, the label, the signs, CreateObject): made by the Run, owned by it.
    const render::Mesh *cube = nullptr;
    scene::ModelGeometry cubeGeometry;
    unsigned texturesMissing = 0;
};

// Makes the scene textures and finds the shared sign resources. `cube` is render::CreateCubeMesh's mesh. False if a
// texture or the sign font is not in the loaded set (logged; D-015: no placeholder).
bool BuildGameResources(const render::ResourceSet &set, scene::Scene &scene, const render::Mesh *cube,
                        GameResources &out, GameLog &log);

// The mesh of `room` (RoomName + ".m") with its collider, rest box and no-fog flag, as FloorStack::AddFloor wants it.
// False if the pack has no such mesh.
bool LookupFloorRoom(const GameResources &res, Room room, FloorRoom &out);

} // namespace game
