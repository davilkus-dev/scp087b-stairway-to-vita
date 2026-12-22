#pragma once

// Which wall texture gets which normal map (OB-002, D-183). The original includes a bump-mapping file it never calls
// (game.bb:480, bumpmapping.bb) and ships two normal maps it never loads; the port draws them with world_ffp_bump.
//
// DEVIATION(D-183, D-188, OB-002): the original draws the brick walls flat; the port adds relief lit by a fixed light
// from above, on the first wall also from one side (core/bump_light.h). Strengths: the owner's choice "Medium"
// (2026-12-22, docs/research/normals/).
//
// bump.jpg was made from brickwall.jpg (the same 28 courses, joint for joint). brickwallbump.jpg matches no wall of the
// game exactly: it is an even running bond of 26 courses; it is drawn on the other brick wall, brickwall_a2.jpg (28
// courses), with v scaled by 28/26 and shifted by offsetV. Neither its head joints nor, at this offset, its bed joints
// lie on the wall's; the owner saw the result and keeps it (docs/research/normals/README.md). Its head joints are not
// lit from the side. Plain C++.

namespace game {

struct BumpMap {
    const char *texture;   // pack entry of the wall texture
    const char *normalMap; // pack entry of its normal map (tools/assets/normal_maps.py)
    float scaleV;          // the map is read at (u, v * scaleV + offsetV)
    float offsetV;
    float strength; // 1 = the slopes as stored; the shader's factor is 1 + strength * (relief)
    float tone;     // the brush colour of the wall, so that its mean brightness stays that of the flat wall
    float shearX; // how far the light leans to one side on a wall (core::BumpLightModel); 0 and 0: straight from above
    float shearZ;
};

constexpr BumpMap kBumpMaps[] = {
    {"gfx/brickwall.jpg.t9", "gfx/bump.jpg.nm", 1.0f, 0.0f, 0.95f, 0.987f, 0.7f, 0.7f},
    {"gfx/brickwall_a2.jpg.t9", "gfx/brickwallbump.jpg.nm", 28.0f / 26.0f, 0.0183f, 1.2f, 1.0f, 0.0f, 0.0f},
};

} // namespace game
