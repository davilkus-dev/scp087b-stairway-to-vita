// Where the player can walk: a 0.15 grid whose steps are tested with the game's own ellipsoid sweeps, kept on disk
// between runs.
#include "nav.h"
#include "game/collision_types.h"
#include "game/floor_placement.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
using namespace game;
namespace nav {
long Graph::expansions = 0, Graph::memoHits = 0;
namespace {
struct Lab {
    std::unique_ptr<scene::Scene> sc;
    std::unique_ptr<collision::World> w;
    scene::EntityId mover = 0;
    std::map<std::pair<int, int>, scene::EntityId> ents;
    std::vector<scene::EntityId> shown;
    std::string cur;
} L;
struct ME {
    bool ok[8];
    float dy[8];
    float drop[8];
};
std::unordered_map<std::string, ME> memo;
scene::ModelGeometry geo[(int)Room::kCount];
const render::Mesh *msh[(int)Room::kCount];
bool geoInit = false;
void InitLab(host::Core &c) {
    if (!geoInit) {
        for (int r = 1; r < (int)Room::kCount; ++r) {
            FloorRoom fr;
            if (LookupFloorRoom(c.R(), (Room)r, fr)) {
                geo[r] = fr.geometry;
                msh[r] = fr.mesh;
            }
        }
        geoInit = true;
    }
    if (!L.sc) {
        L.sc = std::make_unique<scene::Scene>();
        L.w = std::make_unique<collision::World>(*L.sc);
        SetupCollisions(*L.w);
        L.mover = L.sc->CreatePivot();
        L.sc->EntityRadius(L.mover, 0.2f, 0.72f);
        L.sc->EntityType(L.mover, hit_player);
    }
}
struct RS {
    int off;
    int room;
};
void Show(const std::vector<RS> &set, const std::string &key) {
    if (L.cur == key)
        return;
    for (auto e : L.shown)
        L.sc->HideEntity(e);
    L.shown.clear();
    if (L.ents.size() > 40) {
        for (auto &p : L.ents)
            L.sc->FreeEntity(p.second);
        L.ents.clear();
    }
    for (auto &r : set) {
        auto k = std::make_pair(r.off, r.room);
        auto it = L.ents.find(k);
        scene::EntityId e;
        if (it == L.ents.end()) {
            e = CreateFloorRoom(*L.sc, msh[r.room], geo[r.room], r.off + 100);
            L.ents[k] = e;
        } else
            e = it->second;
        L.sc->ShowEntity(e);
        L.shown.push_back(e);
    }
    L.cur = key;
    L.sc->PositionEntity(L.mover, 0, 500, 0);
    L.sc->ResetEntity(L.mover);
    L.w->UpdateWorld();
    L.w->UpdateWorld();
}
} // namespace
// The memo on disk: a cell in a set of rooms always gives the same answer, so all runs share it.
static std::vector<std::string> fresh;
void LoadMemo(const char *p) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return;
    int n;
    while (fread(&n, 4, 1, f) == 1) {
        std::string k(n, 0);
        ME m;
        if (fread(&k[0], 1, n, f) != (size_t)n || fread(&m, sizeof m, 1, f) != 1)
            break;
        memo.emplace(std::move(k), m);
    }
    fclose(f);
}
void SaveFresh(const char *p) {
    if (fresh.empty())
        return;
    FILE *f = fopen(p, "wb");
    for (auto &k : fresh) {
        int n = k.size();
        const ME &m = memo.at(k);
        fwrite(&n, 4, 1, f);
        fwrite(k.data(), 1, n, f);
        fwrite(&m, sizeof m, 1, f);
    }
    fclose(f);
    fresh.clear();
}
void Graph::Reset() {
    n_.clear();
    col_.clear();
    boxes_.clear();
    for (auto &b : byBand_)
        b.clear();
    InitLab(c_);
    const MapPlan &p = c_.S().plan;
    for (int f = 0; f <= kFloorAmount; ++f) {
        int r = (int)p.floors[f].room;
        if (!r || !geo[r].hasRestBox || !msh[r])
            continue;
        const auto &bx = geo[r].restBox;
        if (bx.a.x > bx.b.x)
            continue;
        Box b;
        b.floor = f;
        b.room = r;
        FloorPlacement pl = PlaceFloor(f);
        bool t = pl.turnYaw != 0;
        float x0 = bx.a.x, x1 = bx.b.x, z0 = bx.a.z, z1 = bx.b.z;
        if (t) {
            float a = -x1, bb = -x0;
            x0 = a;
            x1 = bb;
            a = -z1;
            bb = -z0;
            z0 = a;
            z1 = bb;
        }
        b.a[0] = x0 + pl.x;
        b.b[0] = x1 + pl.x;
        b.a[1] = bx.a.y + pl.y;
        b.b[1] = bx.b.y + pl.y;
        b.a[2] = z0 + pl.z;
        b.b[2] = z1 + pl.z;
        int id = boxes_.size();
        boxes_.push_back(b);
        for (int k = std::max(0, (int)std::floor(-b.b[1] / 2) - 1); k <= std::min(219, (int)std::ceil(-b.a[1] / 2) + 1);
             ++k)
            byBand_[k].push_back(id);
    }
}
static std::uint64_t CK(int ix, int iz) {
    return ((std::uint64_t)(std::uint32_t)ix << 32) | (std::uint32_t)iz;
}
int Graph::Get(int ix, int iz, float y) {
    auto &v = col_[CK(ix, iz)];
    for (int i : v)
        if (std::fabs(n_[i].y - y) < 0.25f)
            return i;
    Node nn;
    nn.ix = ix;
    nn.iz = iz;
    nn.y = y;
    n_.push_back(nn);
    v.push_back((int)n_.size() - 1);
    return (int)n_.size() - 1;
}
void Graph::Expand(int i) {
    if (n_[i].done)
        return;
    ++expansions;
    const int ix = n_[i].ix, iz = n_[i].iz;
    const float y = n_[i].y, x = ix * H + OFF, z = iz * H + OFF;
    int band = std::clamp((int)std::lround(-y / 2), 0, 219);
    int base = band & ~1;
    const float relY = y + 2 * base;
    std::vector<RS> set;
    for (int id : byBand_[band]) {
        const Box &b = boxes_[id];
        if (b.a[0] < x + 0.5f && b.b[0] > x - 0.5f && b.a[2] < z + 0.5f && b.b[2] > z - 0.5f && b.a[1] < y + 1.0f &&
            b.b[1] > y - 3.2f)
            set.push_back({b.floor - base, b.room});
    }
    std::string sk;
    for (auto &r : set) {
        sk.push_back((char)(r.off + 64));
        sk.push_back((char)r.room);
    }
    std::string key = sk;
    int q[3] = {ix, iz, (int)std::lround(relY * 50)};
    key.append((char *)q, sizeof q);
    auto it = memo.find(key);
    if (it == memo.end()) {
        bool endRoom = false;
        for (auto &r : set)
            endRoom |= r.room == (int)Room::MapEnding || r.room == (int)Room::MapEndingA2;
        ME m;
        Show(set, sk);
        auto &sc = *L.sc;
        auto &w = *L.w;
        const float by = relY - 200.0f; // the lab's floor 100 stands for `base`
        for (int d = 0; d < 8; ++d) {
            const float tx = (ix + DX[d]) * H + OFF, tz = (iz + DZ[d]) * H + OFF;
            sc.PositionEntity(L.mover, x, by + 0.012f, z);
            sc.ResetEntity(L.mover);
            w.UpdateWorld();
            sc.PositionEntity(L.mover, x, by + 0.012f, z);
            sc.ResetEntity(L.mover);
            float nx = x, nz = z;
            for (int k = 0; k < 5; ++k) {
                sc.TranslateEntity(L.mover, tx - nx, 0, tz - nz);
                w.UpdateWorld();
                nx = sc.EntityX(L.mover);
                nz = sc.EntityZ(L.mover);
                if (std::fabs(nx - tx) < 0.03f && std::fabs(nz - tz) < 0.03f)
                    break;
            }
            m.ok[d] = std::fabs(nx - tx) < 0.05f && std::fabs(nz - tz) < 0.05f;
            m.dy[d] = 0;
            m.drop[d] = 0;
            if (!m.ok[d])
                continue;
            float yy = sc.EntityY(L.mover);
            bool rest = false;
            for (int k = 0; k < 60; ++k) {
                sc.TranslateEntity(L.mover, 0, -0.05f, 0);
                w.UpdateWorld();
                float ny = sc.EntityY(L.mover);
                if (ny > yy - 0.045f) {
                    yy = ny;
                    rest = true;
                    break;
                }
                yy = ny;
            }
            if (!rest) {
                m.ok[d] = false;
                continue;
            }
            nx = sc.EntityX(L.mover);
            nz = sc.EntityZ(L.mover);
            if (std::fabs(nx - tx) > 0.075f || std::fabs(nz - tz) > 0.075f) {
                m.ok[d] = false;
                continue;
            }
            if (L.w->LinePick(x, by, z, nx - x, 0, nz - z) != scene::kNoEntity &&
                L.w->LinePick(x, by + 0.3f, z, nx - x, yy - by, nz - z) != scene::kNoEntity) {
                m.ok[d] = false;
                continue;
            }
            {
                if (w.LinePick(tx, yy + 0.2f, tz, 0, -1.3f, 0, 0.18f) == scene::kNoEntity) {
                    m.ok[d] = false;
                    continue;
                }
                const float yc = yy + 0.2f - 1.3f * w.PickedTime() + 0.544f;
                if (!endRoom && w.LinePick(tx, yy + 0.2f, tz, 0, -1.35f, 0, 0.03f) == scene::kNoEntity) {
                    m.ok[d] = false;
                    continue;
                }
                if (std::fabs(yc - yy) > 0.3f) {
                    m.ok[d] = false;
                    continue;
                }
                yy = yc;
            }
            m.dy[d] = yy - by;
            m.drop[d] = by - yy;
            if (yy - by > 0.45f)
                m.ok[d] = false;
            if (m.ok[d]) {
                static const float HH[4][2] = {{-0.3f, 0.165f}, {0, 0.165f}, {0.22f, 0.16f}, {0.45f, 0.13f}};
                for (int hq = 0; hq < 4 && m.ok[d]; ++hq)
                    for (int q = 0; q < 8; ++q) {
                        const float a = q * 0.785398f;
                        if (std::cos(a) * DX[d] + std::sin(a) * DZ[d] < -0.1f)
                            continue;
                        if (w.LinePick(tx, yy + HH[hq][0], tz, HH[hq][1] * std::cos(a), 0, HH[hq][1] * std::sin(a)) !=
                            scene::kNoEntity) {
                            m.ok[d] = false;
                            break;
                        }
                    }
            }
        }
        fresh.push_back(key);
        it = memo.emplace(std::move(key), m).first;
    } else
        ++memoHits;
    const ME m = it->second;
    for (int d = 0; d < 8; ++d) {
        if (!m.ok[d]) {
            n_[i].e[d].to = -1;
            continue;
        }
        int j = Get(ix + DX[d], iz + DZ[d], y + m.dy[d]);
        n_[i].e[d].to = j;
        n_[i].e[d].drop = m.drop[d];
    }
    // a diagonal needs both straights (no corner cutting)
    for (int d = 1; d < 8; d += 2)
        if (n_[i].e[(d + 7) % 8].to < 0 || n_[i].e[(d + 1) % 8].to < 0)
            n_[i].e[d].to = -1;
    n_[i].done = true;
}
float Graph::Clear(int i) {
    if (n_[i].clear >= 0)
        return n_[i].clear;
    Expand(i);
    int b = 0;
    for (int d = 0; d < 8; ++d)
        if (n_[i].e[d].to < 0 || n_[i].e[d].drop > 1.2f)
            ++b;
    float c = b ? 0.f : 1.f;
    if (!b) {
        c = 2;
        for (int d = 0; d < 8; d += 2) {
            int j = n_[i].e[d].to;
            Expand(j);
            for (int k = 0; k < 8; ++k)
                if (n_[j].e[k].to < 0 || n_[j].e[k].drop > 1.2f)
                    c = 1;
        }
    }
    n_[i].clear = c;
    return c;
}
int Graph::NodeAt(float x, float y, float z) {
    int bx = (int)std::lround((x - OFF) / H), bz = (int)std::lround((z - OFF) / H);
    int best = -1;
    float bd = 1e9;
    for (int r = 0; r <= 2; ++r) {
        for (int dx = -r; dx <= r; ++dx)
            for (int dz = -r; dz <= r; ++dz) {
                if (std::max(std::abs(dx), std::abs(dz)) != r)
                    continue;
                auto it = col_.find(CK(bx + dx, bz + dz));
                if (it == col_.end())
                    continue;
                for (int i : it->second) {
                    float ddx = n_[i].ix * H + OFF - x, ddz = n_[i].iz * H + OFF - z, ddy = n_[i].y - y;
                    if (std::fabs(ddy) > 0.35f)
                        continue;
                    float d = ddx * ddx + ddz * ddz + ddy * ddy * 0.5f;
                    if (d < bd) {
                        bd = d;
                        best = i;
                    }
                }
            }
        if (best >= 0)
            return best;
    }
    // unknown place: make a node by settling here (only when nothing is near)
    return Get(bx, bz, y);
}
bool Graph::Has(float x, float y, float z, float tol) const {
    const int bx = (int)std::lround((x - OFF) / H), bz = (int)std::lround((z - OFF) / H);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz) {
            auto it = col_.find(CK(bx + dx, bz + dz));
            if (it == col_.end())
                continue;
            for (int i : it->second)
                if (std::fabs(n_[i].y - y) < tol)
                    return true;
        }
    return false;
}
int Graph::NodeNear(float x, float y, float z) const {
    const int bx = (int)std::lround((x - OFF) / H), bz = (int)std::lround((z - OFF) / H);
    int b = -1;
    float bd = 1e9;
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz) {
            auto it = col_.find(CK(bx + dx, bz + dz));
            if (it == col_.end())
                continue;
            for (int i : it->second) {
                float d = std::fabs(n_[i].y - y);
                if (d > 0.75f)
                    continue;
                d += 0.1f * (std::abs(dx) + std::abs(dz));
                if (d < bd) {
                    bd = d;
                    b = i;
                }
            }
        }
    return b;
}
} // namespace nav
