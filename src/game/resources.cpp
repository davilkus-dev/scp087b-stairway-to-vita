#include "game/resources.h"

#include "engine/render/mesh.h"
#include "engine/render/resource_set.h"
#include "engine/render/texture.h"

#include <cstdio>

namespace game {
namespace {

scene::TextureId MakeTexture(const render::ResourceSet &set, scene::Scene &scene, const char *name, GameLog &log,
                             unsigned &missing) {
    const render::Texture *gpu = set.FindTexture(name);
    if (gpu == nullptr) {
        log.Write("GAME: FAIL texture %s is not in the loaded set", name);
        ++missing;
        return scene::kNoTexture;
    }
    return scene.AddTexture(gpu, gpu->flags);
}

} // namespace

bool BuildGameResources(const render::ResourceSet &set, scene::Scene &scene, const render::Mesh *cube,
                        GameResources &out, GameLog &log) {
    out = GameResources{};
    out.set = &set;
    out.cube = cube;
    if (cube != nullptr) {
        out.cubeGeometry = render::MeshGeometry(*cube);
    }
    unsigned &m = out.texturesMissing;
    out.brickwalltexture = MakeTexture(set, scene, "gfx/brickwall.jpg.t9", log, m);       // 496
    out.brickwalltexture_a2 = MakeTexture(set, scene, "gfx/brickwall_a2.jpg.t9", log, m); // 497
    out.whitetexture = MakeTexture(set, scene, "gfx/white.jpg.t9", log, m);               // 498
    out.signButton = MakeTexture(set, scene, "gfx/sign.jpg.t9", log, m); // LoadTexture("GFX\sign.jpg"), the events
    out.elevatorBrick = MakeTexture(set, scene, "gfx/brickwall.jpg.t9", log, m); // 2910: brickwall.jpg, scaled 2 x 1
    if (out.elevatorBrick != scene::kNoTexture) {
        scene.ScaleTexture(out.elevatorBrick, 2.0f, 1.0f); // 2911, 2967 (the event calls it again: the same values)
    }
    out.mental = MakeTexture(set, scene, "gfx/npc/mental.jpg.t9", log, m);              // 625
    out.tex173 = MakeTexture(set, scene, "gfx/npc/173.jpg.t9", log, m);                 // 626
    out.eyekiller = MakeTexture(set, scene, "gfx/npc/eyekiller.jpg.t9", log, m);        // 627
    out.clothwandertex = MakeTexture(set, scene, "gfx/npc/clothwander.jpg.t9", log, m); // 628
    out.unknownTex = MakeTexture(set, scene, "gfx/npc/unknown.jpg.t9", log, m);         // 629
    for (int k = 0; k < 4; ++k) {                                                       // 631-635
        char name[48];
        std::snprintf(name, sizeof name, "gfx/npc/glimpse%d.png.t11", k + 1);
        out.GlimpseTextures[k] = MakeTexture(set, scene, name, log, m);
    }
    out.doorTexture = MakeTexture(set, scene, "gfx/map/door.jpg.t9", log, m);   // 2285
    out.labelTexture = MakeTexture(set, scene, "gfx/map/label.jpg.t9", log, m); // 2293
    out.fogTexture = MakeTexture(set, scene, "gfx/fog.jpg.t9", log, m);         // 659

    // 2018: the mesh of every enemy. D-015: no placeholder; without it the run does not start.
    out.mentalMesh = set.FindMesh("gfx/npc/mental.b3d.h");
    if (out.mentalMesh == nullptr || out.mentalMesh->skinModel == nullptr) {
        log.Write("GAME: FAIL gfx/npc/mental.b3d.h is not in the loaded set or has no skin model");
        ++m;
        out.mentalMesh = nullptr;
    } else {
        out.mentalSkin = out.mentalMesh->skinModel.get();
        out.mentalGeometry = render::MeshGeometry(*out.mentalMesh);
    }

    // M5 step 5.3: the meshes and the texture the small events load while they run (ACT_SPIDER, ACT_BROKENROOM,
    // ACT_WAIT).
    out.spiderMesh = set.FindMesh("gfx/map/spider.x.h"); // 4428 LoadAnimMesh("GFX\\map\\spider.x")
    out.radioMesh = set.FindMesh("gfx/map/radio.x.m");   // 5174 LoadMesh("GFX\\map\\radio.x")
    if (out.spiderMesh == nullptr || out.radioMesh == nullptr) {
        log.Write("GAME: FAIL %s is not in the loaded set",
                  out.spiderMesh == nullptr ? "gfx/map/spider.x.h" : "gfx/map/radio.x.m");
        ++m;
    }
    if (out.radioMesh != nullptr) {
        out.radioGeometry = render::MeshGeometry(*out.radioMesh);
    }
    out.brickwallWait =
        MakeTexture(set, scene, "gfx/brickwall.jpg.t9", log, m); // 5016 LoadTexture("GFX\\brickwall.jpg")
    if (out.brickwallWait != scene::kNoTexture) {
        scene.ScaleTexture(out.brickwallWait, 2.5f, 2.0f); // 5017 ScaleTexture brick,2.5,2
    }

    // The shared sign (D-138): one texture and the Pretext atlas.
    const render::Texture *signGpu = set.FindTexture("gfx/sign.jpg.t9");
    const render::Font *signFont = set.FindFont("gfx/pretext.ttf.f128");
    if (signGpu == nullptr || signFont == nullptr) {
        log.Write("GAME: FAIL %s is not in the loaded set",
                  signGpu == nullptr ? "gfx/sign.jpg.t9" : "gfx/pretext.ttf.f128");
        ++m;
    } else {
        out.sign.cube = cube;
        out.sign.texture = scene.AddTexture(signGpu, kSignTextureFlags);
        out.sign.font = signFont;
    }
    return m == 0 && cube != nullptr;
}

bool LookupFloorRoom(const GameResources &res, Room room, FloorRoom &out) {
    char name[64];
    std::snprintf(name, sizeof name, "%s.m", RoomName(room));
    const render::Mesh *mesh = res.set != nullptr ? res.set->FindMesh(name) : nullptr;
    if (mesh == nullptr) {
        return false;
    }
    out.mesh = mesh;
    out.geometry = render::MeshGeometry(*mesh);
    out.bounds.a = core::b3d::Vec3(mesh->boundsMin[0], mesh->boundsMin[1], mesh->boundsMin[2]);
    out.bounds.b = core::b3d::Vec3(mesh->boundsMax[0], mesh->boundsMax[1], mesh->boundsMax[2]);
    out.noFog = (mesh->fxUnion & scene::kFxNoFog) != 0;
    // D-191. The ending scene (floor 200) is 16 units tall with no room near it: no layer, so that its creatures are
    // not judged against walls moved by six floors.
    out.depthLayered = room != Room::MapEndingScene;
    out.depthPatch = room == Room::Map7 ? &core::kMap7CapDepthPatch : nullptr;
    return true;
}

} // namespace game
