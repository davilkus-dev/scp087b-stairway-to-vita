#pragma once

// A GPU mesh made from a `mesh` pack entry (type 4; D-129, D-130). vitaGL calls live in mesh.cpp
// only (layering rule 8). Load time only: nothing is allocated while a frame is drawn.
//
// Buffers: ONE vertex buffer and ONE index buffer PER SURFACE (D-134 item 2). A surface is the unit
// the renderer draws (one brush = one program, one texture set, one blend state), so a draw call
// needs no offsets and the buffers can be freed with the surface; the cost is a few more GL
// objects (the packed meshes have 1 to ~20 surfaces). The vertex block of the pack is uploaded
// as it is stored: interleaved, little-endian floats, so the draw path of vitaGL is the packed one:
//     0  position  3 x f32          -> attribute 0 of every world program
//    12  uv0       2 x f32          -> attribute 1
//    [colors]      4 x u8           (kVertexColors; not read by the 3.1 programs)
//    [uv1]         2 x f32          -> attribute 2 of world_ffp_lm (lightmap)
//    [skin]        4 x u8 + 4 x u8  (kVertexSkin; mental.b3d only) -> attributes 2 (bone numbers) and 3 (weights) of
//                                    world_skinned, read as normalised bytes (M4 step 4.2, D-140)
//    [tangents]    4 x u8 + 4 x u8  NOT in the pack: appended at load to every surface of a collapsed mesh and of the cube
//                                    (core/tangent_basis.h) -> attributes 2 and 3 of world_ffp_bump (OB-002, D-183)
// Indices are u16 triangle lists in Blitz order (clockwise seen from the front; the renderer uses
// glFrontFace(GL_CW)).
//
// CPU copy kept for M4 collision (D-134 item 3, D-139): the collision::MeshCollider built at load time from the
// de-interleaved positions (3 x f32 per vertex) and the u16 index lists. It owns the one RAM copy (the surfaces' own
// `positions` / `indices` are released once it is built, so the geometry is not held twice). Nothing else of the vertex
// block stays in RAM. The mental.b3d skin section becomes an anim::SkinModel (nodes, inverse bind transforms, key
// maps), shared by every instance (M4 step 4.2, D-140).

#include "core/b3d_geom.h"
#include "engine/anim/skin_model.h"
#include "engine/assets/mesh_entry.h"
#include "engine/collision/mesh_collider.h"
#include "engine/scene/object_data.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <vitaGL.h>

namespace render {

struct Texture;

struct MeshNode {
    std::int16_t parent = -1;
    std::uint16_t firstSurface = 0;
    std::uint16_t surfaceCount = 0;
    std::string name;
    float position[3] = {};
    float scale[3] = {};
    float rotation[4] = {}; // w, x, y, z
};

struct MeshTextureLink {
    std::string name; // pack entry name, e.g. "gfx/brickwall.jpg.t9"
    std::uint8_t slot = 0;
    std::uint8_t blend = 0;  // 1 alpha, 2 multiply, 3 add, 5 multiply x2
    std::uint16_t flags = 0; // assets::kMeshTexUv1
};

struct MeshSurface {
    GLuint vertexBuffer = 0;
    GLuint indexBuffer = 0;
    std::uint32_t vertexCount = 0;
    std::uint32_t triangleCount = 0;
    std::uint16_t stride = 0;
    std::uint16_t colorOffset = 0;
    std::uint16_t uv1Offset = 0;
    std::uint16_t skinOffset = 0;
    std::uint16_t tangentOffset = 0; // 0: none (skinned and hierarchy meshes)
    std::uint8_t color[4] = {}; // brush colour and alpha
    std::uint8_t blend = 0;     // effective brush blend
    std::uint8_t vertexFlags = 0;
    std::uint16_t fx = 0; // brush fx bits
    std::uint16_t node = 0; // the node of the mesh's hierarchy this surface belongs to (0 for a collapsed mesh)
    std::uint8_t textureCount = 0;
    MeshTextureLink textures[assets::kMeshMaxTextures];
    // The GPU textures of `textures`, set by ResourceSet::Load once every texture exists (null for a procedural mesh
    // and until then). Drawing uses these, never the names.
    const Texture *resolved[assets::kMeshMaxTextures] = {};
    // CPU copies for collision (M4): only kept while the mesh has no collider (CreateMesh and CreateCubeMesh release
    // them when MeshCollider::Build has taken them over).
    std::vector<float> positions;       // 3 per vertex
    std::vector<std::uint16_t> indices; // 3 per triangle
};

struct Mesh {
    std::uint16_t loadKind = 0; // 0 collapsed (LoadMesh), 1 hierarchy (LoadAnimMesh)
    std::vector<MeshNode> nodes;
    std::vector<MeshSurface> surfaces;
    // The skin data of a skinned mesh (LoadAnimMesh of mental.b3d), built at load; null for every other mesh. Shared
    // with the entities that animate it (scene::Scene::LoadAnimMesh).
    std::shared_ptr<const anim::SkinModel> skinModel;
    // World transform of every node relative to node 0 (the entity itself, whose own transform the game sets:
    // PositionEntity, ScaleEntity, RotateEntity replace the root's loaded one): a hierarchy that is drawn static
    // (spider.x) is drawn with entity * nodeWorld[surface.node]. Identity for every node of a collapsed mesh. Always
    // one entry per node.
    std::vector<core::b3d::Transform> nodeWorld;
    // The collision tree of a collapsed mesh (loadKind 0), built at load; null for a hierarchy (mental.b3d: M4
    // step 4.2) or when the build failed. Shared so that a scene entity can point at it for as long as the resource set
    // lives.
    std::shared_ptr<const collision::MeshCollider> collider;
    assets::MeshSkinSummary skinSummary;
    // Axis-aligned box of every surface vertex as loaded (MeshModel::getBox, the box EntityInView tests), in the
    // entity's space (a hierarchy: each node's box moved by nodeWorld).
    float boundsMin[3] = {};
    float boundsMax[3] = {};
    // The box the renderer culls with (meshmodel.cpp:213 uses the rest box). Equal to the box above except for a
    // skinned mesh, where it also holds the model in every pose of the animation (anim::ComputeAnimatedBox, D-140 item
    // 6).
    float cullMin[3] = {};
    float cullMax[3] = {};
    std::uint16_t fxUnion = 0; // OR of the brush fx bits of every surface (EntityFX 8 = no fog on at least one)
    std::uint32_t vertexCount = 0;
    std::uint32_t triangleCount = 0;
    std::uint32_t diskBytes = 0;
    std::uint32_t gpuBytes = 0; // vertex + index blocks
    std::uint32_t cpuBytes = 0; // collider + skin section (the vectors' payload)

    bool Valid() const { return !surfaces.empty(); }
};

// A mesh is made in two steps (D-194), so that only the second one costs the render thread anything.
//
// PrepareMesh does everything that needs no GL (parse, vertex and index copies, tangents, boxes, collision tree, skin model and its
// animation box) and may run on any thread. `data` must stay valid and unchanged until UploadMesh: the upload reads from it. False
// with `error` set on failure.
struct PreparedMesh {
    struct Surface {
        const std::uint8_t *vertices = nullptr; // into the entry's data, unless `widened` holds the block
        const std::uint8_t *indices = nullptr;  // into the entry's data
        std::size_t vertexBytes = 0, indexBytes = 0;
        std::vector<std::uint8_t> widened; // the vertex block with the tangents appended (a collapsed mesh)
    };
    Mesh mesh; // complete but for its GL buffers
    std::vector<Surface> surfaces;
};
bool PrepareMesh(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, PreparedMesh &out, const char *&error);
// Render thread: makes the buffers and hands over the mesh (`prepared` is used up). False with `error` set on failure; nothing
// stays created then.
bool UploadMesh(PreparedMesh &prepared, Mesh &out, const char *&error);
void DestroyMesh(Mesh &mesh);

// Blitz CreateCube (meshutil.cpp:5-35): a cube from -1 to 1, 24 vertices, one surface, no brush (white, no texture).
// The only procedural mesh; EntityTexture / ScaleEntity give it its look, as game.bb does for doors and signs.
bool CreateCubeMesh(Mesh &out, const char *&error);

// What a scene entity needs of this mesh for collision and EntityInView (scene::Scene::SetModelGeometry): its collider
// and the box of every vertex as loaded (MeshModel::getBox). A mesh without a collider gives an empty geometry.
scene::ModelGeometry MeshGeometry(const Mesh &mesh);

// Binds the surface's buffers and sets the attribute pointers: position at 0, uv0 at 1 and, when
// `withUv1` and the surface has a second UV set, uv1 at 2. Attribute locations are those of the
// 3.1 shader table (shader_programs.h): world_ffp and world_ffp_lm.
void BindSurface(const MeshSurface &surface, bool withUv1);
// The same for world_skinned (D-140): position at 0, uv0 at 1, the four bone numbers at 2 and the four weights at 3,
// both as normalised unsigned bytes. The surface must have skin data (surface.skinOffset != 0).
void BindSkinnedSurface(const MeshSurface &surface);
// Turns attributes 2 and 3 off again after a skinned draw, so that no other draw sees them enabled.
void UnbindSkinnedSurface();
// For world_ffp_bump (OB-002): position at 0, uv0 at 1, tangent at 2, bitangent at 3 (normalised unsigned bytes). The surface
// must have tangents (surface.tangentOffset != 0). Undo with UnbindSkinnedSurface (the same two attributes).
void BindBumpSurface(const MeshSurface &surface);
// Draws the bound surface as indexed triangles.
void DrawSurface(const MeshSurface &surface);
// `count` triangles from triangle `first` of the bound surface only (D-191); the range must lie inside it.
void DrawSurfaceRange(unsigned first, unsigned count);

} // namespace render
