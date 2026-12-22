// Scripted players for the two endings: they know the buttons and their order; hands and knowledge of the 173 differ.
#include "ending.h"
#include "game/collision_types.h"
#include <algorithm>
#include <cmath>
#include <map>
using namespace game;
namespace ai {
EndSkill EndPerfect() {
    return {"near-perfect", 47, 0, 1.0f, 2, true, 1.7f};
}
EndSkill EndExpert() {
    return {"experienced", 36, 4, 0.92f, 15, true, 2.4f};
}
EndSkill EndAverage() {
    return {"average", 28, 7, 0.78f, 24, true, 2.6f};
}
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
struct P2 {
    float x, z;
};
EndRes PlayEnding1(host::Core &g, int seed, const EndSkill &sk, unsigned as, bool trace, float) {
    EndRes r;
    std::mt19937 rng(as * 977u + seed);
    auto N = [&]() { return std::normal_distribution<float>(0, 1)(rng); };
    g.Start(Section::Lower, seed);
    auto &s = g.S();
    GameInput idle;
    for (int k = 0; k < 152; ++k)
        g.Tick(idle);
    g.Teleport(127);
    g.Sc().RotateEntity(s.collider, 0, 0, 0);
    for (int k = 0; k < 20; ++k)
        g.Tick(idle);
    const int F = 127;
    std::vector<P2> wp;
    size_t wi = 0;
    int phase = -1;
    float aim = 0;
    long nextAim = 0;
    long pressFrom = -1;
    bool kiting = false;
    P2 kite{0, 0};
    float lastOff = 0;
    for (long t = 0; t < 16000; ++t) {
        auto cl = s.collider;
        const float X = g.X(cl), Y = g.Y(cl), Z = g.Z(cl), yaw = g.Sc().EntityYaw(cl);
        const int FT = s.FloorTimer(F);
        r.ft = FT;
        r.ticks = t;
        Enemy *red = s.enemies.Get(s.EnemyRedmist), *men = s.enemies.Get(s.EnemyMental);
        if (FT < 202) {
            red = men = nullptr;
        }
        if (s.KillTimer > 0 && !r.dead) {
            r.dead = true;
            r.x = X;
            r.z = Z;
            float dr = red ? std::hypot(g.X(red->collider) - X, g.Z(red->collider) - Z) : 99,
                  dm = men ? std::hypot(g.X(men->collider) - X, g.Z(men->collider) - Z) : 99;
            r.killer = dr < dm ? 1 : 2;
            if (std::min(dr, dm) > 1.2f)
                r.killer = 3;
            return r;
        }
        if (s.section == Section::Second) {
            r.won = true;
            return r;
        }
        if (FT >= 299 && r.t[10] == 0)
            r.t[10] = t;
        if (red && red->speed > 0.05f && r.trigTick < 0 && FT < 3500) {
            r.trigTick = t;
            r.trigFt = FT;
            r.why = std::hypot(g.X(red->collider) - X, g.Z(red->collider) - Z) < 3.05f ? "near" : "unseen";
        }
        if (men)
            r.minMental = std::min(r.minMental, std::hypot(g.X(men->collider) - X, g.Z(men->collider) - Z));
        // --- the plan
        int ph;
        if (FT < 202)
            ph = 0;
        else if (FT <= 300)
            ph = 1;
        else if (FT <= 400)
            ph = 2;
        else if (FT <= 500)
            ph = 3;
        else if (FT < 3500) {
            ph = (X > 7.0f && (Z > 15.0f || Y > -253.6f)) ? 5 : 4;
            if (ph == 5 && Y > -253.2f && FT >= 2900)
                ph = 6;
        } else
            ph = 7;
        if (FT > 500 && FT < 600)
            ph = 4;
        if (FT >= 300 && FT < 3500 && Y > -253.35f && X > 6.9f && (FT < 600 || FT >= 2800))
            ph = 6;
        if (ph != phase) {
            if (ph < 12 && r.t[ph] == 0)
                r.t[ph] = t;
            phase = ph;
            wi = 0;
            pressFrom = -1;
            switch (ph) {
            case 0:
                wp = {{0.5f, 2.6f}, {4.f, 6.f}, {8.f, 7.5f}, {11.3f, 7.5f}};
                break;
            case 1:
                wp = {{10.4f, 7.5f}, {8.25f, 7.5f}, {7.f, 6.6f},    {4.5f, 5.9f},  {0.5f, 5.8f},
                      {-3.f, 5.1f},  {-5.1f, 4.6f}, {-5.35f, 6.9f}, {-5.45f, 9.9f}};
                break;
            case 2:
                wp = {{-5.45f, 10.7f}, {-5.4f, 11.9f}, {-4.2f, 12.3f}, {-3.62f, 12.6f}};
                break;
            case 3:
                wp = {{-4.1f, 11.5f}, {-4.1f, 8.f},  {-4.1f, 5.3f},  {-5.1f, 4.6f},  {-5.4f, 7.f},
                      {-5.5f, 10.8f}, {-5.6f, 12.f}, {-5.6f, 13.4f}, {-5.55f, 15.1f}};
                break;
            case 4:
                wp = {{-5.3f, 15.4f}, {-3.3f, 15.4f}, {0.f, 15.3f}, {6.45f, 15.35f}};
                break;
            case 5:
                wp = {{7.5f, 15.5f}};
                break;
            case 6:
                wp = {{7.5f, 14.f}, {7.5f, 2.75f}};
                break;
            default:
                wp.clear();
            }
        }
        const float GO = (float)tune::G("go", 1800 - 470 * tune::Column().liftDownSteps);
        if (ph == 4) {
            if (sk.rule >= 2 && FT < GO && Y > -254.6f && X < -3.f) {
                wp = {{-5.5f, 13.7f}};
                wi = 0;
            } else if (FT < 1870 || Y > -253.9f) {
                if (wp.size() == 1) {
                    wp = {{-5.3f, 15.4f}, {-3.3f, 15.4f}, {0.f, 15.3f}, {6.45f, 15.35f}};
                    wi = 0;
                }
            } else if (wp.size() != 11) {
                wp = {{0.f, 15.2f}, {-3.4f, 14.1f}, {-4.1f, 11.5f}, {-4.1f, 8.f},   {-4.1f, 5.3f},  {-5.1f, 4.6f},
                      {-5.4f, 7.f}, {-5.5f, 10.8f}, {-5.6f, 12.f},  {-5.6f, 13.4f}, {-5.55f, 15.1f}};
                wi = 0;
            }
        }
        while (wi + 1 < wp.size() && std::hypot(wp[wi].x - X, wp[wi].z - Z) < 0.25f)
            ++wi;
        float tx = X, tz = Z;
        bool move = false;
        if (wi < wp.size()) {
            tx = wp[wi].x;
            tz = wp[wi].z;
            move = std::hypot(tx - X, tz - Z) > 0.09f;
        }
        if (ph == 4 && wp.size() == 4 && wi + 1 == wp.size() && g.Ok(s.platform2)) {
            const float top = g.Y(s.platform2) + 2.2f;
            if (top < -255.83f + 0.1f && (FT < 1800 || true)) {
                tx = 7.5f;
                tz = 15.5f;
                move = true;
            }
        }
        scene::EntityId btn = scene::kNoEntity;
        if (ph == 0)
            btn = s.btn1;
        else if (ph == 1 && FT == 300)
            btn = s.btn2;
        else if (ph == 2 && FT == 400)
            btn = s.btn3;
        else if (ph == 3 && FT == 500)
            btn = s.btn4;
        else if (ph == 6)
            btn = s.btn5;
        const float bd3 =
            btn != scene::kNoEntity
                ? std::sqrt(std::pow(g.X(btn) - X, 2.f) + std::pow(g.Y(btn) - Y, 2.f) + std::pow(g.Z(btn) - Z, 2.f))
                : 99;
        const bool atEnd = wi + 1 >= wp.size() && (bd3 < 0.93f || std::hypot(tx - X, tz - Z) < 0.09f);
        // the mental: keep out of its reach
        if (men && ph >= 1 && ph <= 4 && Y < -255.1f) {
            const float mx = g.X(men->collider), mz = g.Z(men->collider);
            const float d = std::hypot(mx - X, mz - Z);
            if (kiting ? d < sk.keep + 1.4f : d < sk.keep) {
                static const P2 K[] = {{6.3f, 15.3f}, {6.3f, 11.f}, {6.3f, 6.f},   {3.f, 5.5f},
                                       {-2.f, 5.3f},  {-4.f, 8.f},  {-4.f, 11.5f}, {0.f, 15.2f},
                                       {3.5f, 15.2f}, {6.f, 3.f},   {-5.f, 3.f},   {1.f, 3.f}};
                float bv = -1e9;
                for (auto &k : K) {
                    if (std::hypot(k.x - 0.5f, k.z - 9.5f) < 3.4f)
                        continue;
                    const float lx = k.x - X, lz = k.z - Z, l = std::hypot(lx, lz);
                    if (l < 1.2f || l > 7)
                        continue;
                    float md = 99, rd = 99;
                    for (float q = 0.1f; q <= 1; q += 0.1f) {
                        md = std::min(md, std::hypot(X + lx * q - mx, Z + lz * q - mz) + q * l * 0.0f);
                        rd = std::min(rd, std::hypot(X + lx * q - 0.5f, Z + lz * q - 9.5f));
                    }
                    if (rd < 3.2f)
                        continue;
                    const float v =
                        std::min(md, d) * 3 + std::hypot(k.x - mx, k.z - mz) - (std::hypot(k.x - tx, k.z - tz)) * 0.4f;
                    if (v > bv) {
                        bv = v;
                        kite = k;
                    }
                }
                kiting = true;
                tx = kite.x;
                tz = kite.z;
                move = true;
            } else if (kiting) {
                kiting = false;
                if (ph != 4) {
                    size_t b = 0;
                    float bd = 1e9;
                    for (size_t i = 0; i < wp.size(); ++i) {
                        float dd = std::hypot(wp[i].x - X, wp[i].z - Z);
                        if (dd < bd) {
                            bd = dd;
                            b = i;
                        }
                    }
                    wi = std::min(b, wi + 0);
                    if (b < wi)
                        wi = b;
                }
            }
        }
        // --- where to look
        if (t >= nextAim) {
            aim = sk.noise * N();
            nextAim = t + 20 + (rng() % 25);
        }
        const bool low = Y < -254.95f;
        const bool guard = sk.rule >= 1 && red && FT >= 260 && FT < 3500 &&
                           (FT < 300 || (low && X < 8.6f) || (ph == 2 && Z > 10.2f) || (ph == 4));
        GameInput in;
        float look = move ? YawTo(tx - X, tz - Z) : yaw, pitch = 0;
        const float dx = tx - X, dz = tz - Z, l = std::max(0.01f, std::hypot(dx, dz));
        const bool canRun = sk.run && s.StaminaTimer == 0 && s.Stamina > 6;
        float bestV = -1e9;
        int bf = 0, bq = 0;
        auto best = [&](float yw, int &of, int &oq) {
            const float a = yw / 57.29578f, fx = -std::sin(a), fz = std::cos(a), rx = std::cos(a), rz = std::sin(a);
            float bs = -1e9;
            for (int f = -1; f <= 1; ++f)
                for (int q = -1; q <= 1; ++q) {
                    if (!f && !q)
                        continue;
                    const bool so = ((((f < 0) ^ (f > 0)) | (q < 0)) ^ (q > 0));
                    const float m = (canRun && so) ? 1.7f : 1.f;
                    const float v1 = f > 0 ? 0.02f : f < 0 ? -0.016f : 0, v2 = q * 0.012f;
                    const float vx = (fx * v1 + rx * v2) * m, vz = (fz * v1 + rz * v2) * m;
                    const float sc = (vx * dx + vz * dz) / l - 1.2f * std::fabs(vx * dz - vz * dx) / l;
                    if (sc > bs) {
                        bs = sc;
                        of = f;
                        oq = q;
                    }
                }
            return bs;
        };
        float d173 = 0;
        if (red)
            d173 = YawTo(g.X(red->collider) - X, g.Z(red->collider) - Z);
        if (btn != scene::kNoEntity && atEnd && !kiting) {
            const float bx = g.X(btn), by = g.Y(btn), bz = g.Z(btn);
            look = YawTo(bx - X, bz - Z);
            pitch = std::atan2(g.Y(s.camera) - by, std::max(0.1f, std::hypot(bx - X, bz - Z))) * 57.29578f;
            if (guard)
                look = d173 + std::clamp(Wrap(look - d173), -sk.cone, sk.cone);
            if (g.W().EntityInView(btn, s.camera)) {
                if (pressFrom < 0)
                    pressFrom = t + (long)(sk.react * 0.6f);
                if (t >= pressFrom)
                    in.interact = true;
            }
            move = false;
        } else if (guard) {
            float bo = lastOff;
            for (float o = -sk.cone; o <= sk.cone + 0.1f; o += 4) {
                int f, q;
                float v = (move ? best(d173 + o, f, q) : 0) - 0.00006f * std::fabs(Wrap(d173 + o - yaw)) -
                          0.00005f * std::fabs(o);
                if (v > bestV) {
                    bestV = v;
                    bo = o;
                }
            }
            lastOff = bo;
            look = d173 + bo;
        }
        const float mr = 3.6f * sk.turn * sk.turn;
        float rr = std::clamp(Wrap(look + aim - yaw) * 0.18f, -mr, mr);
        in.lookX = (rr > 0 ? -1 : 1) * std::sqrt(std::fabs(rr) / 3.6f);
        float pr = std::clamp((pitch - s.user_camera_pitch) * 0.14f, -mr, mr);
        in.lookY = (pr > 0 ? 1 : -1) * std::sqrt(std::fabs(pr) / 3.6f);
        // do not step below the ledge or out of the side room before the 173 is in the picture
        const bool seen = !red || std::fabs(Wrap(d173 - yaw)) < sk.cone + 4;
        if (guard && !seen && (X > 7.9f || !low))
            move = false;
        if (sk.rule == 0 && FT == 299 && red)
            look = d173;
        if (guard && !seen && low) {
            if (std::fabs(Wrap(d173 - yaw)) > sk.cone + 10)
                move = false;
        }
        if (red && guard)
            r.outMax = std::max(r.outMax, std::fabs(Wrap(d173 - yaw)));
        if (move) {
            best(yaw, bf, bq);
            in.forward = bf > 0;
            in.back = bf < 0;
            in.left = bq < 0;
            in.right = bq > 0;
            in.sprint = canRun;
        }
        if (trace && t % 40 == 0)
            printf("t %ld FT %d ph %d wp %zu pos %.2f %.2f %.2f yaw %.0f d173 %.0f guard %d red %.2f,%.2f v%.2f men "
                   "%.2f,%.2f st %.0f kite %d btn %d\n",
                   t, FT, ph, wi, X, Y, Z, yaw, d173, guard, red ? g.X(red->collider) : 0, red ? g.Z(red->collider) : 0,
                   red ? red->speed : 0, men ? g.X(men->collider) : 0, men ? g.Z(men->collider) : 0, s.Stamina, kiting,
                   in.interact);
        g.Tick(in);
    }
    return r;
}

// the second ending: two buttons on two balconies, four wanderers in the hall below, then the corridor
EndRes PlayEnding2(host::Core &g, int seed, const EndSkill &sk, unsigned as, bool trace) {
    EndRes r;
    std::mt19937 rng(as * 977u + seed);
    auto N = [&]() { return std::normal_distribution<float>(0, 1)(rng); };
    auto U = [&]() { return std::uniform_real_distribution<float>(0, 1)(rng); };
    g.Start(Section::Second, seed);
    auto &s = g.S();
    GameInput idle;
    for (int k = 0; k < 152; ++k)
        g.Tick(idle);
    s.Stamina = 230;
    g.Teleport(163);
    g.Sc().RotateEntity(s.collider, 0, 0, 0);
    for (int k = 0; k < 10; ++k)
        g.Tick(idle);
    g.audio.events.clear();
    const int F = 163;
    const bool all = sk.react < 5;
    std::vector<P2> wp = {{0.5f, 1.f}, {0.5f, 4.6f}, {-3.3f, 4.55f}, {-3.3f, 6.9f}, {-1.55f, 7.35f}};
    size_t wi = 0;
    int phase = 0;
    struct Seen {
        float x, z, vx, vz;
        long t;
    };
    std::map<int, Seen> mem;
    std::map<int, P2> last;
    float aim = 0;
    long nextAim = 0, pressFrom = -1;
    for (long t = 0; t < 9000; ++t) {
        auto cl = s.collider;
        const float X = g.X(cl), Y = g.Y(cl), Z = g.Z(cl), yaw = g.Sc().EntityYaw(cl);
        const int FT = s.FloorTimer(F);
        r.ft = FT;
        r.ticks = t;
        if (s.KillTimer > 0) {
            r.dead = true;
            r.x = X;
            r.z = Z;
            float m = 99;
            for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
                auto &e = *s.enemies.Get(h);
                m = std::min(m, std::hypot(g.X(e.collider) - X, g.Z(e.collider) - Z));
            }
            r.killer = m < 1.1f ? 1 : 3;
            return r;
        }
        if (FT >= 1000) {
            r.won = true;
            return r;
        }
        int ph = FT <= 100 ? 0 : FT <= 200 ? 1 : FT < 300 ? 1 : 2;
        if (ph != phase) {
            if (r.t[ph] == 0)
                r.t[ph] = t;
            phase = ph;
            wi = 0;
            pressFrom = -1;
            if (ph == 1)
                wp = {{-3.3f, 6.9f}, {-3.3f, 4.55f}, {0.5f, 5.2f}, {4.2f, 4.55f}, {4.2f, 6.9f}, {1.55f, 7.35f}};
            else
                wp = {{4.2f, 6.9f}, {4.2f, 4.55f}, {0.3f, 5.4f}, {0.f, 7.2f}, {0.f, 13.8f}};
        }
        // what this player knows of the four
        const float a0 = yaw / 57.29578f;
        for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
            auto &e = *s.enemies.Get(h);
            const float ex = g.X(e.collider), ez = g.Z(e.collider), dx = ex - X, dz = ez - Z, d = std::hypot(dx, dz);
            auto it = last.find(h);
            float vx = 0, vz = 0;
            if (it != last.end()) {
                vx = ex - it->second.x;
                vz = ez - it->second.z;
            }
            last[h] = {ex, ez};
            if (std::fabs(g.Y(e.collider) - Y) > 2.6f && !all)
                continue;
            const auto *cam = g.Sc().Camera(s.camera);
            const bool see = all || (d < cam->fogFar * 0.9f &&
                                     (-std::sin(a0) * dx + std::cos(a0) * dz) / std::max(0.1f, d) > 0.62f &&
                                     g.W().EntityVisible(e.collider, s.camera));
            if (see)
                mem[h] = {ex, ez, vx, vz, t};
        }
        for (auto &q : g.audio.events)
            if (q.positional && q.name.find("monsters/step") != std::string::npos) {
                float bd = 1;
                int bh = -1;
                for (auto &l : last) {
                    float d = std::hypot(l.second.x - q.x, l.second.z - q.z);
                    if (d < bd) {
                        bd = d;
                        bh = l.first;
                    }
                }
                const float d = std::hypot(q.x - X, q.z - Z);
                if (bh >= 0 && d < 5 && (!mem.count(bh) || t - mem[bh].t > 20))
                    mem[bh] = {q.x + 0.12f * d * N(), q.z + 0.12f * d * N(), 0, 0, t};
            }
        g.audio.events.clear();
        while (wi + 1 < wp.size() && std::hypot(wp[wi].x - X, wp[wi].z - Z) < 0.3f)
            ++wi;
        const float tx = wp[wi].x, tz = wp[wi].z, L = std::max(0.01f, std::hypot(tx - X, tz - Z));
        GameInput in;
        float look = yaw, pitch = 0;
        bool move = false, run = false;
        scene::EntityId btn = FT == 100 ? s.btn1 : FT == 200 ? s.btn2 : scene::kNoEntity;
        const bool at =
            btn != scene::kNoEntity && wi + 1 == wp.size() &&
            std::sqrt(std::pow(g.X(btn) - X, 2.f) + std::pow(g.Y(btn) - Y, 2.f) + std::pow(g.Z(btn) - Z, 2.f)) < 0.92f;
        if (at) {
            look = YawTo(g.X(btn) - X, g.Z(btn) - Z);
            pitch = std::atan2(g.Y(s.camera) - g.Y(btn), std::max(0.1f, std::hypot(g.X(btn) - X, g.Z(btn) - Z))) *
                    57.29578f;
            if (g.W().EntityInView(btn, s.camera)) {
                if (pressFrom < 0)
                    pressFrom = t + (long)(sk.react * 0.6f);
                if (t >= pressFrom)
                    in.interact = true;
            }
        } else if (wi + 1 == wp.size() && FT > 200 && FT < 300) {
        } else {
            const bool ramp = (X < -2.8f || X > 3.6f) && Z > 4.7f,
                       stair = X > -0.4f && X < 1.3f && Z<4.1f, high = Y> - 327.6f;
            float bv = -1e9, bx = 0, bz = 0;
            bool br = false;
            const float SAFE = all ? 0.98f : 1.25f;
            for (int q = -1; q < 24; ++q)
                for (int rn = 0; rn < 2; ++rn) {
                    if (q < 0 && rn)
                        continue;
                    if (rn && (s.Stamina < 8 || s.StaminaTimer > 0))
                        continue;
                    const float an = q * 0.2618f;
                    const float dx = q < 0 ? 0 : std::cos(an), dz = q < 0 ? 0 : std::sin(an),
                                v = q < 0 ? 0
                                    : rn  ? 0.033f
                                          : 0.0195f;
                    if (q >= 0 && (ramp || stair || high) && (dx * (tx - X) + dz * (tz - Z)) / L < 0.97f &&
                        (dx * (tx - X) + dz * (tz - Z)) / L > -0.97f)
                        continue;
                    const float T = 60;
                    float nx = X + dx * v * T, nz = Z + dz * v * T;
                    if (!(ramp || stair || high) && (nx < -3.9f || nx > 4.8f || nz > 6.35f || nz < 0.3f) &&
                        !(std::fabs(nx) < 0.35f && phase == 2))
                        continue;
                    float sc = ((tx - X) * dx + (tz - Z) * dz) / L * v * 40;
                    if (L < v * T && q >= 0)
                        sc = ((tx - X) * dx + (tz - Z) * dz) / L * 0.9f;
                    float md = 9;
                    for (auto &m : mem) {
                        if (t - m.second.t > (all ? 5 : 260))
                            continue;
                        for (float u = 0; u <= T; u += 10) {
                            const float d = std::hypot(X + dx * v * u - (m.second.x + m.second.vx * u),
                                                       Z + dz * v * u - (m.second.z + m.second.vz * u));
                            md = std::min(md, d);
                        }
                    }
                    if (high && Z > 6.6f)
                        md = 9;
                    if (md < SAFE)
                        sc -= (SAFE - md) * 22;
                    if (rn)
                        sc -= 0.12f;
                    if (sc > bv) {
                        bv = sc;
                        bx = dx;
                        bz = dz;
                        br = rn;
                        move = q >= 0;
                    }
                }
            if (move) {
                look = YawTo(bx, bz);
                run = br;
            }
        }
        if (t >= nextAim) {
            aim = sk.noise * N();
            nextAim = t + 20 + (rng() % 25);
        }
        const float mr = 3.6f * sk.turn * sk.turn;
        float rr = std::clamp(Wrap(look + aim - yaw) * 0.2f, -mr, mr);
        in.lookX = (rr > 0 ? -1 : 1) * std::sqrt(std::fabs(rr) / 3.6f);
        float pr = std::clamp((pitch - s.user_camera_pitch) * 0.14f, -mr, mr);
        in.lookY = (pr > 0 ? 1 : -1) * std::sqrt(std::fabs(pr) / 3.6f);
        if (move) {
            const float dx = -std::sin((look) / 57.29578f), dz = std::cos(look / 57.29578f);
            const float a = yaw / 57.29578f, fx = -std::sin(a), fz = std::cos(a), rx = std::cos(a), rz = std::sin(a);
            float bs = -1e9;
            int bf = 0, bq = 0;
            for (int f = -1; f <= 1; ++f)
                for (int q = -1; q <= 1; ++q) {
                    if (!f && !q)
                        continue;
                    const bool so = ((((f < 0) ^ (f > 0)) | (q < 0)) ^ (q > 0));
                    const float m = (run && so) ? 1.7f : 1.f;
                    const float v1 = f > 0 ? 0.02f : f < 0 ? -0.016f : 0, v2 = q * 0.012f;
                    const float vx = (fx * v1 + rx * v2) * m, vz = (fz * v1 + rz * v2) * m;
                    const float sc = vx * dx + vz * dz - 1.1f * std::fabs(vx * dz - vz * dx);
                    if (sc > bs) {
                        bs = sc;
                        bf = f;
                        bq = q;
                    }
                }
            in.forward = bf > 0;
            in.back = bf < 0;
            in.left = bq < 0;
            in.right = bq > 0;
            in.sprint = run;
        }
        if (trace && t % 60 == 0) {
            printf("t %ld FT %d ph %d wp %zu pos %.2f %.2f %.2f yaw %.0f st %.0f move %d run %d |", t, FT, phase, wi, X,
                   Y, Z, yaw, s.Stamina, move, run);
            for (auto &l : last)
                printf(" (%.1f %.1f)", l.second.x, l.second.z);
            puts("");
        }
        g.Tick(in);
    }
    (void)U;
    return r;
}
} // namespace ai
