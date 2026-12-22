#pragma once

// Which wall texture gets which normal map (OB-002, D-183). The original includes a bump-mapping file it never calls
// (game.bb:480, bumpmapping.bb) and ships two normal maps it never loads; the port draws them with world_ffp_bump.
//
// DEVIATION(D-183, OB-002): the original draws the brick walls flat; the port adds relief lit from the player's position.
//
// bump.jpg was made from brickwall.jpg (the same 28 courses, joint for joint). brickwallbump.jpg matches no wall of the game
// exactly: it is an even running bond of 26 courses; it is drawn on the other brick wall, brickwall_a2.jpg (28 courses), with v
// scaled by 28/26 and shifted so that its bed joints lie on the wall's. Its head joints do not line up (the map's slopes are
// small, so they hardly show). Remove that line to leave the second wall flat. Plain C++.

namespace game {

struct BumpMap {
    const char *texture;   // pack entry of the wall texture
    const char *normalMap; // pack entry of its normal map (tools/assets/normal_maps.py)
    float scaleV;          // the map is read at (u, v * scaleV + offsetV)
    float offsetV;
    float strength; // 1 = the slopes as stored; the shader's factor is 1 + strength * (relief)
};

constexpr BumpMap kBumpMaps[] = {
    {"gfx/brickwall.jpg.t9", "gfx/bump.jpg.nm", 1.0f, 0.0f, 0.8f},
    {"gfx/brickwall_a2.jpg.t9", "gfx/brickwallbump.jpg.nm", 28.0f / 26.0f, 0.0183f, 0.8f},
};

} // namespace game
