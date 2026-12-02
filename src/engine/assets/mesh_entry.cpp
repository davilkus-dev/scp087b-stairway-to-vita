#include "mesh_entry.h"

#include "engine/assets/bytes.h"

#include <cstring>

namespace assets {
namespace {

constexpr std::uint16_t kMeshVersion = 2;
constexpr std::uint8_t kKnownVertexFlags = kVertexColors | kVertexUv1 | kVertexSkin;
constexpr std::uint8_t kMaxBrushBlend = 5;
constexpr unsigned kPositionAndUv0Bytes = 20; // f32 x, y, z, u, v

std::uint32_t PadTo4(std::uint32_t value) {
    return (value + 3u) & ~3u;
}

std::uint32_t StrideFor(std::uint8_t vertexFlags) {
    return kPositionAndUv0Bytes + ((vertexFlags & kVertexColors) != 0 ? 4u : 0u) +
           ((vertexFlags & kVertexUv1) != 0 ? 8u : 0u) + ((vertexFlags & kVertexSkin) != 0 ? 8u : 0u);
}

} // namespace

MeshNodeRecord MeshView::Node(unsigned index) const {
    const std::uint8_t *p = data + nodeOffset + index * kMeshNodeBytes;
    MeshNodeRecord node{};
    node.parent = ReadI16(p);
    node.firstSurface = ReadU16(p + 2);
    node.surfaceCount = ReadU16(p + 4);
    node.nameLength = ReadU16(p + 6);
    node.name = reinterpret_cast<const char *>(data + stringOffset + ReadU32(p + 8));
    for (unsigned i = 0; i < 3; ++i) {
        node.position[i] = ReadF32(p + 12 + 4 * i);
        node.scale[i] = ReadF32(p + 24 + 4 * i);
    }
    for (unsigned i = 0; i < 4; ++i) {
        node.rotation[i] = ReadF32(p + 36 + 4 * i);
    }
    return node;
}

MeshSurfaceRecord MeshView::Surface(unsigned index) const {
    const std::uint8_t *p = data + surfaceOffset + index * kMeshSurfaceBytes;
    MeshSurfaceRecord s{};
    s.vertexCount = ReadU32(p);
    s.triangleCount = ReadU32(p + 4);
    s.vertexOffset = ReadU32(p + 8);
    s.indexOffset = ReadU32(p + 12);
    for (unsigned i = 0; i < 4; ++i) {
        s.color[i] = p[16 + i];
    }
    s.blend = p[20];
    s.vertexFlags = p[21];
    s.fx = ReadU16(p + 22);
    s.textureCount = p[24];
    for (unsigned i = 0; i < kMeshMaxTextures; ++i) {
        const std::uint8_t *t = p + 28 + 12 * i;
        s.textures[i].name = reinterpret_cast<const char *>(data + stringOffset + ReadU32(t));
        s.textures[i].nameLength = ReadU16(t + 4);
        s.textures[i].slot = t[6];
        s.textures[i].blend = t[7];
        s.textures[i].flags = ReadU16(t + 8);
    }
    s.stride = static_cast<std::uint16_t>(StrideFor(s.vertexFlags));
    unsigned next = kPositionAndUv0Bytes;
    if ((s.vertexFlags & kVertexColors) != 0) {
        s.colorOffset = static_cast<std::uint16_t>(next);
        next += 4;
    }
    if ((s.vertexFlags & kVertexUv1) != 0) {
        s.uv1Offset = static_cast<std::uint16_t>(next);
        next += 8;
    }
    if ((s.vertexFlags & kVertexSkin) != 0) {
        s.skinOffset = static_cast<std::uint16_t>(next);
    }
    return s;
}

// Rules and their order are mirrored by tests/loader_port.py (and checked at conversion time by the
// independent reader tests/mesh_reader.py): keep the three in step.
ParseStatus ParseMesh(const Entry &entry, const std::uint8_t *data, std::size_t size, MeshView &out) {
    out = MeshView{};
    if (size < kMeshHeaderBytes) {
        return ParseStatus::TooShort;
    }
    if (std::memcmp(data, "VMSH", 4) != 0) {
        return ParseStatus::BadMagic;
    }
    if (ReadU16(data + 4) != kMeshVersion) {
        return ParseStatus::BadVersion;
    }
    const std::uint16_t loadKind = ReadU16(data + 6);
    const std::uint16_t nodeCount = ReadU16(data + 8);
    const std::uint16_t surfaceCount = ReadU16(data + 10);
    const std::uint32_t vertexCount = ReadU32(data + 12);
    const std::uint32_t triangleCount = ReadU32(data + 16);
    const std::uint32_t nodeOffset = ReadU32(data + 20);
    const std::uint32_t surfaceOffset = ReadU32(data + 24);
    const std::uint32_t stringOffset = ReadU32(data + 28);
    const std::uint32_t stringSize = ReadU32(data + 32);
    const std::uint32_t dataOffset = ReadU32(data + 36);
    const std::uint32_t total = ReadU32(data + 40);
    const std::uint32_t skinOffset = ReadU32(data + 44);

    if (loadKind > 1 || nodeCount < 1 || (loadKind == 0 && nodeCount != 1)) {
        return ParseStatus::BadHeader;
    }
    if (total != size) {
        return ParseStatus::BadSize;
    }
    const std::uint64_t surfaceTableEnd =
        static_cast<std::uint64_t>(surfaceOffset) + static_cast<std::uint64_t>(surfaceCount) * kMeshSurfaceBytes;
    if (nodeOffset != kMeshHeaderBytes ||
        surfaceOffset != kMeshHeaderBytes + static_cast<std::uint32_t>(nodeCount) * kMeshNodeBytes ||
        stringOffset != surfaceTableEnd) {
        return ParseStatus::BadTable;
    }
    if (static_cast<std::uint64_t>(stringOffset) + stringSize > size) {
        return ParseStatus::BadTable;
    }
    const std::uint32_t skinAt = stringOffset + PadTo4(stringSize);
    if ((skinOffset != 0 && skinOffset != skinAt) || (skinOffset != 0 && loadKind != 1) || dataOffset > total) {
        return ParseStatus::BadHeader;
    }
    MeshSkinSummary skin;
    if (skinOffset != 0) {
        if (static_cast<std::uint64_t>(skinOffset) + kMeshSkinHeaderBytes > size) {
            return ParseStatus::BadBlock;
        }
        const std::uint8_t *h = data + skinOffset;
        skin.offset = skinOffset;
        skin.objectCount = ReadU32(h);
        skin.frameCount = ReadU32(h + 4);
        skin.positionKeys = ReadU32(h + 16);
        skin.scaleKeys = ReadU32(h + 20);
        skin.rotationKeys = ReadU32(h + 24);
        const std::uint64_t skinSize =
            kMeshSkinHeaderBytes + static_cast<std::uint64_t>(skin.objectCount) * kMeshSkinObjectBytes +
            static_cast<std::uint64_t>(skin.positionKeys) * 16 + static_cast<std::uint64_t>(skin.scaleKeys) * 16 +
            static_cast<std::uint64_t>(skin.rotationKeys) * 20;
        if (static_cast<std::uint64_t>(skinOffset) + skinSize != dataOffset) {
            return ParseStatus::BadBlock;
        }
        skin.size = static_cast<std::uint32_t>(skinSize);
    } else if (dataOffset != skinAt) {
        return ParseStatus::BadHeader;
    }
    if (entry.meta0 != vertexCount || entry.meta1 != triangleCount) {
        return ParseStatus::BadHeader;
    }

    // Fill the view first: the checks below read the tables through its accessors.
    out.data = data;
    out.size = size;
    out.loadKind = loadKind;
    out.nodeCount = nodeCount;
    out.surfaceCount = surfaceCount;
    out.vertexCount = vertexCount;
    out.triangleCount = triangleCount;
    out.nodeOffset = nodeOffset;
    out.surfaceOffset = surfaceOffset;
    out.stringOffset = stringOffset;
    out.stringSize = stringSize;
    out.dataOffset = dataOffset;
    out.skin = skin;

    unsigned covered = 0;
    for (unsigned i = 0; i < nodeCount; ++i) {
        const std::uint8_t *p = data + nodeOffset + i * kMeshNodeBytes;
        const std::int16_t parent = ReadI16(p);
        const std::uint16_t first = ReadU16(p + 2);
        const std::uint16_t count = ReadU16(p + 4);
        const std::uint32_t nameLength = ReadU16(p + 6);
        const std::uint32_t nameOffset = ReadU32(p + 8);
        if ((i == 0 && parent != -1) || parent < -1 || parent >= static_cast<std::int16_t>(i)) {
            out = MeshView{};
            return ParseStatus::BadTable;
        }
        if (first != covered) {
            out = MeshView{};
            return ParseStatus::BadTable;
        }
        covered += count;
        if (static_cast<std::uint64_t>(nameOffset) + nameLength > stringSize) {
            out = MeshView{};
            return ParseStatus::BadReference;
        }
    }
    if (covered != surfaceCount) {
        out = MeshView{};
        return ParseStatus::BadTable;
    }

    std::uint64_t cursor = dataOffset;
    std::uint64_t vertexSum = 0;
    std::uint64_t triangleSum = 0;
    for (unsigned i = 0; i < surfaceCount; ++i) {
        const MeshSurfaceRecord s = out.Surface(i);
        ParseStatus failure = ParseStatus::Ok;
        if ((s.vertexFlags & ~kKnownVertexFlags) != 0 || ((s.vertexFlags & kVertexSkin) != 0) != (skinOffset != 0)) {
            failure = ParseStatus::BadFlags;
        } else if (s.textureCount > kMeshMaxTextures || s.blend > kMaxBrushBlend) {
            failure = ParseStatus::BadTable;
        } else if (s.vertexCount > kMeshMaxSurfaceVertices) {
            failure = ParseStatus::BadBlock;
        } else if (s.vertexOffset != cursor ||
                   s.indexOffset != cursor + static_cast<std::uint64_t>(s.stride) * s.vertexCount) {
            failure = ParseStatus::BadBlock;
        }
        if (failure == ParseStatus::Ok) {
            const std::uint64_t indexBytes = static_cast<std::uint64_t>(s.triangleCount) * 6;
            cursor = s.indexOffset + indexBytes + ((4 - (indexBytes & 3)) & 3);
            if (cursor > total) {
                failure = ParseStatus::BadBlock;
            }
        }
        if (failure == ParseStatus::Ok) {
            for (unsigned t = 0; t < s.textureCount; ++t) {
                const std::uint8_t *record = data + surfaceOffset + i * kMeshSurfaceBytes + 28 + 12 * t;
                if (static_cast<std::uint64_t>(ReadU32(record)) + s.textures[t].nameLength > stringSize) {
                    failure = ParseStatus::BadReference;
                    break;
                }
                if (s.textures[t].slot >= kMeshMaxTextures ||
                    ((s.textures[t].flags & kMeshTexUv1) != 0 && (s.vertexFlags & kVertexUv1) == 0)) {
                    failure = ParseStatus::BadFlags;
                    break;
                }
            }
        }
        if (failure != ParseStatus::Ok) {
            out = MeshView{};
            return failure;
        }
        vertexSum += s.vertexCount;
        triangleSum += s.triangleCount;
    }
    if (cursor != total || vertexSum != vertexCount || triangleSum != triangleCount) {
        out = MeshView{};
        return cursor != total ? ParseStatus::BadBlock : ParseStatus::BadHeader;
    }
    return ParseStatus::Ok;
}

} // namespace assets
