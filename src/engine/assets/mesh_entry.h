#pragma once

// Decoder of the `mesh` pack entries (type 4; format: docs/ASSETS.md, "Static meshes" and "Skinned
// mesh", D-129, D-130). Plain C++17: it checks the whole entry once and then hands out the node,
// surface and texture-link records; building buffers from the blocks is render/mesh.cpp's job
// (layering rule 8). Python twin of the rules: tests/loader_port.py.
//
// A MeshView points into the caller's buffer and is valid as long as that buffer is.

#include "engine/assets/entry_status.h"
#include "engine/assets/pack.h"

#include <cstddef>
#include <cstdint>

namespace assets {

constexpr unsigned kMeshHeaderBytes = 48;
constexpr unsigned kMeshNodeBytes = 52;
constexpr unsigned kMeshSurfaceBytes = 56;
constexpr unsigned kMeshSkinHeaderBytes = 32;
constexpr unsigned kMeshSkinObjectBytes = 76;
constexpr unsigned kMeshMaxTextures = 2;                 // texture records per surface
constexpr std::uint32_t kMeshMaxSurfaceVertices = 65535; // u16 indices

// Vertex flags of a surface.
constexpr std::uint8_t kVertexColors = 1; // u8 r g b a after UV set 0
constexpr std::uint8_t kVertexUv1 = 2;    // f32 u, v of UV set 1
constexpr std::uint8_t kVertexSkin = 4;   // 4 x u8 bone numbers and 4 x u8 weights

// Texture record flag: the texture uses UV set 1 (Blitz TEX_COORDS2).
constexpr std::uint16_t kMeshTexUv1 = 1;

struct MeshNodeRecord {
    std::int16_t parent; // -1 for the root; a parent always has a smaller index
    std::uint16_t firstSurface;
    std::uint16_t surfaceCount;
    const char *name; // not NUL terminated, inside the entry's string table
    std::uint16_t nameLength;
    float position[3];
    float scale[3];
    float rotation[4]; // w, x, y, z
};

struct MeshTextureRecord {
    const char *name; // packed texture entry name, e.g. "gfx/brickwall.jpg.t9"
    std::uint16_t nameLength;
    std::uint8_t slot;
    std::uint8_t blend;  // gxScene texture blend: 1 alpha, 2 multiply, 3 add, 5 multiply x2
    std::uint16_t flags; // kMeshTexUv1
};

struct MeshSurfaceRecord {
    std::uint32_t vertexCount;
    std::uint32_t triangleCount;
    std::uint32_t vertexOffset; // from the start of the entry
    std::uint32_t indexOffset;
    std::uint8_t color[4]; // brush colour and alpha as RGBA8
    std::uint8_t blend;    // effective brush blend: 0 replace, 1 alpha, 2 multiply, 3 add
    std::uint8_t vertexFlags;
    std::uint16_t fx; // brush fx bits (alpha test bit 0x2000 included)
    std::uint8_t textureCount;
    MeshTextureRecord textures[kMeshMaxTextures];
    // From the vertex flags: position at 0 and UV set 0 at 12 are always there.
    std::uint16_t stride;
    std::uint16_t colorOffset; // 0 when the surface has no vertex colours
    std::uint16_t uv1Offset;   // 0 when no texture uses UV set 1
    std::uint16_t skinOffset;  // 0 when the surface has no skin data
};

struct MeshSkinSummary {
    std::uint32_t offset = 0; // from the start of the entry; 0 = no skin section
    std::uint32_t size = 0;   // bytes of the section
    std::uint32_t objectCount = 0;
    std::uint32_t frameCount = 0;
    std::uint32_t positionKeys = 0;
    std::uint32_t scaleKeys = 0;
    std::uint32_t rotationKeys = 0;
};

struct MeshView {
    const std::uint8_t *data = nullptr;
    std::size_t size = 0;
    std::uint16_t loadKind = 0; // 0 collapsed (LoadMesh), 1 hierarchy (LoadAnimMesh)
    std::uint16_t nodeCount = 0;
    std::uint16_t surfaceCount = 0;
    std::uint32_t vertexCount = 0;   // all surfaces
    std::uint32_t triangleCount = 0; // all surfaces
    std::uint32_t nodeOffset = 0;
    std::uint32_t surfaceOffset = 0;
    std::uint32_t stringOffset = 0;
    std::uint32_t stringSize = 0;
    std::uint32_t dataOffset = 0;
    MeshSkinSummary skin;

    // The entry was checked by ParseMesh, so these cannot fail for an index below the counts.
    MeshNodeRecord Node(unsigned index) const;
    MeshSurfaceRecord Surface(unsigned index) const;
};

// `entry` supplies meta0 / meta1 (vertex and triangle count over all surfaces).
ParseStatus ParseMesh(const Entry &entry, const std::uint8_t *data, std::size_t size, MeshView &out);

} // namespace assets
