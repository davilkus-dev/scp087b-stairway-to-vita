// The experiments: one encounter alone, a whole run, a newcomer who tries again.
#include "lab.h"
#include "ending.h"
#include "game/collision_types.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
using namespace game;
namespace lab {
bool Find(int act, int seed, Section &sec, int &floor) {
    core::blitz::Random r;
    static MapPlan p;
    r.Seed(seed);
    r.Rand(500, 2000);
    CreateMap(r, Section::Upper, p);
    std::vector<int> f;
    for (int i = 1; i <= 170; ++i)
        if (p.floorActions[i] == act && p.floorTimer[i] > 0)
            f.push_back(i);
    if (f.empty())
        return false;
    floor = f[seed % f.size()];
    sec = floor >= 140 ? Section::Second : floor >= 51 ? Section::Lower : Section::Upper;
    return true;
}
static bool Fall(host::Core &g) {
    float m = 99;
    auto &s = g.S();
    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
        auto &e = *s.enemies.Get(h);
        m = std::min(m, std::sqrt(std::pow(g.X(e.collider) - g.X(s.collider), 2.f) +
                                  std::pow(g.Y(e.collider) - g.Y(s.collider), 2.f) +
                                  std::pow(g.Z(e.collider) - g.Z(s.collider), 2.f)));
    }
    return m > 1.1f;
}
void Isolate(host::Core &g, int f) {
    auto &s = g.S();
    if (tune::G("neigh", 0) != 0)
        return;
    for (int i = std::max(0, f - 4); i <= std::min(209, f + 4); ++i)
        if (i != f && s.FloorActions(i) != ACT_NOTHING && s.FloorActions(i) != ACT_ELEVATOR_END) {
            s.FloorActions(i) = 0;
            s.FloorTimer(i) = 0;
        }
}
Trial Encounter(host::Core &g, nav::Graph &G, int act, int seed, const ai::Skill &sk, unsigned as) {
    Trial t;
    t.seed = seed;
    t.act = act;
    tune::hold = tune::cnt = tune::cnt2 = 0;
    Section sec;
    if (!Find(act, seed, sec, t.floor)) {
        t.res = -1;
        return t;
    }
    static const bool gen = getenv("GEN") != nullptr;
    if ((act == ACT_ENDING || act == ACT_ENDING_2) && !gen) {
        auto es = sk.omniscient ? ai::EndPerfect() : sk.mapKnown ? ai::EndExpert() : ai::EndAverage();
        if (!sk.mapKnown)
            es.rule = sk.knows > 0 ? 1 : 0;
        else if (tune::G("e1_lift", 1) > 1)
            es.rule = 1;
                /* with the faster lift there is no point in waiting on the ledge */ /* everybody knows the buttons
                                                                                        here; first-time: not what the
                                                                                        173 wants, average: that it must
                                                                                        be watched, the others the whole
                                                                                        solution */
        auto e = act == ACT_ENDING ? ai::PlayEnding1(g, seed, es, as) : ai::PlayEnding2(g, seed, es, as);
        t.res = e.won ? 0 : e.dead ? 1 : 2;
        t.ticks = e.ticks;
        t.death = e.dead ? e.ticks : -1;
        t.dx = e.x;
        t.dz = e.z;
        t.actAt = act;
        t.minD = e.minMental;
        t.what = e.why;
        return t;
    }
    g.Start(sec, seed);
    Isolate(g, t.floor);
    auto &s = g.S();
    s.GameStarted = true;
    GameInput idle;
    for (int k = 0; k < 152; ++k)
        g.Tick(idle);
    std::mt19937 r(as * 7919u + seed);
    s.Stamina = std::uniform_real_distribution<float>(60, 230)(r);
    t.stam = s.Stamina;
    const bool e1 = act == ACT_ENDING;
    g.Teleport(e1 ? 127 : t.floor - 1);
    g.Sc().RotateEntity(s.collider, 0, e1 ? 0 : (t.floor - 1) % 2 ? -90 : 90, 0);
    G.Reset();
    ai::Agent a(g, G, sk, as * 31u + seed);
    a.NewMap();
    for (int k = 0; k < 20; ++k)
        g.Tick(idle);
    g.audio.events.clear();
    long safe = 0, lastProg = 0;
    int top = s.PlayerFloor;
    bool close = false;
    int d0 = s.FloorTimer(t.floor);
    const long lim = act == ACT_ELEVATOR_START ? 9000 : (act == ACT_ENDING || act == ACT_ENDING_2) ? 14000 : 7200;
    for (long k = 0; k < lim; ++k) {
        g.Tick(a.Think());
        const float pn = a.nearest;
        t.ticks = k;
        if (t.trig < 0 && (s.PlayerFloor >= t.floor))
            t.trig = k;
        (void)d0;
        if (t.warn < 0 && a.firstWarn >= 0 && t.trig >= 0) {
            t.warn = a.firstWarn;
            t.what = a.warnWhat;
        }
        if (t.trig < 0 && a.firstWarn >= 0) {
            a.firstWarn = -1;
        }
        t.threat += a.threatNow;
        if (a.nearest < t.minD)
            t.minD = a.nearest;
        if (a.nearest < 1.35f) {
            if (!close) {
                close = true;
                ++t.close;
            }
        } else if (a.nearest > 2)
            close = false;
        if (s.KillTimer > 0) {
            t.res = 1;
            t.death = k;
            t.fell = Fall(g) && pn > 1.4f;
            t.actAt = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
            t.dx = g.X(s.collider);
            t.dz = g.Z(s.collider);
            return t;
        }
        if (s.PlayerFloor > top) {
            top = s.PlayerFloor;
            lastProg = k;
        }
        if (act == ACT_ENDING) {
            if (s.FloorTimer(127) >= 3500 || s.section == Section::Second)
                return t;
            continue;
        }
        if (act == ACT_ENDING_2) {
            if (s.FloorTimer(163) >= 1000)
                return t;
            continue;
        }
        if (s.PlayerFloor >= t.floor + 1) {
            if (++safe > 200)
                return t;
        }
    }
    (void)lastProg;
    t.res = 2;
    return t;
}
RunRes WholeRun(host::Core &g, nav::Graph &G, Section sec, int seed, const ai::Skill &sk, unsigned as, int stopFloor,
                const Mind *mind) {
    RunRes r;
    r.seed = seed;
    tune::hold = tune::cnt = tune::cnt2 = 0;
    g.Start(sec, seed);
    G.Reset();
    auto &s = g.S();
    ai::Agent a(g, G, sk, as * 31u + seed);
    a.NewMap();
    if (mind)
        a.Remember(mind->know, mind->rule);
    long lastProg = 0, calm = 0;
    int top = -1;
    bool close = false;
    for (long k = 0; k < 400000; ++k) {
        g.Tick(a.Think());
        const float pn = a.nearest;
        r.ticks = k;
        if (s.PlayerFloor > top) {
            top = s.PlayerFloor;
            lastProg = k;
            r.floor = top;
            const int ac = (top >= 0 && top <= 210) ? s.FloorActions(top) : 0;
            if (ac)
                r.met.push_back({top, ac});
            if (top >= stopFloor)
                return r;
        }
        const bool th = a.threatNow;
        r.threat += th;
        if (th) {
            bool dl = false;
            for (int ff = std::max(0, s.PlayerFloor - 1); ff <= std::min(209, s.PlayerFloor + 1); ++ff)
                dl |= ai::DeadlyAct(s.FloorActions(ff)) && s.FloorTimer(ff) != 0;
            r.ghost += !dl;
        }
        if (th) {
            calm = 0;
        } else {
            ++calm;
            r.longestCalm = std::max(r.longestCalm, calm);
        }
        if (a.nearest < 1.35f) {
            if (!close) {
                close = true;
                ++r.close;
            }
        } else if (a.nearest > 2)
            close = false;
        if (s.KillTimer > 0) {
            r.res = 1;
            r.act = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
            r.fell = Fall(g) && pn > 1.4f;
            return r;
        }
        if (k - lastProg > 14000) {
            r.res = 2;
            r.act = s.FloorActions(std::clamp(s.PlayerFloor, 0, 210));
            return r;
        }
    }
    r.res = 2;
    return r;
}
LearnRes Learn(host::Core &g, nav::Graph &G, Section sec, int seed, unsigned as, int stopFloor, int maxTries) {
    LearnRes L;
    std::mt19937 r(as * 131u + seed);
    auto U = [&]() { return std::uniform_real_distribution<float>(0, 1)(r); };
    Mind m;
    const ai::Skill nov = ai::Novice(), avg = ai::Average();
    m.rule = U() < nov.lore ? 1 : 0;
    for (int k = 0; k < maxTries;
         ++k) { // hands: first-time for five runs, then average; what is known comes from memory only
        ai::Skill sk = k < 5 ? nov : avg;
        for (int a = 1; a < kActCount; ++a)
            if (!m.know.count(a))
                m.know[a] = 0;
        auto x = WholeRun(g, G, sec, seed * 1000 + k, sk, as + k, stopFloor, &m);
        ++L.tries;
        L.floors.push_back(x.floor);
        if (x.res == 0) {
            L.done = true;
            L.killers.push_back(0);
            return L;
        }
        int killer = 0;
        for (auto &q : x.met)
            if (ai::DeadlyAct(q.second)) {
                const bool here = q.first >= x.floor - 1;
                if (here)
                    killer = q.second;
                else if (U() < 0.5f)
                    m.know[q.second] = 1;
            }
        if (ai::DeadlyAct(x.act))
            killer = x.act;
        L.killers.push_back(killer);
        if (killer) {
            if (U() < 0.7f)
                m.know[killer] = 1;
            if (killer == ACT_173 || killer == ACT_173_2)
                if (U() < 0.7f)
                    m.rule = 1;
        }
    }
    return L;
}
} // namespace lab
