#include "mesh.h"

#include "core/blitz_cube.h"
#include "core/tangent_basis.h"
#include "engine/anim/anim_instance.h"
#include "engine/assets/bytes.h"

#include <cstring>

namespace render {
namespace {

constexpr GLuint kAttrPosition = 0;
constexpr GLuint kAttrUv0 = 1;
constexpr GLuint kAttrUv1 = 2;
constexpr GLuint kAttrBoneIds = 2; // world_skinned (shader_programs.h)
constexpr GLuint kAttrBoneWeights = 3;
constexpr GLuint kAttrTangent = 2; // world_ffp_bump
constexpr GLuint kAttrBitangent = 3;

void FreeSurfaceBuffers(MeshSurface &surface) {
    if (surface.vertexBuffer != 0) {
        glDeleteBuffers(1, &surface.vertexBuffer);
        surface.vertexBuffer = 0;
    }
    if (surface.indexBuffer != 0) {
        glDeleteBuffers(1, &surface.indexBuffer);
        surface.indexBuffer = 0;
    }
}

// Box of all vertex positions (the CPU copy) in the entity's space, and the OR of the surfaces' fx bits (the culling
// rules need to know whether any surface is "no fog", view_cull.h). A node's vertices are in the node's own space: its
// box is moved by the node's world transform (the identity for every node of a collapsed mesh and for mental.b3d, whose
// vertices sit in the root). An empty mesh gets a zero box.
void ComputeBounds(Mesh &mesh) {
    using core::b3d::Box;
    using core::b3d::Vec3;
    mesh.fxUnion = 0;
    for (const MeshSurface &s : mesh.surfaces) {
        mesh.fxUnion = static_cast<std::uint16_t>(mesh.fxUnion | s.fx);
    }
    bool any = false;
    const auto include = [&](const Vec3 &p) {
        const float v[3] = {p.x, p.y, p.z};
        for (unsigned c = 0; c < 3; ++c) {
            if (!any || v[c] < mesh.boundsMin[c]) {
                mesh.boundsMin[c] = v[c];
            }
            if (!any || v[c] > mesh.boundsMax[c]) {
                mesh.boundsMax[c] = v[c];
            }
        }
        any = true;
    };
    const auto addSurface = [&](const MeshSurface &s, const core::b3d::Transform *world) {
        if (world == nullptr) { // a collapsed mesh or a procedural one: the vertices as they are
            for (std::size_t i = 0; i + 2 < s.positions.size(); i += 3) {
                include(Vec3(s.positions[i], s.positions[i + 1], s.positions[i + 2]));
            }
            return;
        }
        // Moved one by one (not by the box of the box): a rotated node would otherwise grow the box.
        for (std::size_t i = 0; i + 2 < s.positions.size(); i += 3) {
            include(*world * Vec3(s.positions[i], s.positions[i + 1], s.positions[i + 2]));
        }
    };
    if (mesh.nodeWorld.empty()) {
        for (const MeshSurface &s : mesh.surfaces) {
            addSurface(s, nullptr);
        }
    } else {
        for (const MeshSurface &s : mesh.surfaces) {
            addSurface(s, &mesh.nodeWorld[s.node]);
        }
    }
    for (unsigned c = 0; c < 3; ++c) {
        mesh.cullMin[c] = mesh.boundsMin[c];
        mesh.cullMax[c] = mesh.boundsMax[c];
    }
}

// The vertex block with core::TangentBasis appended to every vertex (stride + core::kTangentBytes).
std::vector<std::uint8_t> WithTangents(const std::uint8_t *vertices, std::size_t stride, std::size_t vertexCount,
                                       const float *positions, const float *uv, const std::uint16_t *indices,
                                       std::size_t triangleCount) {
    std::vector<std::uint8_t> tangents(vertexCount * core::kTangentBytes);
    core::TangentBasis(positions, uv, vertexCount, indices, triangleCount, tangents.data());
    std::vector<std::uint8_t> out(vertexCount * (stride + core::kTangentBytes));
    for (std::size_t v = 0; v < vertexCount; ++v) {
        std::uint8_t *to = out.data() + v * (stride + core::kTangentBytes);
        std::memcpy(to, vertices + v * stride, stride);
        std::memcpy(to + stride, tangents.data() + v * core::kTangentBytes, core::kTangentBytes);
    }
    return out;
}

// Builds the collider from the CPU copies and, on success, releases them (the collider keeps the only copy). A mesh
// with a hierarchy gets none (M4 step 4.2 handles mental.b3d). Returns the bytes now held in RAM for it.
std::uint32_t BuildCollider(Mesh &mesh) {
    if (mesh.loadKind != 0) {
        return 0;
    }
    std::vector<collision::SurfaceSource> sources(mesh.surfaces.size());
    for (std::size_t i = 0; i < mesh.surfaces.size(); ++i) {
        const MeshSurface &s = mesh.surfaces[i];
        sources[i].positions = s.positions.data();
        sources[i].vertexCount = s.vertexCount;
        sources[i].indices = s.indices.data();
        sources[i].triangleCount = s.triangleCount;
    }
    auto collider = std::make_shared<collision::MeshCollider>();
    if (!collider->Build(sources.data(), static_cast<unsigned>(sources.size()))) {
        return 0; // keep the copies; the mesh has no collider
    }
    const std::uint32_t bytes = collider->Bytes();
    for (MeshSurface &s : mesh.surfaces) {
        std::vector<float>().swap(s.positions);
        std::vector<std::uint16_t>().swap(s.indices);
    }
    mesh.collider = std::move(collider);
    return bytes;
}

} // namespace

scene::ModelGeometry MeshGeometry(const Mesh &mesh) {
    scene::ModelGeometry g;
    if (mesh.collider != nullptr) {
        g.collider = mesh.collider.get();
        g.restBox = mesh.collider->VertexBox();
        g.hasRestBox = true;
    } else if (mesh.skinModel != nullptr && mesh.Valid()) {
        // A skinned mesh (mental.b3d) has no collider (the enemy's collision is its pivot, game.bb:2025-2028) but
        // EntityInView tests its box of vertices as loaded, not the posed model (bbblitz3d.cpp:1009-1019, D-139, docs/
        // HANDOVER.md "Pitfalls"). The animation's larger culling box (cullMin / cullMax) is the renderer's, not logic.
        g.restBox = core::b3d::Box(core::b3d::Vec3(mesh.boundsMin[0], mesh.boundsMin[1], mesh.boundsMin[2]),
                                   core::b3d::Vec3(mesh.boundsMax[0], mesh.boundsMax[1], mesh.boundsMax[2]));
        g.hasRestBox = true;
    }
    return g;
}

bool PrepareMesh(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, PreparedMesh &out, const char *&error) {
    out = PreparedMesh{};
    error = nullptr;
    assets::MeshView view;
    const assets::ParseStatus status = assets::ParseMesh(entry, data, size, view);
    if (status != assets::ParseStatus::Ok) {
        error = assets::ParseStatusText(status);
        return false;
    }

    Mesh mesh;
    mesh.loadKind = view.loadKind;
    mesh.vertexCount = view.vertexCount;
    mesh.triangleCount = view.triangleCount;
    mesh.diskBytes = static_cast<std::uint32_t>(size);
    mesh.skinSummary = view.skin;

    mesh.nodes.resize(view.nodeCount);
    for (unsigned i = 0; i < view.nodeCount; ++i) {
        const assets::MeshNodeRecord n = view.Node(i);
        MeshNode &node = mesh.nodes[i];
        node.parent = n.parent;
        node.firstSurface = n.firstSurface;
        node.surfaceCount = n.surfaceCount;
        node.name.assign(n.name, n.nameLength);
        std::memcpy(node.position, n.position, sizeof(node.position));
        std::memcpy(node.scale, n.scale, sizeof(node.scale));
        std::memcpy(node.rotation, n.rotation, sizeof(node.rotation));
    }

    anim::NodeWorldTransforms(view, mesh.nodeWorld);

    mesh.surfaces.resize(view.surfaceCount);
    for (unsigned n = 0; n < view.nodeCount; ++n) { // the node of every surface (node n owns first .. first + count)
        for (unsigned k = 0; k < mesh.nodes[n].surfaceCount; ++k) {
            mesh.surfaces[mesh.nodes[n].firstSurface + k].node = static_cast<std::uint16_t>(n);
        }
    }
    out.surfaces.resize(view.surfaceCount);
    std::uint32_t cpuBytes = 0;
    for (unsigned i = 0; i < view.surfaceCount; ++i) {
        const assets::MeshSurfaceRecord r = view.Surface(i);
        MeshSurface &s = mesh.surfaces[i];
        s.vertexCount = r.vertexCount;
        s.triangleCount = r.triangleCount;
        s.stride = r.stride;
        s.colorOffset = r.colorOffset;
        s.uv1Offset = r.uv1Offset;
        s.skinOffset = r.skinOffset;
        std::memcpy(s.color, r.color, sizeof(s.color));
        s.blend = r.blend;
        s.vertexFlags = r.vertexFlags;
        s.fx = r.fx;
        s.textureCount = r.textureCount;
        for (unsigned t = 0; t < r.textureCount; ++t) {
            s.textures[t].name.assign(r.textures[t].name, r.textures[t].nameLength);
            s.textures[t].slot = r.textures[t].slot;
            s.textures[t].blend = r.textures[t].blend;
            s.textures[t].flags = r.textures[t].flags;
        }

        const std::uint8_t *vertices = data + r.vertexOffset;
        const std::uint8_t *indices = data + r.indexOffset;
        const std::size_t vertexBytes = static_cast<std::size_t>(r.stride) * r.vertexCount;
        const std::size_t indexBytes = static_cast<std::size_t>(r.triangleCount) * 6;

        // CPU copies (collision, M4): positions de-interleaved, indices as stored.
        s.positions.resize(static_cast<std::size_t>(r.vertexCount) * 3);
        for (std::uint32_t v = 0; v < r.vertexCount; ++v) {
            for (unsigned c = 0; c < 3; ++c) {
                s.positions[v * 3 + c] = assets::ReadF32(vertices + static_cast<std::size_t>(v) * r.stride + 4 * c);
            }
        }
        s.indices.resize(static_cast<std::size_t>(r.triangleCount) * 3);
        for (std::size_t k = 0; k < s.indices.size(); ++k) {
            s.indices[k] = assets::ReadU16(indices + 2 * k);
        }
        cpuBytes +=
            static_cast<std::uint32_t>(s.positions.size() * sizeof(float) + s.indices.size() * sizeof(std::uint16_t));

        // OB-002 (D-183): a static surface also gets a tangent basis per vertex for the bump shader (a game texture with a normal
        // map may be put on it at run time, EntityTexture). The stored block is widened by 8 bytes per vertex.
        PreparedMesh::Surface &upload = out.surfaces[i];
        upload.vertices = vertices;
        upload.vertexBytes = vertexBytes;
        upload.indices = indices;
        upload.indexBytes = indexBytes;
        if (mesh.loadKind == 0 && r.skinOffset == 0 && r.vertexCount != 0 && r.triangleCount != 0) {
            std::vector<float> uv(static_cast<std::size_t>(r.vertexCount) * 2);
            for (std::uint32_t v = 0; v < r.vertexCount; ++v) {
                for (unsigned c = 0; c < 2; ++c) {
                    uv[v * 2 + c] = assets::ReadF32(vertices + static_cast<std::size_t>(v) * r.stride + 12 + 4 * c);
                }
            }
            upload.widened = WithTangents(vertices, r.stride, r.vertexCount, s.positions.data(), uv.data(), s.indices.data(),
                                          r.triangleCount);
            s.tangentOffset = r.stride;
            s.stride = static_cast<std::uint16_t>(r.stride + core::kTangentBytes);
            upload.vertexBytes = upload.widened.size();
        }
    }
    ComputeBounds(mesh);

    // A hierarchy (mental.b3d, spider.x) gets no collider and nothing else reads its CPU copies once the boxes are
    // known: the animated enemy collides through its pivot (game.bb:2025-2028) and nothing is ever picked on the spider
    // (D-140 items 7 and 8). Freed here instead of kept until unload.
    if (mesh.loadKind != 0) {
        for (MeshSurface &s : mesh.surfaces) {
            cpuBytes -= static_cast<std::uint32_t>(s.positions.size() * sizeof(float) + s.indices.size() * 2);
            std::vector<float>().swap(s.positions);
            std::vector<std::uint16_t>().swap(s.indices);
        }
    }

    // The collider takes over the CPU copies (and frees them): what stays in RAM is its own size.
    {
        std::uint32_t copies = 0;
        for (const MeshSurface &s : mesh.surfaces) {
            copies += static_cast<std::uint32_t>(s.positions.size() * sizeof(float) + s.indices.size() * 2);
        }
        const std::uint32_t colliderBytes = BuildCollider(mesh);
        if (mesh.collider != nullptr) {
            cpuBytes = cpuBytes - copies + colliderBytes;
        }
    }

    if (view.skin.offset != 0) {
        auto model = std::make_shared<anim::SkinModel>();
        const char *skinError = nullptr;
        if (!model->Build(view, skinError)) {
            error = skinError;
            return false;
        }
        // The culling box covers the model in every pose (D-140 item 6); the rest box above stays what EntityInView
        // tests.
        core::b3d::Vec3 boxMin, boxMax;
        if (anim::ComputeAnimatedBox(*model, boxMin, boxMax)) {
            mesh.cullMin[0] = boxMin.x;
            mesh.cullMin[1] = boxMin.y;
            mesh.cullMin[2] = boxMin.z;
            mesh.cullMax[0] = boxMax.x;
            mesh.cullMax[1] = boxMax.y;
            mesh.cullMax[2] = boxMax.z;
        }
        cpuBytes += model->Bytes();
        mesh.skinModel = std::move(model);
    }
    mesh.cpuBytes = cpuBytes;
    out.mesh = static_cast<Mesh &&>(mesh);
    return true;
}

bool UploadMesh(PreparedMesh &prepared, Mesh &out, const char *&error) {
    DestroyMesh(out);
    error = nullptr;
    Mesh &mesh = prepared.mesh;
    std::uint32_t gpuBytes = 0;
    // GPU buffers: the stored blocks as they are (but for the tangents). A surface without triangles gets no buffers.
    for (std::size_t i = 0; i < mesh.surfaces.size(); ++i) {
        MeshSurface &s = mesh.surfaces[i];
        const PreparedMesh::Surface &upload = prepared.surfaces[i];
        if (s.vertexCount == 0 || s.triangleCount == 0) {
            continue;
        }
        glGenBuffers(1, &s.vertexBuffer);
        glGenBuffers(1, &s.indexBuffer);
        if (s.vertexBuffer == 0 || s.indexBuffer == 0) {
            for (MeshSurface &created : mesh.surfaces) {
                FreeSurfaceBuffers(created);
            }
            error = "glGenBuffers failed";
            return false;
        }
        glBindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(upload.vertexBytes),
                     upload.widened.empty() ? upload.vertices : upload.widened.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(upload.indexBytes), upload.indices, GL_STATIC_DRAW);
        gpuBytes += static_cast<std::uint32_t>(upload.vertexBytes + upload.indexBytes);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    mesh.gpuBytes = gpuBytes;
    out = static_cast<Mesh &&>(mesh);
    prepared = PreparedMesh{};
    return true;
}

void DestroyMesh(Mesh &mesh) {
    for (MeshSurface &surface : mesh.surfaces) {
        FreeSurfaceBuffers(surface);
    }
    mesh = Mesh{};
}

void BindSurface(const MeshSurface &s, bool withUv1) {
    glBindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
    const auto at = [](std::size_t offset) { return reinterpret_cast<const void *>(offset); };
    glVertexAttribPointer(kAttrPosition, 3, GL_FLOAT, GL_FALSE, s.stride, at(0));
    glEnableVertexAttribArray(kAttrPosition);
    glVertexAttribPointer(kAttrUv0, 2, GL_FLOAT, GL_FALSE, s.stride, at(12));
    glEnableVertexAttribArray(kAttrUv0);
    if (withUv1 && s.uv1Offset != 0) {
        glVertexAttribPointer(kAttrUv1, 2, GL_FLOAT, GL_FALSE, s.stride, at(s.uv1Offset));
        glEnableVertexAttribArray(kAttrUv1);
    } else {
        glDisableVertexAttribArray(kAttrUv1);
    }
}

void BindSkinnedSurface(const MeshSurface &s) {
    glBindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
    const auto at = [](std::size_t offset) { return reinterpret_cast<const void *>(offset); };
    glVertexAttribPointer(kAttrPosition, 3, GL_FLOAT, GL_FALSE, s.stride, at(0));
    glEnableVertexAttribArray(kAttrPosition);
    glVertexAttribPointer(kAttrUv0, 2, GL_FLOAT, GL_FALSE, s.stride, at(12));
    glEnableVertexAttribArray(kAttrUv0);
    // The skin bytes: four bone numbers then four weights (D-130), normalised to 0..1 and turned back into integers by
    // the shader (world_skinned.vert), so that no integer-attribute conversion is relied on.
    glVertexAttribPointer(kAttrBoneIds, 4, GL_UNSIGNED_BYTE, GL_TRUE, s.stride, at(s.skinOffset));
    glEnableVertexAttribArray(kAttrBoneIds);
    glVertexAttribPointer(kAttrBoneWeights, 4, GL_UNSIGNED_BYTE, GL_TRUE, s.stride, at(s.skinOffset + 4u));
    glEnableVertexAttribArray(kAttrBoneWeights);
}

void BindBumpSurface(const MeshSurface &s) {
    BindSurface(s, false);
    const auto at = [](std::size_t offset) { return reinterpret_cast<const void *>(offset); };
    glVertexAttribPointer(kAttrTangent, 4, GL_UNSIGNED_BYTE, GL_TRUE, s.stride, at(s.tangentOffset));
    glEnableVertexAttribArray(kAttrTangent);
    glVertexAttribPointer(kAttrBitangent, 4, GL_UNSIGNED_BYTE, GL_TRUE, s.stride, at(s.tangentOffset + 4u));
    glEnableVertexAttribArray(kAttrBitangent);
}

void UnbindSkinnedSurface() {
    glDisableVertexAttribArray(kAttrBoneIds);
    glDisableVertexAttribArray(kAttrBoneWeights);
}

void DrawSurface(const MeshSurface &s) {
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(s.triangleCount * 3), GL_UNSIGNED_SHORT, nullptr);
}

void DrawSurfaceRange(unsigned first, unsigned count) {
    // The bound index buffer holds 16-bit indices: the offset is in bytes.
    const auto offset = static_cast<std::uintptr_t>(first) * 3 * sizeof(std::uint16_t);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count * 3), GL_UNSIGNED_SHORT,
                   reinterpret_cast<const void *>(offset));
}

} // namespace render

namespace render {

bool CreateCubeMesh(Mesh &out, const char *&error) {
    DestroyMesh(out);
    error = nullptr;
    // meshutil.cpp:4-33 (core/blitz_cube.h holds the tables): face normals are not needed (no lights); texture
    // coordinates and vertex order are.
    MeshSurface s;
    s.vertexCount = core::blitz_cube::kVertexCount;
    s.triangleCount = core::blitz_cube::kTriangleCount;
    s.stride = 20; // position (3 x f32) and uv0 (2 x f32)
    s.color[0] = s.color[1] = s.color[2] = s.color[3] = 255;
    std::vector<float> vertices(24 * 5);
    for (int k = 0; k < 24; ++k) {
        // Box::corner (geom.h:361-363): bit 0 x, bit 1 y, bit 2 z
        vertices[k * 5 + 0] = core::blitz_cube::VertexCoord(k, 0);
        vertices[k * 5 + 1] = core::blitz_cube::VertexCoord(k, 1);
        vertices[k * 5 + 2] = core::blitz_cube::VertexCoord(k, 2);
        vertices[k * 5 + 3] = core::blitz_cube::kUv[k % 4][0];
        vertices[k * 5 + 4] = core::blitz_cube::kUv[k % 4][1];
    }
    std::vector<std::uint16_t> indices;
    for (int k = 0; k < 24; k += 4) { // meshutil.cpp:28-29
        const std::uint16_t b = static_cast<std::uint16_t>(k);
        indices.insert(indices.end(), {b, static_cast<std::uint16_t>(b + 1), static_cast<std::uint16_t>(b + 2), b,
                                       static_cast<std::uint16_t>(b + 2), static_cast<std::uint16_t>(b + 3)});
    }
    s.positions.resize(24 * 3);
    for (int k = 0; k < 24; ++k) {
        for (int c = 0; c < 3; ++c) {
            s.positions[k * 3 + c] = vertices[k * 5 + c];
        }
    }
    s.indices = indices;
    glGenBuffers(1, &s.vertexBuffer);
    glGenBuffers(1, &s.indexBuffer);
    if (s.vertexBuffer == 0 || s.indexBuffer == 0) {
        FreeSurfaceBuffers(s);
        error = "glGenBuffers failed";
        return false;
    }
    glBindBuffer(GL_ARRAY_BUFFER, s.vertexBuffer);
    std::vector<float> uv(24 * 2);
    for (int k = 0; k < 24; ++k) {
        uv[k * 2 + 0] = vertices[k * 5 + 3];
        uv[k * 2 + 1] = vertices[k * 5 + 4];
    }
    const std::vector<std::uint8_t> block = WithTangents(reinterpret_cast<const std::uint8_t *>(vertices.data()), 20, 24,
                                                         s.positions.data(), uv.data(), indices.data(), 12);
    s.tangentOffset = 20;
    s.stride = static_cast<std::uint16_t>(20 + core::kTangentBytes);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(block.size()), block.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint16_t)),
                 indices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    Mesh mesh;
    mesh.vertexCount = 24;
    mesh.triangleCount = 12;
    mesh.gpuBytes = static_cast<std::uint32_t>(block.size() + indices.size() * 2);
    mesh.cpuBytes = static_cast<std::uint32_t>(s.positions.size() * sizeof(float) + indices.size() * 2);
    mesh.surfaces.push_back(static_cast<MeshSurface &&>(s));
    ComputeBounds(mesh); // before BuildCollider: it reads the positions
    const std::uint32_t colliderBytes = BuildCollider(mesh);
    if (mesh.collider != nullptr) {
        mesh.cpuBytes = colliderBytes;
    }
    out = static_cast<Mesh &&>(mesh);
    return true;
}

} // namespace render
