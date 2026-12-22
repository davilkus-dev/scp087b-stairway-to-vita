#pragma once

// Per-vertex tangent and bitangent of a mesh surface for the bump shader (world_ffp_bump, OB-002, D-183): the directions in the
// mesh's space in which u and v of UV set 0 grow. Made once when a mesh is loaded (render/mesh.cpp). Plain C++.
//
// A vertex gets the mean of the unit directions of its triangles. Triangles whose UVs are degenerate (no area, or u and v along
// one line) are left out; a vertex left with nothing usable gets some pair at right angles to its faces (its texels are one
// point there, so the relief is not seen). The normal is not stored: the shader takes it from the two directions and turns it
// towards the viewer.
//
// Encoding (8 bytes per vertex): tangent x, y, z, 128, bitangent x, y, z, 128; a component c is round(c * 127) + 128, which the
// shader reads as a normalised unsigned byte and turns back with (v * 255 - 128) / 127.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace core {

constexpr std::size_t kTangentBytes = 8;

namespace tangent_detail {

struct V3 {
    float x = 0, y = 0, z = 0;
};
inline V3 operator-(const V3 &a, const V3 &b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 operator+(const V3 &a, const V3 &b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 operator*(const V3 &a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float Dot(const V3 &a, const V3 &b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 Cross(const V3 &a, const V3 &b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
// The unit vector of `a`; false (and `a` untouched) if it has no direction.
inline bool Normalise(V3 &a) {
    const float length = std::sqrt(Dot(a, a));
    if (!(length > 1e-12f)) {
        return false;
    }
    a = a * (1.0f / length);
    return true;
}

} // namespace tangent_detail

// `positions`: 3 floats per vertex; `uv`: 2 floats per vertex; `indices`: 3 per triangle, all below vertexCount. `out`:
// kTangentBytes per vertex.
inline void TangentBasis(const float *positions, const float *uv, std::size_t vertexCount, const std::uint16_t *indices,
                         std::size_t triangleCount, std::uint8_t *out) {
    using namespace tangent_detail;
    std::vector<V3> tangent(vertexCount), bitangent(vertexCount), normal(vertexCount);
    for (std::size_t t = 0; t < triangleCount; ++t) {
        const std::uint16_t *i = indices + 3 * t;
        const auto at = [&](unsigned k) {
            return V3{positions[3 * i[k]], positions[3 * i[k] + 1], positions[3 * i[k] + 2]};
        };
        const V3 e1 = at(1) - at(0), e2 = at(2) - at(0);
        V3 face = Cross(e1, e2);
        if (!Normalise(face)) {
            continue;
        }
        for (unsigned k = 0; k < 3; ++k) {
            normal[i[k]] = normal[i[k]] + face;
        }
        const float du1 = uv[2 * i[1]] - uv[2 * i[0]], dv1 = uv[2 * i[1] + 1] - uv[2 * i[0] + 1];
        const float du2 = uv[2 * i[2]] - uv[2 * i[0]], dv2 = uv[2 * i[2] + 1] - uv[2 * i[0] + 1];
        const float det = du1 * dv2 - du2 * dv1;
        if (!(std::fabs(det) > 1e-9f)) {
            continue;
        }
        const float sign = det < 0.0f ? -1.0f : 1.0f;
        V3 u = (e1 * dv2 - e2 * dv1) * sign, v = (e2 * du1 - e1 * du2) * sign;
        if (!Normalise(u) || !Normalise(v) || std::fabs(Dot(u, v)) > 0.98f) {
            continue;
        }
        for (unsigned k = 0; k < 3; ++k) {
            tangent[i[k]] = tangent[i[k]] + u;
            bitangent[i[k]] = bitangent[i[k]] + v;
        }
    }
    for (std::size_t n = 0; n < vertexCount; ++n) {
        V3 u = tangent[n], v = bitangent[n];
        V3 both = Cross(u, v);
        if (!Normalise(u) || !Normalise(v) || !Normalise(both)) {
            V3 face = normal[n];
            if (!Normalise(face)) {
                face = {0, 0, 1};
            }
            u = Cross(std::fabs(face.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}, face);
            Normalise(u);
            v = Cross(face, u);
        }
        const float c[6] = {u.x, u.y, u.z, v.x, v.y, v.z};
        std::uint8_t *o = out + kTangentBytes * n;
        for (unsigned k = 0; k < 6; ++k) {
            const float clamped = c[k] < -1.0f ? -1.0f : (c[k] > 1.0f ? 1.0f : c[k]);
            o[k < 3 ? k : k + 1] = static_cast<std::uint8_t>(static_cast<int>(std::floor(clamped * 127.0f + 0.5f)) + 128);
        }
        o[3] = 128;
        o[7] = 128;
    }
}

} // namespace core
