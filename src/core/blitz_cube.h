#pragma once

// The vertex data of Blitz3D's CreateCube (reference/blitz3d/blitz3d/meshutil.cpp:4-33, called by bbCreateCube,
// bbblitz3d.cpp:574-578), in one place for the GPU mesh (render/mesh.cpp, CreateCubeMesh) and for the floor-sign glyph
// quads (engine/draw2d/canvas_text.h, M3 step 3.6). Plain C++17, header only.
//
//   static Vector norms[]     = {(0,0,-1), (1,0,0), (0,0,1), (-1,0,0), (0,1,0), (0,-1,0)}          meshutil.cpp:5-8
//   static Vector tex_coords[] = {(0,0,1), (1,0,1), (1,1,1), (0,1,1)}                              meshutil.cpp:9-11
//   static int    verts[]     = {2,3,1,0, 3,7,5,1, 7,6,4,5, 6,2,0,4, 6,7,3,2, 0,1,5,4}            meshutil.cpp:12-14
//   static Box box( Vector(-1,-1,-1), Vector(1,1,1) )                                              meshutil.cpp:15
// The loop (meshutil.cpp:22-30) makes, for each of the 6 faces k/4: four vertices at box.corner(verts[k+j]) with the
// face normal and the UV of tex_coords[j] (both UV sets), then the triangles (k, k+1, k+2) and (k, k+2, k+3).
// Box::corner(n) (geom.h:361-363) takes the x of b if bit 0 of n is set, else of a; y with bit 1; z with bit 2.
//
// So every face is a square of side 2 whose four vertices run (u, v) = (0,0), (1,0), (1,1), (0,1): the face's texture
// coordinates are a plain bilinear map of the square, which is what the glyph quads use. The triangle order follows
// the vertex order, so the four vertices of every face wind the same way as seen from outside the cube (Blitz front
// faces are clockwise), whatever the face: no face shows its texture mirrored, the six differ by a quarter turn only
// (tests/test_signs.py checks this against the source).

namespace core::blitz_cube {

constexpr int kFaceCount = 6;
constexpr int kVertexCount = 24;
constexpr int kTriangleCount = 12;

inline constexpr float kNormals[kFaceCount][3] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
inline constexpr float kUv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
inline constexpr int kCorners[kVertexCount] = {2, 3, 1, 0, 3, 7, 5, 1, 7, 6, 4, 5, 6, 2, 0, 4, 6, 7, 3, 2, 0, 1, 5, 4};

// Coordinate (-1 or +1) of box corner `corner` on `axis` (0 x, 1 y, 2 z): Box::corner.
constexpr float CornerCoord(int corner, int axis) {
    return ((corner >> axis) & 1) != 0 ? 1.0f : -1.0f;
}

// Position of vertex `k` (0..23) on `axis`.
constexpr float VertexCoord(int k, int axis) {
    return CornerCoord(kCorners[k], axis);
}

} // namespace core::blitz_cube
