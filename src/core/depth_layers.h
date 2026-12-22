#pragma once

// Depth layers (D-191): which of two surfaces that lie in the same plane is drawn in front. Plain C++, drawing only:
// nothing here reaches a collider, a pick, a sight line or a random number (D-126).
//
// The original's rooms are 4 units tall and 2 apart, so the storeys of neighbouring floors interpenetrate, and in a few
// places two of them (or an event cube and a wall) have faces in exactly the same plane. No depth format can separate
// those (docs/ZFIGHT_SCAN.md). Each draw is therefore given a depth bias worth a FRACTION OF THE EYE DISTANCE: the
// surface passes the depth test as if it were that much nearer or farther (core::DepthPull; the picture itself does not
// move). A fraction, not a number of depth steps, because the rounding noise of the float32 vertex arithmetic between
// two meshes grows in proportion to the distance too (about 1 part in 1000 at its worst, tests/test_zfight_fix.py).
//   floors       8 units (1 part in 512) nearer per floor below the camera's floor, farther per floor above it: the
//                deeper of two rooms wins everywhere, whatever floor the camera is on (the camera only moves the zero
//                point, so that the biases near the viewer stay small). A ceiling seen from the storey below is the
//                lower room's own.
//   on a wall    floor signs (their room's bias) and the entrance's door and label (floor 0): 4 units more, so that the
//                10 mm in front of the wall hold up to the far plane.
//   event cubes  (CreateObject) 20 units (two and a half floors) farther than the camera's floor: where a door or block
//                lies in the plane of a wall, floor or ceiling, or 1 mm behind a wall (trick3), the room wins, the room
//                of the storey above it too.
//   all else     no bias: the creatures, sprites, the radio, the vignette, and the ending scene at floor 200 (nothing
//                is stacked with it).

#include <cmath>
#include <cstdint>

namespace core {

constexpr float kDepthUnit = 1.0f / 4096.0f; // of the eye distance: 0.24 mm at 1 unit, 0.68 mm at the fog's end

constexpr int kFloorDepthUnits = 8;      // per floor number
constexpr int kFloorDepthRange = 6;      // floors: farther from the camera's floor than this, the bias stays
constexpr int kOnWallDepthUnits = 4;     // signs, the door and the label
constexpr int kEventCubeDepthUnits = -20; // event cubes; never a multiple of kFloorDepthUnits, so no tie with a room
constexpr int kNoDepthFloor = -1;

// A range of one surface's triangles that takes a bias of its own, on top of its entity's.
struct DepthPatch {
    std::uint16_t surface;       // index in the mesh
    std::uint16_t firstTriangle; // in the surface's index list, as the asset pipeline writes it
    std::uint16_t triangleCount;
    std::int16_t units;
};

// map7.x surface 1 triangles 251-252: the brick top of the wall round map7's shaft lies in the plane of the lower
// floor of map3.x two floors above it (a brick patch on a concrete floor). Three floors farther: map3's floor wins.
constexpr DepthPatch kMap7CapDepthPatch = {1, 251, 2, -3 * kFloorDepthUnits};

// What an entity is drawn with (scene::Scene::SetDepthLayer).
struct DepthLayer {
    std::int16_t floor = kNoDepthFloor; // the floor number whose layer the entity is in, or none
    std::int16_t units = 0;             // added to it; positive is nearer
    const DepthPatch *patch = nullptr;  // a constant of this header, or null
};

// The floor whose storey the camera is in (only the zero point of the floor biases: any choice keeps their order).
inline int CameraDepthFloor(float cameraY) { return static_cast<int>(std::floor(cameraY * -0.5f)); }

// The bias of a whole entity in units, positive towards the camera.
inline int DepthUnits(const DepthLayer &layer, int cameraFloor) {
    int units = layer.units;
    if (layer.floor >= 0) {
        int below = layer.floor - cameraFloor;
        below = below > kFloorDepthRange ? kFloorDepthRange : (below < -kFloorDepthRange ? -kFloorDepthRange : below);
        units += below * kFloorDepthUnits;
    }
    return units;
}

// Units as the `pull` of core::DepthPull, for a projection with this near plane (CameraRange): clip z = A z - 2 n (very
// nearly), so taking 2 n * e off it gives the depth of a point at z * (1 - e).
inline float DepthUnitsPull(int units, float nearRange) {
    return 2.0f * nearRange * static_cast<float>(units) * kDepthUnit;
}

} // namespace core
