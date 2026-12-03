#include "mesh.h"

#include "core/blitz_cube.h"
#include "engine/assets/bytes.h"

#include <cstring>

namespace render {
namespace {

constexpr GLuint kAttrPosition = 0;
constexpr GLuint kAttrUv0 = 1;
constexpr GLuint kAttrUv1 = 2;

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

// Box of all vertex positions (the CPU copy), and the OR of the surfaces' fx bits (the culling rules need to know
// whether any surface is "no fog", view_cull.h). An empty mesh gets a zero box.
void ComputeBounds(Mesh &mesh) {
    bool any = false;
    mesh.fxUnion = 0;
    for (const MeshSurface &s : mesh.surfaces) {
        mesh.fxUnion = static_cast<std::uint16_t>(mesh.fxUnion | s.fx);
        for (std::size_t i = 0; i + 2 < s.positions.size(); i += 3) {
            for (unsigned c = 0; c < 3; ++c) {
                const float v = s.positions[i + c];
                if (!any || v < mesh.boundsMin[c]) {
                    mesh.boundsMin[c] = v;
                }
                if (!any || v > mesh.boundsMax[c]) {
                    mesh.boundsMax[c] = v;
                }
            }
            any = true;
        }
    }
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
    }
    return g;
}

bool CreateMesh(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Mesh &out, const char *&error) {
    DestroyMesh(out);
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

    mesh.surfaces.resize(view.surfaceCount);
    std::uint32_t cpuBytes = 0;
    std::uint32_t gpuBytes = 0;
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

        // GPU buffers: the stored blocks as they are. A surface without triangles gets no buffers.
        if (r.vertexCount != 0 && r.triangleCount != 0) {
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
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexBytes), vertices, GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indexBytes), indices, GL_STATIC_DRAW);
            gpuBytes += static_cast<std::uint32_t>(vertexBytes + indexBytes);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    ComputeBounds(mesh);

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
        mesh.skin.assign(data + view.skin.offset, data + view.skin.offset + view.skin.size);
        cpuBytes += view.skin.size;
    }
    mesh.gpuBytes = gpuBytes;
    mesh.cpuBytes = cpuBytes;
    out = static_cast<Mesh &&>(mesh);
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

void DrawSurface(const MeshSurface &s) {
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(s.triangleCount * 3), GL_UNSIGNED_SHORT, nullptr);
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
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(),
                 GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint16_t)),
                 indices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    Mesh mesh;
    mesh.vertexCount = 24;
    mesh.triangleCount = 12;
    mesh.gpuBytes = static_cast<std::uint32_t>(vertices.size() * sizeof(float) + indices.size() * 2);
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
