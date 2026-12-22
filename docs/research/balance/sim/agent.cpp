// The simulated players: what they see and hear (Perceive, See), what they decide (Plan, Beam, Known), what they do
// with the sticks (Motor).
#include "agent.h"
#include "game/collision_types.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>
using namespace game;
namespace ai {
static float Wrap(float a) {
    while (a > 180)
        a -= 360;
    while (a < -180)
        a += 360;
    return a;
}
static float YawTo(float dx, float dz) {
    return std::atan2(-dx, dz) * 57.29578f;
}
// ---- the four players. Reaction times: 200-600 ms, more when surprised; look stick 0.55-1.0 of its travel.
Skill Novice() {
    Skill s;
    s.name = "first-time";
    s.depth = 1;
    s.width = 3;
    s.react = 30;
    s.reactSd = 8;
    s.surprise = 15;
    s.turn = 0.62f;
    s.aimNoise = 10;
    s.contrast = 0.22f;
    s.notice = 0.07f;
    s.hear = 4;
    s.mapKnown = false;
    s.knows = 0;
    s.sprint = 1;
    s.cand = 2;
    s.replan = 48;
    s.predErr = 0.6f;
    s.decide = 2.2f;
    s.freeze = 0.40f;
    s.curious = 0.55f;
    s.pause = 0.05f;
    s.lore = 0.35f;
    s.safety = 0.05f;
    return s;
}
Skill Average() {
    Skill s;
    s.name = "average";
    s.depth = 2;
    s.width = 5;
    s.react = 22;
    s.reactSd = 6;
    s.surprise = 10;
    s.turn = 0.78f;
    s.aimNoise = 7;
    s.contrast = 0.15f;
    s.notice = 0.14f;
    s.hear = 5;
    s.mapKnown = false;
    s.knows = 0.45f;
    s.sprint = 1;
    s.cand = 5;
    s.replan = 30;
    s.predErr = 0.35f;
    s.decide = 1.1f;
    s.freeze = 0.15f;
    s.curious = 0.20f;
    s.pause = 0.012f;
    s.lore = 0.75f;
    s.safety = 0.15f;
    return s;
}
Skill Expert() {
    Skill s;
    s.name = "experienced";
    s.depth = 3;
    s.width = 9;
    s.react = 14;
    s.reactSd = 4;
    s.surprise = 6;
    s.turn = 0.92f;
    s.aimNoise = 4;
    s.contrast = 0.10f;
    s.notice = 0.28f;
    s.hear = 6;
    s.mapKnown = true;
    s.knows = 0.95f;
    s.sprint = 2;
    s.cand = 10;
    s.replan = 18;
    s.predErr = 0.15f;
    s.decide = 0.4f;
    s.freeze = 0.02f;
    s.curious = 0.0f;
    s.pause = 0.002f;
    s.lore = 1.0f;
    s.safety = 0.25f;
    return s;
}
Skill Perfect() {
    Skill s;
    s.name = "near-perfect";
    s.depth = 4;
    s.width = 17;
    s.react = 1;
    s.reactSd = 0;
    s.surprise = 0;
    s.turn = 1.0f;
    s.aimNoise = 0;
    s.contrast = 0;
    s.notice = 1;
    s.hear = 50;
    s.mapKnown = true;
    s.knows = 1;
    s.sprint = 2;
    s.cand = 28;
    s.replan = 24;
    s.predErr = 0;
    s.decide = 0;
    s.freeze = 0;
    s.curious = 0;
    s.pause = 0;
    s.lore = 1;
    s.omniscient = true;
    s.safety = 0.05f;
    return s;
}
Skill ByName(const std::string &n) {
    return n == "novice" ? Novice() : n == "average" ? Average() : n == "expert" ? Expert() : Perfect();
}

Agent::Agent(host::Core &c, nav::Graph &g, const Skill &s, unsigned seed) : sk(s), c_(c), g_(g), rng_(seed) {}
long Agent::BeenKey(float x, float y, float z) {
    return ((long)std::lround(y / 2) * 1000003 + (long)std::lround(x / 0.9f)) * 4099 + (long)std::lround(z / 0.9f);
}
void Agent::NewMap() {
    been_.clear();
    seen_.clear();
    tracks.clear();
    path_.clear();
    pi_ = 0;
    node_ = -1;
    nextPlan_ = nextSee_ = 0;
    lastFloor_ = -99;
    tried_.clear();
    btn_ = -1;
    know_.clear();
    wander_ = -1;
    side_ = -1;
    freezeUntil_ = alarm_ = lookUntil_ = watchUntil_ = avoidUntil_ = -1;
    behindVoice_ = dontlook_ = false;
}
bool Agent::KnowsAct(int a) {
    auto it = know_.find(a);
    if (it != know_.end())
        return it->second;
    bool k = U() < sk.knows;
    know_[a] = k;
    return k;
}
float Agent::Dist(float x, float y, float z) {
    return std::sqrt((x - X) * (x - X) + (y - Y) * (y - Y) + (z - Z) * (z - Z));
}

static bool HarmlessAct(int a) {
    return a == ACT_FLASH || a == ACT_UNKNOWN || a == ACT_BLUR || a == ACT_BROKENROOM || a == ACT_CHARGE173 ||
           a == ACT_CORNER_TRAP || a == ACT_CELL_2 || a == ACT_CELL || a == ACT_SUDDEN_ATTACK;
}
bool DeadlyAct(int a) {
    switch (a) {
    case ACT_LIGHTS:
    case ACT_RUN:
    case ACT_RUN_2:
    case ACT_RUN_3:
    case ACT_RUN_4:
    case ACT_173:
    case ACT_173_2:
    case ACT_WAIT:
    case ACT_TRICK1:
    case ACT_TRICK2:
    case ACT_TRICK3:
    case ACT_BEHIND:
    case ACT_MENTAL_TRAP:
    case ACT_ATTENTION:
    case ACT_GORIGHT:
    case ACT_MAZE:
    case ACT_ELEVATOR:
    case ACT_BIGSTAIRSROOM:
    case ACT_HALLWAYTRAP:
    case ACT_ILLUSIONS:
    case ACT_ILLUSIONS_2:
    case ACT_TRANSITION:
    case ACT_ENDING:
    case ACT_ENDING_2:
        return true;
    default:
        return false;
    }
}
static bool FreezesWhenSeen(int a) {
    return a == ACT_173 || a == ACT_173_2 || a == ACT_ENDING;
}

void Agent::Perceive() {
    auto &s = c_.S();
    auto &sc = c_.Sc();
    auto cl = s.collider;
    X = c_.X(cl);
    Y = c_.Y(cl);
    Z = c_.Z(cl);
    yaw = sc.EntityYaw(cl);
    const auto *cam = sc.Camera(s.camera);
    const float amb = std::min(1.f, (float)(sc.Ambient() & 0xff) / 255.f / 0.31f);
    const auto &ct = sc.WorldTransform(s.camera);
    const int act = (s.PlayerFloor >= 0 && s.PlayerFloor <= 210) ? s.FloorActions(s.PlayerFloor) : 0;
    nearest = 99;
    threatNow = false;
    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
        Enemy &e = *s.enemies.Get(h);
        const float ex = c_.X(e.collider), ey = c_.Y(e.collider), ez = c_.Z(e.collider);
        const float d = Dist(ex, ey, ez);
        if (e.speed > 0.001f && d < nearest)
            nearest = d;
        if (e.speed > 0.001f && d < 4)
            threatNow = true;
        if (d > 14)
            continue;
        const bool fx8 = (c_.Fx(e.obj) & 8) != 0;
        const bool is173 = c_.Tex(e.obj) == c_.Tex(e.obj) && fx8;
        bool vis = false;
        float con = 0;
        const float dx = ex - ct.v.x, dy = ey - ct.v.y, dz = ez - ct.v.z;
        const float depth = dx * ct.m.k.x + dy * ct.m.k.y + dz * ct.m.k.z;
        if (depth > 0.05f && depth < cam->farRange) {
            con = fx8 ? 1.f : std::clamp((cam->fogFar - depth) / std::max(0.1f, cam->fogFar - cam->fogNear), 0.f, 1.f);
            con *= amb * (1 - std::min(0.6f, s.BlurTimer / 600.f));
            if (con > 0.03f && c_.W().EntityInView(e.obj, s.camera))
                vis = c_.W().EntityVisible(e.collider, s.camera);
            if (!vis)
                con = 0;
        }
        if (vis && con > 0.10f && firstWarn < 0) {
            firstWarn = t_;
            warnWhat = "seen";
        }
        Track *tr = nullptr;
        for (auto &k : tracks)
            if (k.h == h)
                tr = &k;
        bool noticed = sk.omniscient;
        if (!noticed && vis && con > sk.contrast) {
            const float side = std::fabs(dx * ct.m.i.x + dz * ct.m.i.z) / std::max(0.2f, depth);
            const float p = sk.notice * std::min(1.5f, con * 2.5f) * (side < 0.4f ? 1.5f : 0.7f) * (d < 1.8f ? 3 : 1);
            noticed = tr ? true : U() < p;
        }
        if (noticed) {
            if (!tr) {
                Track k;
                k.h = h;
                k.first = t_;
                const bool exp = KnowsAct(act);
                float r = sk.react * (exp ? 0.8f : 1.f) + sk.reactSd * N() + (d < 2.5f && !exp ? sk.surprise : 0);
                k.act = t_ + (long)std::max(sk.omniscient ? 0.f : 10.f, r);
                k.fx8 = fx8;
                k.is173 = is173;
                k.px = ex;
                k.pz = ez;
                k.pt = t_;
                k.v = sk.omniscient ? e.speed : 0.02f;
                tracks.push_back(k);
                tr = &tracks.back();
                nextPlan_ = std::min(nextPlan_, k.act);
                if (!sk.omniscient && !KnowsAct(act) && U() < sk.freeze)
                    freezeUntil_ = k.act + (long)(10 + 35 * U());
            }
            if (tr->heard) {
                tr->heard = false;
            }
            tr->x = ex;
            tr->y = ey;
            tr->z = ez;
            tr->yaw = sc.EntityYaw(e.collider);
            tr->seen = t_;
            tr->vis = t_;
            if (sk.omniscient)
                tr->v = e.speed;
            else if (t_ - tr->pt >= 20) {
                const float vv = std::hypot(ex - tr->px, ez - tr->pz) / (t_ - tr->pt);
                tr->v = 0.5f * tr->v + 0.5f * vv;
                tr->px = ex;
                tr->pz = ez;
                tr->pt = t_;
            }
        }
    }
    for (size_t i = 0; i < tracks.size();) {
        const bool dead = !s.enemies.Alive(tracks[i].h); // it is gone: a player notices only by looking, or forgets
        if ((dead && (sk.omniscient || t_ - tracks[i].seen > 60)) || t_ - tracks[i].seen > (sk.omniscient ? 0 : 420))
            tracks.erase(tracks.begin() + i);
        else
            ++i;
    }
    // --- hearing
    for (const auto &h : c_.audio.events) {
        const std::string &n = h.name;
        auto has = [&](const char *q) { return n.find(q) != std::string::npos; };
        const float d = h.positional ? Dist(h.x, h.y, h.z) : 0;
        if (has("sfx/horror/") || (has("monsters/") && !has("step")) || has("events/stone") || has("events/fireout") ||
            has("events/roar")) {
            if (firstWarn < 0 && (!h.positional || d < 8)) {
                firstWarn = t_;
                warnWhat = n.substr(n.rfind('/') + 1);
            }
            if (has("horror") || has("fireout")) {
                alarm_ = t_ + (long)std::max(8.f, sk.react + sk.reactSd * N());
                nextPlan_ = std::min(nextPlan_, alarm_);
                if (!sk.omniscient && !KnowsAct(act)) {
                    if (U() < sk.freeze)
                        freezeUntil_ = alarm_ + (long)(10 + 35 * U());
                    if (U() < sk.freeze * 0.9f) {
                        lookUntil_ = alarm_ + (long)(30 + 40 * U());
                        lookYaw_ = yaw + (U() < 0.5f ? -1 : 1) * (90 + 90 * U());
                    }
                }
            }
        }
        if (has("monsters/behind")) {
            behindVoice_ = true;
            if (!sk.omniscient && !KnowsAct(act) && U() < (sk.freeze * 1.6f)) {
                lookUntil_ = t_ + (long)(sk.react + 70 + 40 * U());
                lookYaw_ = yaw + 180;
            }
        }
        if (has("dontlook"))
            dontlook_ = true;
        if (has("stone") && btn_ >= 0) {
            tried_[btn_] += 3;
            btnBlock_ = t_ + 600;
            btn_ = -1;
            if (mode == "button")
                mode = "down";
            nextPlan_ = std::min(nextPlan_, t_ + (long)(sk.react + 6));
        }
        if (has("monsters/step") && h.positional && d < sk.hear && !sk.omniscient) {
            if (firstWarn < 0) {
                firstWarn = t_;
                warnWhat = "footsteps";
            }
            int hb = -1;
            float bd = 1.5f;
            for (int q = s.enemies.First(); q >= 0; q = s.enemies.Next(q)) {
                auto &e = *s.enemies.Get(q);
                float dd = std::hypot(c_.X(e.collider) - h.x, c_.Z(e.collider) - h.z);
                if (dd < bd) {
                    bd = dd;
                    hb = q;
                }
            }
            if (hb < 0)
                continue;
            Track *tr = nullptr;
            for (auto &k : tracks)
                if (k.h == hb)
                    tr = &k;
            const float er = 0.25f * d * (0.5f + sk.predErr);
            if (!tr) {
                if (U() > 0.35f + sk.notice * 2)
                    continue;
                Track k;
                k.h = hb;
                k.first = t_;
                k.act = t_ + (long)std::max(8.f, sk.react + sk.reactSd * N() + 4);
                k.heard = true;
                k.px = h.x;
                k.pz = h.z;
                k.pt = t_;
                tracks.push_back(k);
                tr = &tracks.back();
                nextPlan_ = std::min(nextPlan_, k.act);
            }
            if (t_ - tr->vis > 10 || !tr->vis) {
                tr->x = h.x + er * N();
                tr->y = h.y;
                tr->z = h.z + er * N();
            }
            tr->seen = t_;
        }
    }
    c_.audio.events.clear();
}
bool Agent::Blocked(int n) {
    if (boxes_.empty())
        return false;
    const float x = g_.X(n), z = g_.Z(n), y = g_.N(n).y;
    for (auto &b : boxes_)
        if (x > b.a[0] && x < b.b[0] && z > b.a[2] && z < b.b[2] && y > b.a[1] && y < b.b[1])
            return true;
    return false;
}
void Agent::See() {
    if ((int)seen_.size() < g_.Size() + 4000)
        seen_.resize(g_.Size() + 8000, 0);
    if (node_ < 0)
        return;
    auto &s = c_.S();
    const auto *cam = c_.Sc().Camera(s.camera);
    const float R = std::clamp(cam->fogNear + (cam->fogFar - cam->fogNear) * 0.8f, 1.0f, 7.f);
    const float fx = -std::sin(yaw / 57.29578f), fz = std::cos(yaw / 57.29578f);
    const float cx = c_.X(s.camera), cy = c_.Y(s.camera), cz = c_.Z(s.camera);
    std::queue<int> q;
    std::set<int> in;
    q.push(node_);
    in.insert(node_);
    seen_[node_] = 1;
    int cnt = 0;
    while (!q.empty() && cnt < 900) {
        int i = q.front();
        q.pop();
        ++cnt;
        g_.Expand(i);
        for (int d = 0; d < 8; d += 2) {
            int j = g_.N(i).e[d].to;
            if (j < 0 || in.count(j))
                continue;
            const float dx = g_.X(j) - cx, dz = g_.Z(j) - cz;
            const float r = std::hypot(dx, dz);
            if (r > R)
                continue;
            in.insert(j);
            if ((int)seen_.size() <= j)
                seen_.resize(j + 8000, 0);
            if (!seen_[j]) {
                if (r < 0.6f)
                    seen_[j] = 1;
                else if ((r < 1.1f || (dx * fx + dz * fz) / r > 0.58f) &&
                         c_.W().LinePick(cx, cy, cz, dx, g_.N(j).y - 0.25f - cy, dz) == scene::kNoEntity)
                    seen_[j] = 1;
            }
            q.push(j);
        }
    }
}
void Agent::Search(int from, float yGoal) {
    ++st_;
    touched_.clear();
    goalDown_ = goalFrontier_ = blockFront_ = -1;
    float bestF = 1e9;
    auto grow = [&](int n) {
        if ((int)dist_.size() <= n) {
            dist_.resize(n + 4000, 1e9f);
            prev_.resize(n + 4000, -1);
            stamp_.resize(n + 4000, 0);
        }
        if ((int)seen_.size() <= n)
            seen_.resize(n + 4000, 0);
    };
    grow(g_.Size());
    using P = std::pair<float, int>;
    std::priority_queue<P, std::vector<P>, std::greater<P>> q;
    dist_[from] = 0;
    prev_[from] = -1;
    stamp_[from] = st_;
    q.push({0, from});
    int pops = 0;
    float stopAt = 1e9;
    auto &s = c_.S();
    (void)s;
    while (!q.empty()) {
        auto [d, i] = q.top();
        q.pop();
        if (stamp_[i] == st_ && d > dist_[i] + 1e-4f)
            continue;
        if (d > stopAt || pops > 16000)
            break;
        ++pops;
        touched_.push_back(i);
        if (goalDown_ < 0 && g_.N(i).y < yGoal) {
            goalDown_ = i;
            stopAt = std::max(d, std::min(8.f, d + 3));
            if (tracks.empty())
                break;
        }
        const bool known = sk.mapKnown || seen_[i] || i == from;
        if (!known) {
            const float hx = g_.X(i) - X, hz = g_.Z(i) - Z, hl = std::max(0.1f, std::hypot(hx, hz));
            const float ch = (-std::sin(yaw / 57.29578f) * hx + std::cos(yaw / 57.29578f) * hz) / hl;
            const float f = 0.6f * d + 1.4f * (g_.N(i).y - Y) + 1.3f * (1 - ch) + (g_.Clear(i) < 0.5f ? 2.5f : 0) +
                            (sk.decide * 0.5f * std::fabs(N()));
            if (f < bestF) {
                bestF = f;
                goalFrontier_ = i;
            }
            continue;
        }
        g_.Expand(i);
        grow(g_.Size());
        for (int k = 0; k < 8; ++k) {
            int j = g_.N(i).e[k].to;
            if (j < 0)
                continue;
            if (g_.N(j).y > Y + 3.2f)
                continue;
            if (g_.N(i).e[k].drop > 1.3f)
                continue;
            if (Blocked(j) && !Blocked(from)) {
                if (blockFront_ < 0 || g_.N(i).y < g_.N(blockFront_).y - 0.3f)
                    blockFront_ = i;
                continue;
            }
            float w = (k & 1) ? 0.212f : 0.15f;
            if (stamp_[j] != st_ || dist_[j] > d + w * 0.99f) {
                const float cl = g_.Clear(j);
                w *= cl < 0.5f ? 1.7f : cl < 1.5f ? 1.08f : 1.f;
                if (t_ < avoidUntil_) {
                    const float r = std::hypot(g_.X(j) - avoidX_, g_.Z(j) - avoidZ_);
                    if (r < 2.75f)
                        w += (2.75f - r) * 0.8f;
                }
                if (stamp_[j] != st_ || d + w < dist_[j]) {
                    stamp_[j] = st_;
                    dist_[j] = d + w;
                    prev_[j] = i;
                    q.push({d + w, j});
                }
            }
        }
    }
}
std::vector<int> Agent::PathOf(int n) {
    std::vector<int> p;
    while (n >= 0) {
        p.push_back(n);
        n = prev_[n];
    }
    std::reverse(p.begin(), p.end());
    return p;
}
float Agent::Simulate(const std::vector<int> &path, bool run, float &minD, int &reached, bool, float &tail) {
    struct E {
        float x, y, z, v;
        bool stat;
    };
    std::vector<E> es;
    const int act = c_.S().FloorActions(std::clamp(c_.S().PlayerFloor, 0, 210));
    for (auto &k : tracks) {
        if (k.act > t_)
            continue;
        if (HarmlessAct(act) && KnowsAct(act))
            continue;
        es.push_back({k.x, k.y, k.z, std::max(k.v, k.heard ? 0.02f : k.v) * (1 + sk.predErr * 0.5f * N()), false});
    }
    const int H = 300, ST = 5;
    float x = X, y = Y, z = Z, st = c_.S().Stamina;
    bool tired = c_.S().StaminaTimer > 0;
    size_t i = 0;
    minD = 99;
    reached = 0;
    for (int t = 0; t < H; t += ST) {
        float v = 0.02f * 0.95f;
        if (tired)
            v = 0.014f;
        else if (run && st > 6) {
            v = 0.034f * 0.95f;
            st -= 0.65f * ST;
        } else
            st = std::min(230.f, st + 0.35f * ST);
        float m = v * ST;
        while (m > 0 && i < path.size()) {
            const float dx = g_.X(path[i]) - x, dz = g_.Z(path[i]) - z, l = std::hypot(dx, dz);
            if (l <= m) {
                x += dx;
                z += dz;
                y = g_.N(path[i]).y;
                m -= l;
                ++i;
            } else {
                x += dx / l * m;
                z += dz / l * m;
                m = 0;
            }
        }
        reached = (int)i;
        for (auto &e : es) {
            const float dx = x - e.x, dz = z - e.z, l = std::hypot(dx, dz);
            if (l > 0.01f) {
                float mx = dx / l * e.v * ST, mz = dz / l * e.v * ST;
                if (g_.Has(e.x + mx, y, e.z + mz, 1.3f) || l < 1.f) {
                    e.x += mx;
                    e.z += mz;
                } else if (g_.Has(e.x + mx, y, e.z, 1.3f))
                    e.x += mx;
                else if (g_.Has(e.x, y, e.z + mz, 1.3f))
                    e.z += mz;
            }
            const float dd = std::hypot(x - e.x, z - e.z);
            const float dy = std::fabs(e.y - y);
            if (dy > 1.6f)
                continue;
            minD = std::min(minD, dd);
            if (dd < 0.78f + sk.safety) {
                tail = 0;
                return (float)t;
            }
        }
        if (i >= path.size() && t >= 60 && t >= H / 2 && false)
            break;
    }
    tail = 0;
    for (auto &e : es)
        tail = std::max(tail, 0.f);
    return H;
}
void Agent::Plan() {
    auto &s = c_.S();
    nextPlan_ = t_ + (tracks.empty() ? 90 : sk.replan);
    node_ = g_.NodeAt(X, Y, Z);
    stay_ = false;
    boxes_.clear();
    for (int k = 0; k < s.objects.Size(); ++k) {
        auto e = s.objects[k].mesh;
        if (!c_.Ok(e) || c_.Sc().GetEntityType(e) != hit_map)
            continue;
        const auto &w = c_.Sc().WorldTransform(e);
        const float sx = w.m.i.length(), sy = w.m.j.length(), sz = w.m.k.length();
        if (sx < 0.15f && sy < 0.15f)
            continue;
        if (std::fabs(w.v.y - Y) > 6)
            continue;
        Box b;
        b.a[0] = w.v.x - sx - 0.19f;
        b.b[0] = w.v.x + sx + 0.19f;
        b.a[1] = w.v.y - sy - 0.7f;
        b.b[1] = w.v.y + sy + 0.66f;
        b.a[2] = w.v.z - sz - 0.19f;
        b.b[2] = w.v.z + sz + 0.19f;
        boxes_.push_back(b);
    }
    if (Blocked(node_) || (g_.Clear(node_) < 0.5f && [&] {
            for (int e = 0; e < 8; ++e) {
                const int j = g_.N(node_).e[e].to;
                if (j < 0)
                    continue;
                g_.Expand(j);
                if (g_.N(j).e[(e + 4) % 8].to == node_ && g_.Clear(j) >= 0.5f)
                    return false;
            }
            return true;
        }())) {
        int b = -1;
        float bd = 0.42f;
        for (int dx = -2; dx <= 2; ++dx)
            for (int dz = -2; dz <= 2; ++dz) {
                const int n = g_.NodeNear(X + dx * 0.15f, Y, Z + dz * 0.15f);
                if (n < 0 || n == node_ || std::fabs(g_.N(n).y - Y) > 0.35f || Blocked(n) ||
                    (!Blocked(node_) && (g_.Clear(n) < 0.5f || [&] {
                        for (int e = 0; e < 8; ++e)
                            if (g_.N(node_).e[e].to == n)
                                return false;
                        return true;
                    }())))
                    continue;
                const float d = std::hypot(g_.X(n) - X, g_.Z(n) - Z);
                if (d < bd) {
                    bd = d;
                    b = n;
                }
            }
        if (b >= 0)
            node_ = b;
    } // against a wall the nearest cell can be one without a way back
    {
        auto e = s.door;
        if (c_.Ok(e) && s.PlayerFloor < 2) {
            const auto &w = c_.Sc().WorldTransform(e);
            (void)w;
        }
    }
    if (s.PlayerFloor != lastFloor_) {
        lastFloor_ = s.PlayerFloor;
    }
    const int act = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
    const bool know = KnowsAct(act);
    yGoal_ = Y - 1.85f;
    // a 173 that stops while it is watched: whoever knows the rule keeps it in view and at a distance
    watchUntil_ = -1;
    for (auto &k : tracks)
        if (k.act <= t_ && k.is173 && FreezesWhenSeen(act) && (sk.omniscient || know || (k.vis && Rule()))) {
            watchX_ = k.x;
            watchZ_ = k.z;
            watchUntil_ = t_ + 400;
            avoidX_ = k.x;
            avoidZ_ = k.z;
            avoidUntil_ = t_ + sk.replan + 4;
        }
    if (know && act == ACT_MENTAL_TRAP && s.FloorTimer(s.PlayerFloor) == 2) {
        const bool ev = s.PlayerFloor % 2 == 0;
        avoidX_ = ev ? 0.5f : 7.3f;
        avoidZ_ = ev ? -10.f : 2.7f;
        avoidUntil_ = t_ + 5;
    } // it stands behind that corner: take it wide
    Search(node_, yGoal_);
    const bool up = s.PlayerFloor < 209 && s.FloorActions(s.PlayerFloor + 1) == ACT_TRANSITION &&
                    s.FloorTimer(s.PlayerFloor + 1) > 1;
    const int tf = up ? s.PlayerFloor + 1 : s.PlayerFloor; /* on the step of the altar the game counts one floor less */
    int altar = -1;
    if ((up ? KnowsAct(ACT_TRANSITION) : know && act == ACT_TRANSITION) && s.FloorTimer(tf) > 1 &&
        s.FloorTimer(tf) <= 400 && Y < -2 * tf + 1.2f) {
        float bd = 1.6f;
        for (int i : touched_) {
            if (std::fabs(g_.N(i).y - Y) > 0.6f || !(sk.mapKnown || seen_[i]))
                continue;
            const float d = std::hypot(g_.X(i) - 9.0f, g_.Z(i) + 12.9f);
            if (d < bd) {
                bd = d;
                altar = i;
            }
        }
        if (altar >= 0)
            goalDown_ = goalFrontier_ = -1;
    }
    if (know && act == ACT_ELEVATOR && s.FloorTimer(s.PlayerFloor) == 2 && goalDown_ < 0) {
        const bool ev = s.PlayerFloor % 2 == 0;
        float bd = 0.7f;
        int b = -1;
        for (int i : touched_) {
            if (std::fabs(g_.N(i).y - Y) > 0.3f)
                continue;
            const float d = std::hypot(g_.X(i) - (ev ? 4.5f : 3.5f), g_.Z(i) - (ev ? -8.9f : 1.9f));
            if (d < bd) {
                bd = d;
                b = i;
            }
        }
        if (b >= 0 && U() < 0.9f) {
            mode = "lift in";
            path_ = PathOf(b);
            pi_ = 0;
            run_ = false;
            nextPlan_ = t_ + 60;
            return;
        }
    }
    if (know && act == ACT_GORIGHT && s.FloorTimer(s.PlayerFloor) > 0 && s.FloorTimer(s.PlayerFloor) <= 2400 &&
        Y < -2 * s.PlayerFloor + 1.f) {
        avoidX_ = 6.4f;
        avoidZ_ = -11.5f;
        avoidUntil_ = t_ + 100;
        Search(node_, yGoal_);
        avoidUntil_ = -1;
        float bd = 0.8f;
        int b = -1;
        for (int i : touched_) {
            if (std::fabs(g_.N(i).y - Y) > 1.2f || !(sk.mapKnown || seen_[i]))
                continue;
            const float d = std::hypot(g_.X(i) - 8.62f, g_.Z(i) + 12.6f);
            if (d < bd) {
                bd = d;
                b = i;
            }
        }
        if (b >= 0) {
            mode = "hold";
            path_ = PathOf(b);
            pi_ = 0;
            run_ = false;
            nextPlan_ = t_ + 40;
            return;
        }
    }
    bool deadly = false;
    for (int ff = std::max(0, s.PlayerFloor - 1); ff <= std::min(209, s.PlayerFloor + 1); ++ff)
        deadly |= DeadlyAct(s.FloorActions(ff)) && s.FloorTimer(ff) != 0;
    if (s.PlayerFloor != dareFloor_) {
        dareFloor_ = s.PlayerFloor;
        dareT_ = t_;
    }
    if (s.PlayerFloor > topFloor_) {
        topFloor_ = s.PlayerFloor;
        topT_ = t_;
    }
    const long held = t_ - topT_;
    const bool dare = !deadly && (sk.knows > 0.9f || t_ - dareT_ > 2400);
    // a monster whose event is over or has not begun: nothing tests its distance, it cannot kill
    auto orphan = [&](int h) {
        for (int ff = std::max(0, s.PlayerFloor - 1); ff <= std::min(209, s.PlayerFloor + 1); ++ff) {
            const int a = s.FloorActions(ff), ft = s.FloorTimer(ff);
            if (!DeadlyAct(a) || ft < (a == ACT_BIGSTAIRSROOM ? 3 : 2))
                continue;
            if (h == s.CurrEnemy || h == s.EnemyRedmist || h == s.EnemyMental || h == s.EnemyClothwander ||
                h == s.EnemyClothwander2 || h == s.EnemyClothwander3 || h == s.EnemyClothwander4)
                return false;
        }
        return true;
    };
    const bool sure = sk.knows > 0.9f || held > 2700;
    std::vector<int> thr;
    for (size_t i = 0; i < tracks.size(); ++i) {
        auto &k = tracks[i];
        if (k.act > t_ || dare || (sure && orphan(k.h)))
            continue;
        if (HarmlessAct(act) && know)
            continue;
        if (know && act == ACT_ELEVATOR && s.FloorTimer(s.PlayerFloor) < 400)
            continue;
        if (know && act == ACT_WAIT && s.FloorTimer(s.PlayerFloor) < 66)
            continue;
        if (watchUntil_ > t_ && k.is173)
            continue;
        if (std::fabs(k.y - Y) > 2.2f)
            continue;
        if (Dist(k.x, k.y, k.z) > 9)
            continue;
        thr.push_back((int)i);
    }
    const bool alarmed = alarm_ >= 0 && t_ >= alarm_ && t_ - alarm_ < (sk.sprint == 0 ? 0 : 260);
    std::vector<Ghost> gh;
    int gone = 100000;
    Known(gh, gone);
    if (gone < 100000)
        gone += 8;
    for (auto &q : gh)
        if (q.v > 0)
            q.gone += 8;
    if (thr.empty() && gh.empty()) {
        mode = "down";
        int goal = goalDown_;
        if (altar >= 0) {
            const bool b = ButtonStep();
            if (!b) {
                path_ = PathOf(altar);
                pi_ = 0;
            }
            run_ = s.Stamina > 8;
            nextPlan_ = t_ + 40;
            return;
        }
        if (goal < 0)
            goal = goalFrontier_;
        else
            waitBlock_ = -1;
        // curiosity: a side place that is seen but not the way down
        if (!sk.mapKnown && sk.curious > 0 && side_ < 0 && t_ > sideUntil_ && goalFrontier_ >= 0 && goalDown_ >= 0 &&
            U() < sk.curious * 0.15f) {
            side_ = goalFrontier_;
            sideUntil_ = t_ + 240;
        }
        if (side_ >= 0 && (t_ > sideUntil_ || (node_ >= 0 && std::hypot(g_.X(side_) - X, g_.Z(side_) - Z) < 0.4f))) {
            side_ = -1;
            sideUntil_ = t_ + 900;
        }
        if (side_ >= 0 && side_ < (int)stamp_.size() && stamp_[side_] == st_)
            goal = side_;
        if (goalDown_ < 0 && (s.PlayerFloor == 91 || s.PlayerFloor == 92) && s.FloorActions(92) == ACT_ELEVATOR_START &&
            s.FloorTimer(92) > 0) {
            int bi = -1;
            float bd = 1e9;
            for (int i : touched_) {
                if (std::fabs(g_.N(i).y + 183.28f) > 0.4f)
                    continue;
                const float d = std::hypot(g_.X(i) - 5.4f, g_.Z(i) + 8.5f);
                if (d < bd) {
                    bd = d;
                    bi = i;
                }
            }
            if (bi >= 0 && bd < 1.5f) {
                mode = "lift";
                nextPlan_ = t_ + 60;
                path_ = PathOf(bi);
                pi_ = 0;
                run_ = false;
                return;
            }
        }
        {
            const int en = EscapeNode();
            if (en >= 0) {
                mode = "escape";
                path_ = PathOf(en);
                pi_ = 0;
                run_ = s.Stamina > 20;
                nextPlan_ = t_ + 60;
                return;
            }
        }
        if (goalDown_ < 0 && goalFrontier_ < 0) {
            if (trace) {
                int a = 0, b = 0;
                float zl = 99;
                for (int i : touched_) {
                    if (g_.Z(i) < -17.3f && std::fabs(g_.N(i).y - Y) < 0.5f) {
                        if (g_.X(i) > 0.9f)
                            ++a;
                        else
                            ++b;
                    }
                    zl = std::min(zl, g_.Z(i));
                }
                fprintf(stderr, "%ld nofront touched %zu far %d/%d zl %.2f boxes %zu\n", t_, touched_.size(), a, b, zl,
                        boxes_.size());
                for (auto &q : boxes_)
                    fprintf(stderr, "  box x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f\n", q.a[0], q.b[0], q.a[1], q.b[1],
                            q.a[2], q.b[2]);
            }
            if (ButtonStep()) {
                run_ = false;
                return;
            }
            int li = -1;
            float ly = Y - 0.45f;
            for (int i : touched_)
                if ((sk.mapKnown || seen_[i]) && g_.N(i).y < ly) {
                    auto it = been_.find(BeenKey(g_.X(i), g_.N(i).y, g_.Z(i)));
                    if (it != been_.end())
                        continue;
                    ly = g_.N(i).y;
                    li = i;
                }
            if (li >= 0) {
                goal = li;
                path_ = PathOf(goal);
                pi_ = 0;
                run_ = false;
                mode = "lower";
                nextPlan_ = t_ + 120;
                return;
            }
        }
        if (goalDown_ < 0) {
            if (ButtonStep()) {
                run_ = false;
                return;
            }
            if (goal < 0 && blockFront_ >= 0 && (waitBlock_ < 0 || t_ - waitBlock_ < 260)) {
                mode = "waitdoor";
                if (waitBlock_ < 0)
                    waitBlock_ = t_;
                goal = blockFront_;
                nextPlan_ = t_ + 40;
            } else if (goal < 0 && waitBlock_ >= 0 && t_ - waitBlock_ > 2200)
                waitBlock_ = -1;
            if (goal < 0) {
                mode = "wander";
                if (!touched_.empty()) {
                    if (wander_ < 0 || wander_ >= (int)stamp_.size() || stamp_[wander_] != st_ ||
                        std::hypot(g_.X(wander_) - X, g_.Z(wander_) - Z) < 0.4f) {
                        float bv = -1e9;
                        for (size_t r = 0; r < touched_.size(); r += 3) {
                            const int i = touched_[r];
                            if (!(sk.mapKnown || seen_[i]) || dist_[i] < 0.6f)
                                continue;
                            auto it = been_.find(BeenKey(g_.X(i), g_.N(i).y, g_.Z(i)));
                            const float age = it == been_.end() ? 40.f : std::min(25.f, (t_ - it->second) / 120.f);
                            const float v = age - dist_[i] * 0.6f - (std::fabs(g_.N(i).y - Y) > 0.9f ? 14.f : 0.f) -
                                            (g_.Clear(i) < 0.5f ? 2.f : 0.f) + sk.decide * 2 * N();
                            if (v > bv) {
                                bv = v;
                                wander_ = i;
                            }
                        }
                    }
                    goal = wander_;
                    nextPlan_ = t_ + 60;
                }
            }
        }
        if (goal >= 0) {
            path_ = PathOf(goal);
            pi_ = 0;
        } else
            path_.clear();
        if (trace)
            fprintf(stderr,
                    "%ld pos %.2f %.2f %.2f node %d(%.2f %.2f %.2f) goal %d(%.2f %.3f %.2f) down %d front %d bf %d "
                    "path %zu yGoal %.2f touched %zu mode %s seen %d\n",
                    t_, X, Y, Z, node_, g_.X(node_), g_.N(node_).y, g_.Z(node_), goal, goal >= 0 ? g_.X(goal) : 0,
                    goal >= 0 ? g_.N(goal).y : 0, goal >= 0 ? g_.Z(goal) : 0, goalDown_, goalFrontier_, blockFront_,
                    path_.size(), yGoal_, touched_.size(), mode.c_str(), goal >= 0 ? (int)seen_[goal] : -1);
        const float st = s.Stamina;
        if (alarmed || (know && act == ACT_WAIT && s.FloorTimer(s.PlayerFloor) >= 2))
            run_ = st > 10;
        else if (sk.sprint == 0)
            run_ = false;
        else if (sk.sprint == 1)
            run_ = run_ ? st > 70 && U() > 0.05f : (st > 200 && U() < 0.12f + 0.1f * (sk.knows > 0));
        else
            run_ = run_ ? st > 125 : st > 205;
        return;
    }
    if (trace)
        fprintf(stderr, "threat\n");
    mode = "threat";
    if (t_ - anchorT_ > 330) {
        if (std::hypot(X - anchorX_, Z - anchorZ_) < 2.2f)
            boldUntil_ = t_ + 260;
        anchorT_ = t_;
        anchorX_ = X;
        anchorZ_ = Z;
    }
    const bool bold = t_ < boldUntil_;
    if (bold)
        gh.erase(std::remove_if(gh.begin(), gh.end(), [](const Ghost &q) { return q.born > 0; }), gh.end());
    std::vector<Foe> fo;
    for (int i : thr) {
        auto &k = tracks[i];
        const bool roam = (act == ACT_ILLUSIONS || act == ACT_ILLUSIONS_2 || act == ACT_ENDING_2);
        if (bold && ((k.v < 0.002f && Dist(k.x, k.y, k.z) > 1.6f) || (roam && Dist(k.x, k.y, k.z) > 1.45f)))
            continue;
        Foe f;
        f.x = k.x;
        f.y = k.y;
        f.z = k.z;
        f.v = 0;
        f.gone = gone;
        {
            const Foe q{k.x, k.y,
                        k.z, std::max(k.v, k.heard && !sk.omniscient ? 0.02f : k.v) * (1 + sk.predErr * 0.5f * N()),
                        0,   gone};
            f = q;
        }
        if (k.is173 && k.v < 0.001f && !sk.omniscient)
            f.v = 0.02f;
        if (roam) {
            f.roam = true;
            f.dx = -std::sin(k.yaw / 57.29578f);
            f.dz = std::cos(k.yaw / 57.29578f);
            f.v = 0.0166f;
        }
        for (int ff = std::max(1, s.PlayerFloor - 1); ff <= std::min(209, s.PlayerFloor + 1); ++ff) {
            const int ra = s.FloorActions(ff);
            if ((ra == ACT_RUN || ra == ACT_RUN_2 || ra == ACT_RUN_3 || ra == ACT_RUN_4) && s.FloorTimer(ff) >= 100 &&
                KnowsAct(ra)) {
                f.act = ra;
                f.ev = ff % 2 == 0;
                f.ft0 = s.FloorTimer(ff);
                f.v = 0.035f;
            }
        }
        fo.push_back(f);
    }
    for (auto &q : gh)
        fo.push_back({q.x, q.y, q.z, q.v, q.born, q.gone, q.act, q.ev, q.ft0});
    objective_ = goalDown_ >= 0 ? -1 : EscapeNode();
    if (altar >= 0)
        objective_ = altar;
    if (goalDown_ < 0 && (objective_ < 0 || altar >= 0)) {
        if (ButtonStep()) {
            objective_ = btnNode_;
            float nf = 99;
            for (int i : thr)
                nf = std::min(nf, Dist(tracks[i].x, tracks[i].y, tracks[i].z));
            const auto &bw = c_.Sc().WorldTransform(btn_);
            if (Dist(bw.v.x, bw.v.y, bw.v.z) < 1.15f && nf > 1.7f) {
                run_ = false;
                nextPlan_ = t_ + 20;
                return;
            }
            mode = "threat";
        }
    }
    nextPlan_ = t_ + sk.replan;
    if (trace)
        fprintf(stderr, "%ld threat foes %zu gone %d\n", t_, fo.size(), gone);
    if (trace && goalDown_ >= 0) {
        auto pp = PathOf(goalDown_);
        fprintf(stderr, "goalDown (%.2f %.2f %.2f) dist %.1f path %zu\n", g_.X(goalDown_), g_.N(goalDown_).y,
                g_.Z(goalDown_), dist_[goalDown_], pp.size());
        for (size_t q = 0; q + 1 < pp.size(); ++q) {
            g_.Expand(pp[q + 1]);
            bool b = false;
            for (int e = 0; e < 8; ++e)
                if (g_.N(pp[q + 1]).e[e].to == pp[q])
                    b = true;
            if (!b)
                fprintf(stderr, "   one-way (%.2f %.2f %.2f)->(%.2f %.2f %.2f)\n", g_.X(pp[q]), g_.N(pp[q]).y,
                        g_.Z(pp[q]), g_.X(pp[q + 1]), g_.N(pp[q + 1]).y, g_.Z(pp[q + 1]));
        }
    }
    bold_ = bold;
    if (goalDown_ >= 0) {
        const float left = dist_[goalDown_];
        if (s.PlayerFloor != progFloor_ || left < progBest_ - 0.7f) {
            progFloor_ = s.PlayerFloor;
            progBest_ = left;
            progT_ = t_;
        } else if (t_ - progT_ > 540) {
            boldUntil_ = t_ + 300;
            progT_ = t_ - 120;
        }
    }
    bool ok = Beam(fo);
    if (ok && planVal_ < -400) {
        const float sf = sk.safety;
        sk.safety = 0.0f;
        ok = Beam(fo);
        sk.safety = sf;
        if (planVal_ < -400 && planVal_ < planStay_ + 30) {
            path_.clear();
            stay_ = true;
            run_ = false;
            nextPlan_ = t_ + 12;
        }
    }
    if (!ok) {
        path_.clear();
        stay_ = true;
    }
}
// the expected course of an event, for a player who knows it: where the thing appears, when, and when it is gone
void Agent::Known(std::vector<Ghost> &out, int &gone) {
    auto &s = c_.S();
    gone = 100000;
    for (int f = std::max(1, s.PlayerFloor - 1); f <= std::min(209, s.PlayerFloor + 1); ++f) {
        const int act = s.FloorActions(f), FT = s.FloorTimer(f);
        if (FT < 2 || !KnowsAct(act))
            continue;
        const bool ev = f % 2 == 0;
        const float SX = ev ? 7.5f : 0.5f, EX = ev ? 0.5f : 7.5f, FY = -1.f - (f - 1) * 2, FZ = ev ? -6.75f : -0.25f,
                    y = FY - 0.5f;
        auto g = [&](float x, float yy, float z, float v, int at, int end) {
            if (FT < at)
                out.push_back({x, yy, z, v, at - FT, end - FT, act, ev ? 1 : 0, FT});
            if (FT < end)
                gone = std::min(gone, end - FT);
        };
        const bool none = tracks.empty();
        auto here = [&](float x, float yy, float z, float v, int at, int end) {
            if (FT < at) {
                out.push_back({x, yy, z, v, at - FT, end - FT, act, ev ? 1 : 0, FT});
            } else if (FT < end && none) {
                const float dx = X - x, dz = Z - z, l = std::max(0.01f, std::hypot(dx, dz)),
                            m = std::min(l, v * (FT - at));
                out.push_back({x + dx / l * m, yy, z + dz / l * m, v, 0, end - FT, act, ev ? 1 : 0, FT});
            }
            if (FT < end)
                gone = std::min(gone, end - FT);
        };
        switch (act) {
        case ACT_RUN:
            g(EX, y, FZ, 0.035f, 100, 450);
            break;
        case ACT_RUN_2:
            g(ev ? SX - 0.2f : SX + 0.2f, y, FZ, 0.035f, 100, 450);
            break;
        case ACT_RUN_3:
            g(ev ? SX - 3.2f : SX + 3.2f, y, ev ? FZ - 2 : FZ + 2, 0.035f, 100, 450);
            break;
        case ACT_RUN_4:
            g(ev ? SX - 0.3f : SX + 0.3f, FY + 1.2f, ev ? FZ + 6 : FZ - 6, 0.035f, 100, 450);
            break;
        case ACT_LIGHTS:
            g(EX, y, FZ, 0.013f, 100, 500);
            break;
        case ACT_HALLWAYTRAP:
            if (f == s.PlayerFloor) {
                here(7.5f, y, -7.5f, 0.012f, 2, 200);
                here(0.5f, y, -7.5f, 0.012f, 2, 200);
            }
            break;
        case ACT_TRICK3:
            if (f == s.PlayerFloor && FT > 2)
                here(X > 0.5f ? 1.f : -0.7f, y, 2.f, 0.01f, 3, 200);
            break;
        case ACT_ELEVATOR:
            if (f == s.PlayerFloor && FT > 2) {
                if (FT < 400)
                    out.push_back({ev ? 5.0f : 3.0f, y, ev ? -7.8f : 0.8f, 0.f, std::max(0, 200 - FT), 400 - FT, act,
                                   ev ? 1 : 0, FT});
                if (FT < 400)
                    out.push_back(
                        {ev ? 4.5f : 3.5f, y, ev ? -7.6f : 0.85f, 0.01f, 400 - FT, 470 - FT, act, ev ? 1 : 0, FT});
                gone = std::min(gone, 470 - FT);
            }
            break;
        case ACT_TRAP:
            gone = std::min(gone, 1000 - FT);
            break;
        case ACT_BIGSTAIRSROOM:
            gone = std::min(gone, 500 - FT);
            break;
        default:
            break;
        }
    }
}
// distance of every place to place `to` (over the ways the player knows)
void Agent::Field(int k, int to, float far) {
    auto &d = fd_[k];
    auto &m = fst_[k];
    const int stamp = ++fs_[k];
    auto grow = [&]() {
        if ((int)d.size() < g_.Size() + 16) {
            d.resize(g_.Size() + 4000, 0);
            m.resize(g_.Size() + 4000, 0);
        }
    };
    grow();
    using P = std::pair<float, int>;
    std::priority_queue<P, std::vector<P>, std::greater<P>> q;
    d[to] = 0;
    m[to] = stamp;
    q.push({0, to});
    int pops = 0;
    while (!q.empty() && pops < (far > 20 ? 9000 : 3500)) {
        auto [c, i] = q.top();
        q.pop();
        if (c > d[i] + 1e-4f)
            continue;
        if (c > far)
            break;
        ++pops;
        if (!(sk.mapKnown || (i < (int)seen_.size() && seen_[i]) || i == to))
            continue;
        g_.Expand(i);
        grow();
        for (int e = 0; e < 8; ++e) {
            int j = g_.N(i).e[e].to;
            if (j < 0) {
                j = g_.NodeNear(g_.X(i) + nav::DX[e] * 0.15f, g_.N(i).y, g_.Z(i) + nav::DZ[e] * 0.15f);
                if (j < 0 || j == i)
                    continue;
            } /* walk j -> i: only where that way exists (some walls let one through one way only) */
            g_.Expand(j);
            grow();
            int back = g_.N(j).e[(e + 4) % 8].to;
            if (back != i || g_.N(j).e[(e + 4) % 8].drop > 1.3f)
                continue;
            if (Blocked(j))
                continue;
            float w = (e & 1) ? 0.212f : 0.15f;
            const float cl = g_.Clear(j);
            w *= cl < 0.5f ? 1.5f : 1.f;
            if (m[j] != stamp || c + w < d[j]) {
                d[j] = c + w;
                m[j] = stamp;
                q.push({c + w, j});
            }
        }
    }
}
bool Agent::Beam(const std::vector<Foe> &foes) {
    auto &s = c_.S();
    std::vector<int> W;
    int exitK = -1;
    if (goalDown_ >= 0) {
        exitK = 0;
        W.push_back(goalDown_);
    } else if (objective_ >= 0) {
        exitK = 0;
        W.push_back(objective_);
    } else if (goalFrontier_ >= 0) {
        exitK = 0;
        W.push_back(goalFrontier_);
    }
    int keep = -1;
    if (keepGoal_ >= 0 && keepGoal_ < (int)stamp_.size() && stamp_[keepGoal_] == st_ &&
        t_ - keepT_ < sk.replan * 2 + 4 && dist_[keepGoal_] > 0.5f) {
        keep = (int)W.size();
        W.push_back(keepGoal_);
    }
    std::vector<int> pool;
    for (int i : touched_)
        if (dist_[i] > 0.9f && dist_[i] < 11 && (sk.mapKnown || seen_[i]))
            pool.push_back(i); // spread places over the known surroundings
    std::vector<int> picked;
    while ((int)W.size() < sk.width && !pool.empty()) {
        int bi = -1;
        float bv = -1;
        const bool nearFoe = (W.size() % 2 == 1) && !foes.empty();
        for (int r = 0; r < 24; ++r) {
            int i = pool[(size_t)(U() * 0.999f * pool.size())];
            if (nearFoe && r < 20 && dist_[i] > 4.5f)
                continue;
            float m = std::min(3.f, dist_[i]);
            for (int w : W)
                m = std::min(m,
                             std::hypot(g_.X(w) - g_.X(i), g_.Z(w) - g_.Z(i)) + std::fabs(g_.N(w).y - g_.N(i).y) * 2);
            if (m > bv) {
                bv = m;
                bi = i;
            }
        }
        if (bi < 0)
            break;
        W.push_back(bi);
    }
    for (size_t k = 0; k < W.size(); ++k)
        Field((int)k, W[k], (int)k == exitK ? 55.f : 13.f);
    const int K = (int)W.size();
    static const int LG[4][4] = {{200, 200, 200, 200}, {130, 260, 260, 260}, {110, 200, 320, 320}, {70, 140, 260, 420}};
    const int fa = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
    bool r7 = false;
    for (int f = std::max(0, s.PlayerFloor - 1); f <= std::min(209, s.PlayerFloor + 1); ++f) {
        const int q = s.FloorActions(f);
        if (s.FloorTimer(f) > 1 && (q == ACT_ATTENTION || q == ACT_MENTAL_TRAP || q == ACT_WAIT || q == ACT_TRANSITION))
            r7 = true;
    }
    (void)fa;
    const float killR = (r7 && sk.mapKnown) ? 0.7f : 0.8f;
    const int ST = 5;
    auto step = [&](St &a, int kk, int dep) {
        const int LEG = LG[std::clamp(sk.depth - 1, 0, 3)][std::min(dep, 3)];
        const bool walk = kk > K;
        const int k = walk ? kk - K - 1 : kk; // k==K: stand still
        int n = a.node;
        float carry = 0;
        const int t1 = a.t + (k == K ? (dep >= 3 ? 60 : 45) : LEG);
        while (a.t < t1) {
            const bool run = (k != K) && !walk && !a.tired && a.st > 6 && a.f.size();
            float v = 0;
            if (k != K) {
                v = a.tired ? 0.014f : run ? 0.0325f : 0.019f;
                if (run)
                    a.st -= 0.65f * ST;
                else
                    a.st = std::min(230.f, a.st + 0.35f * ST);
                carry += v * ST;
                int guard = 0;
                while (carry > 0 && guard++ < 12) {
                    int bj = -1;
                    float bd = FieldAt(k, n);
                    if (bd < 0.2f)
                        break;
                    float w = 0;
                    for (int e = 0; e < 8; ++e) {
                        int j = g_.N(n).done ? g_.N(n).e[e].to : -1;
                        if (j < 0)
                            continue;
                        float dj = FieldAt(k, j);
                        if (dj < bd - 1e-4f) {
                            bd = dj;
                            bj = j;
                            w = (e & 1) ? 0.212f : 0.15f;
                        }
                    }
                    if (bj < 0 || w > carry + 1e-5f)
                        break;
                    n = bj;
                    carry -= w;
                }
            } else
                a.st = std::min(230.f, a.st + 0.35f * ST);
            if (k != K)
                a.moved = true;
            a.t += ST;
            const float x = a.moved ? g_.X(n) : X, z = a.moved ? g_.Z(n) : Z, y = a.moved ? g_.N(n).y : Y;
            for (auto &e : a.f) {
                if (a.t < e.born || a.t >= e.gone)
                    continue;
                float dx = x - e.x, dz = z - e.z, l = std::hypot(dx, dz);
                if (e.roam) {
                    const float mx = e.dx * e.v * ST, mz = e.dz * e.v * ST;
                    if (g_.Has(e.x + mx, e.y + 0.2f, e.z + mz, 0.75f)) {
                        e.x += mx;
                        e.z += mz;
                    } else
                        e.v = 0;
                    const float dy = y - e.y,
                                dd = std::sqrt((x - e.x) * (x - e.x) + (z - e.z) * (z - e.z) + dy * dy * 0.8f);
                    const float dq = dd - 0.0012f * a.t;
                    a.minD = std::min(a.minD, dq);
                    if (dq < killR + sk.safety) {
                        a.dead = true;
                        a.node = n;
                        return;
                    }
                    continue;
                }
                if (e.act && e.born > 0 && a.t - e.born <= ST && l < 2.05f)
                    e.act = 0;
                if (e.act && l < 1.4f && (e.act == ACT_RUN || e.act == ACT_RUN_4))
                    e.act = 0;
                if (e.act) {
                    const int ft = e.ft0 + a.t;
                    float yw = 999;
                    const int ev = e.ev;
                    switch (e.act) {
                    case ACT_RUN:
                        if (ft < 314 && l > 1.4f)
                            yw = ev ? -90 : 90;
                        break;
                    case ACT_RUN_4:
                        if (ft < 254 && l > 1.4f)
                            yw = ev ? 180 : 0;
                        break;
                    case ACT_RUN_2:
                        if (ft < 380)
                            yw = ev ? (ft < 240 ? 178 : ft < 330 ? 90 : 0) : (ft < 240 ? 0 : ft < 330 ? -90 : -180);
                        break;
                    case ACT_RUN_3:
                        if (ft < 300)
                            yw = ev ? (ft < 190 ? 180 : ft < 260 ? -90 : 0) : (ft < 190 ? 0 : ft < 260 ? 90 : -180);
                        break;
                    default:
                        break;
                    }
                    if (yw < 900) {
                        dx = -std::sin(yw / 57.29578f) * 5;
                        dz = std::cos(yw / 57.29578f) * 5;
                        l = 5;
                    }
                }
                if (l > 0.01f && e.v > 0) {
                    const float mx = dx / l * e.v * ST, mz = dz / l * e.v * ST;
                    if (l < 0.8f || g_.Has(e.x + mx, e.y, e.z + mz, 0.75f)) {
                        e.x += mx;
                        e.z += mz;
                    } else if (std::fabs(mx) > 0.005f && g_.Has(e.x + mx, e.y, e.z, 0.75f))
                        e.x += mx;
                    else if (std::fabs(mz) > 0.005f && g_.Has(e.x, e.y, e.z + mz, 0.75f))
                        e.z += mz;
                    int en = g_.NodeNear(e.x, e.y, e.z);
                    if (en >= 0)
                        e.y = g_.N(en).y - 0.22f;
                }
                const float dy = y - e.y,
                            dd = std::sqrt((x - e.x) * (x - e.x) + (z - e.z) * (z - e.z) + dy * dy * 0.8f);
                a.minD = std::min(a.minD, dd);
                if (dd < killR + sk.safety) {
                    a.dead = true;
                    a.node = n;
                    return;
                }
            }
            if (k != K && FieldAt(k, n) < 0.25f) {
                if (k == exitK && goalDown_ >= 0) {
                    a.exit = true;
                }
                break;
            }
        }
        a.node = n;
    };
    std::vector<St> beam;
    St s0;
    s0.node = node_;
    s0.st = s.Stamina;
    s0.tired = s.StaminaTimer > 0;
    s0.t = 0;
    s0.minD = 99;
    s0.dead = s0.exit = false;
    s0.first = -1;
    s0.f = foes;
    beam.push_back(s0);
    auto val = [&](const St &a) {
        float v = 0;
        if (a.dead)
            return -1000.f + a.t + 40 * std::min(a.minD, 2.f);
        const float ex = exitK >= 0 ? std::min(56.f, FieldAt(0, a.node)) : 7.f;
        v -= ex * (bold_ ? 5.f : 2.2f);
        if (a.exit)
            v += 45;
        v += 22 * std::min(a.minD - 0.8f, 1.0f);
        float nd = 9;
        for (auto &e : a.f)
            if (a.t >= e.born && a.t < e.gone)
                nd = std::min(nd, std::hypot(e.x - g_.X(a.node), e.z - g_.Z(a.node)));
        v += 2.0f * std::min(nd, 5.f);
        v += a.st * 0.012f;
        v -= a.t * 0.004f;
        return v;
    };
    if (trace) {
        St q = s0;
        for (int d = 0; d < 4; ++d) {
            step(q, 0, d);
            fprintf(stderr,
                    "   exit-run d%d t %d node (%.2f %.2f %.2f) left %.1f dead %d exit %d foe (%.2f %.2f) st %.0f\n", d,
                    q.t, g_.X(q.node), g_.N(q.node).y, g_.Z(q.node), FieldAt(0, q.node), q.dead, q.exit,
                    q.f.empty() ? 0 : q.f[0].x, q.f.empty() ? 0 : q.f[0].z, q.st);
            if (q.dead || q.exit)
                break;
        }
    }
    {
        St q = s0;
        static const int HZ[4] = {110, 190, 280, 340};
        const int hz = HZ[std::clamp(sk.depth - 1, 0, 3)];
        while (!q.dead && q.t < hz)
            step(q, K, 3);
        planStay_ = val(q);
    }
    St best = s0;
    float bv = -1e9;
    bool any = false;
    const int BW = sk.depth >= 4 ? 36 : sk.depth == 3 ? 12 : 6;
    for (int d = 0; d < sk.depth; ++d) {
        std::vector<std::pair<float, St>> nx;
        const int KK = sk.depth >= 3 ? 2 * K : K;
        for (auto &a : beam)
            for (int k = 0; k <= KK; ++k) {
                if (k == K && bold_ && d == 0)
                    continue;
                St b = a;
                step(b, k, d);
                if (b.first < 0)
                    b.first = k;
                if (d == sk.depth - 1) {
                    static const int HZ[4] = {110, 190, 280, 340};
                    const int hz = HZ[std::clamp(sk.depth - 1, 0, 3)];
                    while (!b.dead && !b.exit && b.t < hz)
                        step(b, K, 3);
                }
                float v = val(b) + ((keep >= 0 && (b.first == keep || b.first == keep + K + 1)) ? 5.f : 0.f) +
                          sk.decide * 7 * N();
                if (b.exit || d == sk.depth - 1 || b.dead) {
                    if (v > bv) {
                        bv = v;
                        best = b;
                        any = true;
                    }
                    if (b.exit || b.dead)
                        continue;
                }
                nx.push_back({v, b});
            }
        std::sort(nx.begin(), nx.end(), [](auto &p, auto &q) { return p.first > q.first; });
        if ((int)nx.size() > BW)
            nx.resize(BW);
        beam.clear();
        for (auto &p : nx)
            beam.push_back(p.second);
        if (beam.empty())
            break;
    }
    if (trace)
        fprintf(stderr,
                "  plan val %.1f t %d dead %d exit %d first %d/%d goal (%.1f %.1f %.1f) exitDist %.1f end (%.1f %.1f "
                "%.1f) minD %.2f foes %zu born %d gone %d\n",
                bv, best.t, best.dead, best.exit, best.first, K,
                best.first % (K + 1) < K ? g_.X(W[best.first % (K + 1)]) : 0,
                best.first % (K + 1) < K ? g_.N(W[best.first % (K + 1)]).y : 0,
                best.first % (K + 1) < K ? g_.Z(W[best.first % (K + 1)]) : 0, exitK >= 0 ? FieldAt(0, node_) : -1,
                g_.X(best.node), g_.N(best.node).y, g_.Z(best.node), best.minD, foes.size(),
                foes.empty() ? 0 : foes[0].born, foes.empty() ? 0 : foes[0].gone);
    if (!any)
        return false;
    planVal_ = bv;
    const bool walkFirst = best.first > K;
    if (walkFirst)
        best.first -= K + 1;
    if (best.first != K || walkFirst) {
        keepGoal_ = W[best.first];
        keepT_ = t_;
    }
    if (best.first == K && !walkFirst) {
        path_.clear();
        stay_ = true;
        run_ = false;
        return true;
    } // follow the first leg
    path_.clear();
    int n = node_;
    path_.push_back(n);
    for (int q = 0; q < 400; ++q) {
        int bj = -1;
        float bd = FieldAt(best.first, n);
        for (int e = 0; e < 8; ++e) {
            int j = g_.N(n).done ? g_.N(n).e[e].to : -1;
            if (j < 0)
                continue;
            float dj = FieldAt(best.first, j);
            if (dj < bd - 1e-4f) {
                bd = dj;
                bj = j;
            }
        }
        if (bj < 0)
            break;
        n = bj;
        path_.push_back(n);
    }
    pi_ = 0;
    stay_ = false;
    run_ = !walkFirst && s.Stamina > 5;
    return true;
}
int Agent::EscapeNode() {
    auto &s = c_.S();
    if (s.FloorTimer(163) != 300 || s.PlayerFloor < 163 || s.PlayerFloor > 167)
        return -1;
    int b = -1;
    float bd = 1.2f;
    for (int i : touched_) {
        if (!(sk.mapKnown || seen_[i]) || std::fabs(g_.N(i).y + 329.28f) > 0.6f)
            continue;
        const float d = std::hypot(g_.X(i), g_.Z(i) - 14.f);
        if (d < bd) {
            bd = d;
            b = i;
        }
    }
    return b;
}
bool Agent::ButtonStep() {
    auto &s = c_.S();
    const int act = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
    float bd = 1e9;
    int bk = -1;
    for (int k = 0; k < s.objects.Size(); ++k) {
        auto e = s.objects[k].mesh;
        if (!c_.Ok(e))
            continue;
        const auto &w = c_.Sc().WorldTransform(e);
        if (w.m.i.length() > 0.15f || std::fabs(w.v.y - Y) > 3)
            continue;
        const float d = Dist(w.v.x, w.v.y, w.v.z);
        if (d > 14)
            continue;
        if (s.FloorTimer(163) >= 3 && s.PlayerFloor >= 163 && KnowsAct(ACT_ENDING_2)) {
            if (s.FloorTimer(163) < 200 ? e != s.btn1 : e != s.btn2)
                continue;
        }
        auto it = tried_.find(e);
        if (it != tried_.end() && ((it->second >= 3 && t_ < btnBlock_) || (it->second >= 1 && goalFrontier_ >= 0)))
            continue;
        if (it == tried_.end()) {
            if (!sk.mapKnown) {
                const auto *cam = c_.Sc().Camera(s.camera);
                if (d > cam->fogFar * 0.85f || !c_.W().EntityInView(e, s.camera) || !c_.W().EntityVisible(e, s.camera))
                    continue;
            }
            tried_[e] = 0;
            it = tried_.find(e);
        }
        const float v = d + it->second * 30;
        if (v < bd) {
            bd = v;
            bk = e;
        }
    }
    (void)act;
    if (bk < 0)
        return false;
    const auto &w = c_.Sc().WorldTransform(bk);
    int bn = -1;
    float bb = 1e9;
    for (int i : touched_) {
        if (!(sk.mapKnown || seen_[i]))
            continue;
        const float dd = std::sqrt((g_.X(i) - w.v.x) * (g_.X(i) - w.v.x) + (g_.N(i).y - w.v.y) * (g_.N(i).y - w.v.y) +
                                   (g_.Z(i) - w.v.z) * (g_.Z(i) - w.v.z));
        const float wd = watchUntil_ > t_ ? std::hypot(g_.X(i) - watchX_, g_.Z(i) - watchZ_) : 9.f;
        const float v = (watchUntil_ > t_ ? std::max(0.f, dd - 1.35f) : std::max(0.f, dd - 0.45f)) * 10 +
                        dist_[i] * 0.05f + (wd < 2.35f ? (2.35f - wd) * 30 : 0.f);
        if (v < bb) {
            bb = v;
            bn = i;
        }
    }
    if (bn < 0)
        return false;
    const float dd = std::sqrt((g_.X(bn) - w.v.x) * (g_.X(bn) - w.v.x) + (g_.N(bn).y - w.v.y) * (g_.N(bn).y - w.v.y) +
                               (g_.Z(bn) - w.v.z) * (g_.Z(bn) - w.v.z));
    if (dd > 1.5f) {
        return false;
    }
    if (btn_ != bk) {
        btn_ = bk;
        btnSince_ = t_;
        pressAt_ = -1;
    }
    btnNode_ = bn;
    btnDist_ = dd;
    path_ = PathOf(bn);
    pi_ = 0;
    mode = "button";
    nextPlan_ = t_ + 60;
    return true;
}
game::GameInput Agent::Motor() {
    game::GameInput in;
    auto &s = c_.S();
    float tx = X, tz = Z;
    bool move = false, atBtn = false;
    float look = yaw, lookPitch = 0;
    while (pi_ < (int)path_.size() && std::hypot(g_.X(path_[pi_]) - X, g_.Z(path_[pi_]) - Z) < 0.22f)
        ++pi_;
    if (pi_ < (int)path_.size() && !stay_) {
        int a = std::min((int)path_.size() - 1, pi_ + 2);
        tx = g_.X(path_[a]);
        tz = g_.Z(path_[a]);
        move = std::hypot(tx - X, tz - Z) > 0.06f;
        int b = std::min((int)path_.size() - 1, pi_ + 7);
        const float lx = g_.X(path_[b]) - X, lz = g_.Z(path_[b]) - Z;
        if (std::hypot(lx, lz) > 0.25f)
            look = YawTo(lx, lz);
    }
    if (mode == "threat" && !move) {
        const Track *nk = nullptr;
        float nd = 2.6f;
        for (auto &k : tracks)
            if (k.act <= t_ && !k.is173 && std::fabs(k.y - Y) < 1.f) {
                const float d = std::hypot(k.x - X, k.z - Z);
                if (d < nd) {
                    nd = d;
                    nk = &k;
                }
            }
        if (nk) {
            const float d = std::max(0.05f, nd);
            tx = X + (X - nk->x) / d;
            tz = Z + (Z - nk->z) / d;
            move = true;
            look = YawTo(nk->x - X, nk->z - Z);
        }
    }
    if (mode == "lift" && pi_ >= (int)path_.size() && std::hypot(5.4f - X, -8.47f - Z) > 0.12f) {
        tx = 5.4f;
        tz = -8.47f;
        move = true;
    }
    if (mode == "button" && c_.Ok(btn_)) {
        const auto &w = c_.Sc().WorldTransform(btn_);
        const float d = Dist(w.v.x, w.v.y, w.v.z);
        const float hx = w.v.x - X, hz = w.v.z - Z, h = std::hypot(hx, hz);
        const bool both = watchUntil_ > t_;
        if (d < 1.5f && (!move || d < 1.15f)) {
            look = YawTo(hx, hz);
            const float lb = look;
            if (both) {
                const float lw = YawTo(watchX_ - X, watchZ_ - Z), df = Wrap(lw - lb);
                if (std::fabs(df) < 84)
                    look = lb + std::clamp(df * 0.5f, -40.f, 40.f);
            }
            lookPitch = std::atan2(c_.Y(s.camera) - w.v.y, std::max(0.1f, h)) * 57.29578f;
            if (d > 0.55f && (!move || (d < 1.15f && c_.W().EntityVisible(btn_, s.camera))) && !both) {
                tx = w.v.x;
                tz = w.v.z;
                move = h > 0.35f;
                atBtn = true;
            }
            if (std::fabs(Wrap(lb - yaw)) < (both ? 41 : 22) && std::fabs(lookPitch - s.user_camera_pitch) < 22) {
                if (pressAt_ < 0)
                    pressAt_ = t_ + (long)(sk.react * 0.5f);
                if (t_ >= pressAt_)
                    in.interact = true;
                if (move && !atBtn && t_ - btnSince_ < 240)
                    pressAt_ = std::max(pressAt_, t_ - 5);
                if (t_ > pressAt_ + 45) {
                    tried_[btn_]++;
                    btn_ = -1;
                    mode = "down";
                    nextPlan_ = t_;
                }
            }
        }
        if (t_ - btnSince_ > 900) {
            tried_[btn_]++;
            btn_ = -1;
            nextPlan_ = t_;
            mode = "down";
        }
    }
    if (watchUntil_ > t_ &&
        !(mode == "button" && c_.Ok(btn_) && !move && std::hypot(c_.X(btn_) - X, c_.Z(btn_) - Z) < 1.5f)) {
        look = YawTo(watchX_ - X, watchZ_ - Z);
    } else if (lookUntil_ > t_ && t_ > freezeUntil_ - 9999)
        look = lookYaw_;
    const bool frozen = freezeUntil_ > t_;
    if (frozen) {
        move = false;
        for (auto &k : tracks)
            if (k.act <= t_ && k.seen > t_ - 60)
                look = YawTo(k.x - X, k.z - Z);
    }
    if (lookUntil_ > t_ && !watchUntil_)
        move = false;
    if (lookUntil_ > t_ && sk.freeze > 0.1f)
        move = false;
    if (unstick_ > 0) {
        --unstick_;
        in.left = usx_ < 0;
        in.right = usx_ > 0;
        in.back = (usx_ == 0);
        move = false;
    }
    if (t_ >= nextAim_) {
        aimErr_ = sk.aimNoise * N();
        aimErrP_ = 0.4f * sk.aimNoise * N();
        nextAim_ = t_ + 20 + (long)(20 * U());
    }
    const float mxr = 3.6f * sk.turn * sk.turn;
    float r = std::clamp(Wrap(look + aimErr_ - yaw) * 0.16f, -mxr, mxr);
    in.lookX = (r > 0 ? -1 : 1) * std::sqrt(std::fabs(r) / 3.6f);
    float pr = std::clamp((lookPitch + aimErrP_ - s.user_camera_pitch) * 0.12f, -mxr, mxr);
    in.lookY = (pr > 0 ? 1 : -1) * std::sqrt(std::fabs(pr) / 3.6f);
    if (move) {
        const float dx = tx - X, dz = tz - Z, l = std::hypot(dx, dz);
        const float a = yaw / 57.29578f;
        const float fx = -std::sin(a), fz = std::cos(a), rx = std::cos(a), rz = std::sin(a);
        int bf = 0, br = 0;
        const bool canRun = run_ && s.StaminaTimer == 0 && s.Stamina > 2;
        struct C {
            float sc;
            int f, q;
            float vx, vz;
        };
        C cs[8];
        int nc = 0;
        for (int f = -1; f <= 1; ++f)
            for (int q = -1; q <= 1; ++q) {
                if (!f && !q)
                    continue;
                const bool sprintOk = ((((f < 0) ^ (f > 0)) | (q < 0)) ^ (q > 0));
                const float m = (canRun && sprintOk) ? 1.7f : 1.f;
                const float v1 = f > 0 ? 0.02f : f < 0 ? -0.016f : 0, v2 = q * 0.012f;
                const float vx = (fx * v1 + rx * v2) * m, vz = (fz * v1 + rz * v2) * m;
                const float al = (vx * dx + vz * dz) / l, cr = std::fabs(vx * dz - vz * dx) / l;
                cs[nc++] = {al - 0.8f * cr, f, q, vx, vz};
            }
        std::sort(cs, cs + nc, [](const C &a, const C &b) { return a.sc > b.sc; });
        for (int k = 0; k < nc; ++k) {
            if (cs[k].sc < -0.012f)
                break;
            const float px = X + cs[k].vx * 9, pz = Z + cs[k].vz * 9;
            const bool fatal = c_.W().LinePick(px, Y, pz, 0, -2.05f, 0) == scene::kNoEntity &&
                               c_.W().LinePick(X, Y, Z, px - X, 0, pz - Z) == scene::kNoEntity;
            if (fatal && U() < edgeCare_)
                continue;
            bf = cs[k].f;
            br = cs[k].q;
            break;
        }
        in.forward = bf > 0;
        in.back = bf < 0;
        in.left = br < 0;
        in.right = br > 0;
        in.sprint = canRun;
    }
    if ((move && !atBtn && !(mode == "threat" && stay_)) || unstick_ > 0) {
        if (t_ - lt_ >= 50) {
            if (std::hypot(X - lx_, Z - lz_) < 0.12f && lt_ > 0) {
                ++stuck;
                unstick_ = 14;
                usx_ = (int)(U() * 3) - 1;
                nextPlan_ = t_ + 15;
            }
            lt_ = t_;
            lx_ = X;
            lz_ = Z;
        }
    } else {
        lt_ = t_;
        lx_ = X;
        lz_ = Z;
    }
    return in;
}
static const char *IS(const game::GameInput &i) {
    static char b[8];
    int n = 0;
    if (i.forward)
        b[n++] = 'W';
    if (i.back)
        b[n++] = 'S';
    if (i.left)
        b[n++] = 'A';
    if (i.right)
        b[n++] = 'D';
    if (i.sprint)
        b[n++] = '!';
    b[n] = 0;
    return b;
}
game::GameInput Agent::Think() {
    ++t_;
    Perceive();
    if (t_ % 20 == 0)
        been_[BeenKey(X, Y, Z)] = t_;
    auto &s = c_.S();
    if (s.KillTimer > 0 || !s.CanMove || s.EndingSceneMod) {
        return {};
    }
    if (t_ >= nextSee_ && !sk.mapKnown) {
        node_ = g_.NodeAt(X, Y, Z);
        See();
        nextSee_ = t_ + 12;
    }
    if (!sk.omniscient && sk.pause > 0 && tracks.empty() && t_ > lookUntil_ + 240 && U() < sk.pause / 60.f * 4) {
        lookUntil_ = t_ + (long)(30 + 50 * U());
        lookYaw_ = yaw + (U() < 0.5f ? -1 : 1) * (50 + 110 * U());
    }
    const bool done = pi_ >= (int)path_.size() - 1 && !stay_ && mode != "button";
    if (t_ >= nextPlan_ || (done && t_ > nextPlan_ - 75 && tracks.empty()) || s.PlayerFloor != lastFloor_)
        Plan();
    if (run_ && s.Stamina < (sk.sprint == 2 ? 6 : 3))
        run_ = false;
    auto in = Motor();
    if (trace)
        fprintf(stderr, "  %ld %.3f %.3f %.3f yaw %.0f pi %d/%zu next %.2f %.2f %s\n", t_, X, Y, Z, yaw, pi_,
                path_.size(), pi_ < (int)path_.size() ? g_.X(path_[pi_]) : 0,
                pi_ < (int)path_.size() ? g_.Z(path_[pi_]) : 0, IS(in));
    return in;
}
} // namespace ai
