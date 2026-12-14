// Throwaway host differential test for docs/BLITZ_RUNTIME_AUDIT.md: the entity commands of the Blitz3D runtime
// (the unmodified text of bbblitz3d.cpp: EntityParent, EntityX..EntityRoll, MoveEntity ... AlignToVector, TFormPoint,
// TFormVector, TFormNormal, DeltaYaw, DeltaPitch, EntityDistance, VectorYaw, VectorPitch; copied and compiled by
// run_collision_audit.py) on the unmodified Blitz Entity/Object classes, against scene::Scene. Random entity trees,
// random commands; every readout is compared bit for bit. Commands the port does not have are only listed.
#include "std.h"

#include "geom.h"

#include "object.h"

#include "engine/scene/scene.h"

#include <cstdio>
#include <random>
#include <string>

// ---- what bbblitz3d.cpp expects around the extracted functions ----------------------------------------------------
static bool debug = false;
#define RTEX(x) throw 1
static const float ctof = 1.0f / 255.0f;
static const float dtor = 0.0174532925199432957692369076848861f;
static const float rtod = 1 / dtor; // bbblitz3d.cpp:45-46
static Vector projected, tformed;
static inline void debugEntity(Entity *) {}
static inline void debugParent(Entity *) {}
static inline void debugObject(Object *) {}
#include "bb_extract.inc"

namespace {
std::mt19937 rng_;
float U(float lo, float hi) { return lo + (hi - lo) * (float)((rng_() >> 8) * (1.0 / 16777216.0)); }
int RI(int lo, int hi) { return lo + (int)(rng_() % (unsigned)(hi - lo + 1)); }
bool Chance(int percent) { return (int)(rng_() % 100) < percent; }
std::uint32_t Bits(float f) {
    std::uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
bool SameF(float a, float b) { return Bits(a) == Bits(b) || (a != a && b != b); }

struct Tally {
    const char *name;
    long checked = 0, bad = 0;
    std::string first;
    void Add(bool same, const std::string &what) {
        ++checked;
        if (!same) {
            ++bad;
            if (first.empty()) first = what;
        }
    }
    void Print() const {
        std::printf("%s %-52s checked=%ld mismatches=%ld%s%s\n", bad ? "DIFF" : "PASS", name, checked, bad, first.empty() ? "" : "  first: ", first.c_str());
    }
};

struct Node {
    ::Object *b;
    scene::EntityId p;
};

bool IsAncestor(const std::vector<Node> &n, ::Entity *maybeAncestor, ::Entity *e) {
    for (::Entity *t = e; t; t = t->getParent()) if (t == maybeAncestor) return true;
    return false;
}
} // namespace

int main() {
    rng_.seed(424242);
    Tally pos{"EntityX/Y/Z local and global"}, ang{"EntityPitch/Yaw/Roll local and global"}, tf{"world transform (matrix and translation)"};
    Tally pointT{"PointEntity then angles"};
    for (int scenario = 0; scenario < 4000; ++scenario) {
        scene::Scene sc;
        std::vector<Node> nodes;
        const int count = RI(2, 7);
        for (int k = 0; k < count; ++k) {
            Node n;
            n.b = new ::Object();
            n.p = sc.CreatePivot();
            if (k > 0 && Chance(75)) {
                const int parent = RI(0, k - 1);
                bbEntityParent(n.b, nodes[(size_t)parent].b, 0);
                sc.EntityParent(n.p, nodes[(size_t)parent].p, false);
            }
            nodes.push_back(n);
        }
        auto readAll = [&](int step, const char *what) {
            for (size_t i = 0; i < nodes.size(); ++i) {
                for (int g = 0; g < 2; ++g) {
                    const float bx = bbEntityX(nodes[i].b, g), by = bbEntityY(nodes[i].b, g), bz = bbEntityZ(nodes[i].b, g);
                    const float px = sc.EntityX(nodes[i].p, g != 0), py = sc.EntityY(nodes[i].p, g != 0), pz = sc.EntityZ(nodes[i].p, g != 0);
                    char buf[260];
                    std::snprintf(buf, sizeof buf, "scenario %d step %d after %s node %zu global %d: Blitz (%a %a %a) port (%a %a %a)", scenario, step, what, i, g, bx, by, bz, px, py, pz);
                    pos.Add(SameF(bx, px) && SameF(by, py) && SameF(bz, pz), buf);
                    const float ba = bbEntityPitch(nodes[i].b, g), bb2 = bbEntityYaw(nodes[i].b, g), bc = bbEntityRoll(nodes[i].b, g);
                    const float pa = sc.EntityPitch(nodes[i].p, g != 0), pb = sc.EntityYaw(nodes[i].p, g != 0), pc = sc.EntityRoll(nodes[i].p, g != 0);
                    std::snprintf(buf, sizeof buf, "scenario %d step %d after %s node %zu global %d: Blitz angles (%a %a %a) port (%a %a %a)", scenario, step, what, i, g, ba, bb2, bc, pa, pb, pc);
                    ang.Add(SameF(ba, pa) && SameF(bb2, pb) && SameF(bc, pc), buf);
                }
                const ::Transform &bt = nodes[i].b->getWorldTform();
                const core::b3d::Transform &pt = sc.WorldTransform(nodes[i].p);
                bool same = SameF(bt.v.x, pt.v.x) && SameF(bt.v.y, pt.v.y) && SameF(bt.v.z, pt.v.z);
                for (int c = 0; c < 3; ++c) {
                    same = same && SameF(bt.m[c].x, pt.m[c].x) && SameF(bt.m[c].y, pt.m[c].y) && SameF(bt.m[c].z, pt.m[c].z);
                }
                tf.Add(same, std::string("world transform after ") + what);
            }
        };
        for (int step = 0; step < 40; ++step) {
            const size_t i = (size_t)RI(0, (int)nodes.size() - 1);
            Node &n = nodes[i];
            const int g = RI(0, 1);
            const char *what = "";
            switch (RI(0, 9)) {
            case 0: { const float x = U(-5, 5), y = U(-5, 5), z = U(-5, 5); bbPositionEntity(n.b, x, y, z, g); sc.PositionEntity(n.p, x, y, z, g != 0); what = "PositionEntity"; break; }
            case 1: { const float x = U(-2, 2), y = U(-2, 2), z = U(-2, 2); bbTranslateEntity(n.b, x, y, z, g); sc.TranslateEntity(n.p, x, y, z, g != 0); what = "TranslateEntity"; break; }
            case 2: { const float x = U(-2, 2), y = U(-2, 2), z = U(-2, 2); bbMoveEntity(n.b, x, y, z); sc.MoveEntity(n.p, x, y, z); what = "MoveEntity"; break; }
            case 3: { const float a = U(-90, 90), b = U(-360, 360), c = U(-180, 180); bbTurnEntity(n.b, a, b, c, g); sc.TurnEntity(n.p, a, b, c, g != 0); what = "TurnEntity"; break; }
            case 4: { const float a = U(-89, 89), b = U(-360, 360), c = U(-180, 180); bbRotateEntity(n.b, a, b, c, g); sc.RotateEntity(n.p, a, b, c, g != 0); what = "RotateEntity"; break; }
            case 5: { const float x = U(0.2f, 3), y = Chance(50) ? x : U(0.2f, 3), z = Chance(50) ? x : U(0.2f, 3); bbScaleEntity(n.b, x, y, z, g); sc.ScaleEntity(n.p, x, y, z, g != 0); what = "ScaleEntity"; break; }
            case 6: {
                const size_t j = (size_t)RI(0, (int)nodes.size() - 1);
                if (j == i) break;
                const float roll = Chance(50) ? 0.0f : U(-180, 180);
                bbPointEntity(n.b, nodes[j].b, roll);
                sc.PointEntity(n.p, nodes[j].p, roll);
                what = "PointEntity";
                break;
            }
            case 7: { // reparent: to another node that is not below this one, or to nothing
                const int j = RI(-1, (int)nodes.size() - 1);
                ::Entity *np = j < 0 ? nullptr : nodes[(size_t)j].b;
                if (np && IsAncestor(nodes, n.b, np)) break;
                const int global = RI(0, 1);
                if (global) {
                    bbEntityParent(n.b, np, 1);
                    sc.EntityParent(n.p, j < 0 ? scene::kNoEntity : nodes[(size_t)j].p, true);
                } else {
                    bbEntityParent(n.b, np, 0);
                    sc.EntityParent(n.p, j < 0 ? scene::kNoEntity : nodes[(size_t)j].p, false);
                }
                what = global ? "EntityParent global" : "EntityParent local";
                break;
            }
            default: { const float x = U(-3, 3), y = U(-3, 3), z = U(-3, 3); bbPositionEntity(n.b, x, y, z, 0); sc.PositionEntity(n.p, x, y, z, false); what = "PositionEntity local"; break; }
            }
            readAll(step, what);
        }
        for (Node &n : nodes) if (!n.b->getParent()) delete n.b; // children go with their parents
    }
    pos.Print(), ang.Print(), tf.Print();
    std::printf("INFO      not in the port, so not compared: TFormPoint, TFormVector, TFormNormal, DeltaYaw, DeltaPitch, EntityDistance, VectorYaw, VectorPitch, AlignToVector\n");
    return 0;
}
