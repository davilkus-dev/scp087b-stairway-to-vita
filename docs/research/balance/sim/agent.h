#pragma once
// The simulated players. They act on what they saw or heard (Perceive), after a reaction time, through the Vita's two
// sticks (Motor). Only `omniscient` (the labelled upper bound) reads the true state of the enemies.
#include "core.h"
#include "nav.h"
#include <random>
#include <set>
#include <string>
#include <vector>
namespace ai {
bool DeadlyAct(int);
struct Skill {
    const char *name = "?";
    float react = 20, reactSd = 6, surprise = 18; // ticks (60 = 1 s)
    float turn = 0.8f; // how far the look stick is pushed at most (the game squares it: 1.0 = 3.6 deg/tick = 216 deg/s)
    float aimNoise = 6;     // deg, slow error of the aim
    float contrast = 0.12f; // how much of a thing must show through the fog to be noticed
    float notice = 0.15f;   // chance per tick to notice something visible (centre of the view)
    float hear = 5;         // units: footsteps
    bool mapKnown = false;
    float knows = 0; // chance to know the trick of an event
    int sprint = 1;  // 0 walks, 1 bursts, 2 managed
    int cand = 6;
    int replan = 24;
    float predErr = 0.3f;
    float decide = 1.0f; // MPC: candidates, ticks between decisions, error of speed estimate, decision noise
    int depth = 1, width = 6;
    float freeze = 0.3f;
    float curious = 0.3f;
    float pause = 0.02f;
    float lore = 0.5f;
    bool omniscient = false;
    float safety = 0.15f;
};
Skill Novice();
Skill Average();
Skill Expert();
Skill Perfect();
Skill ByName(const std::string &);
struct Track {
    int h = -1;
    float x = 0, y = 0, z = 0, v = 0.02f;
    float yaw = 0;
    long seen = -1, first = -1, act = -1;
    bool fx8 = false, is173 = false, heard = false;
    float px = 0, pz = 0;
    long pt = -1;
    int vis = 0;
};
class Agent {
  public:
    Agent(host::Core &c, nav::Graph &g, const Skill &s, unsigned seed);
    void NewMap();
    game::GameInput Think(); // one tick
    Skill sk;
    bool KnowsAct(int act);
    void Remember(const std::map<int, int> &k, int rule) {
        know_ = k;
        rule_ = rule;
    }
    const std::map<int, int> &Memory() const { return know_; }
    // telemetry
    long firstWarn = -1;
    std::string warnWhat;
    bool threatNow = false;
    float nearest = 99;
    std::vector<Track> tracks;
    std::string mode;
    int stuck = 0;
    std::set<int> blockSprint;
    bool trace = false;

  private:
    struct Cand {
        std::vector<int> path;
        float len = 0;
        bool down = false;
        bool frontier = false;
        bool stay = false;
    };
    void Perceive();
    void See();
    void Plan();
    void Search(int from, float yGoal);
    std::vector<int> PathOf(int n);
    bool Blocked(int n);
    game::GameInput Motor();
    float Simulate(const std::vector<int> &path, bool run, float &minD, int &reached, bool goalDown, float &tail);
    struct Ghost {
        float x, y, z, v;
        int born, gone;
        int act = 0, ev = 0, ft0 = 0;
    }; // what someone who knows the event expects (ticks from now)
    void Known(std::vector<Ghost> &out, int &gone);
    struct Foe {
        float x, y, z, v;
        int born, gone;
        int act = 0, ev = 0, ft0 = 0;
        bool roam = false;
        float dx = 0, dz = 0;
    }; // act: a RUN_x that first runs on rails (known course)
    struct St {
        int node;
        float st;
        bool tired;
        int t;
        float minD;
        bool moved = false;
        bool dead, exit;
        int first;
        std::vector<Foe> f;
    };
    bool Beam(const std::vector<Foe> &foes);
    void Field(int k, int to, float far = 13);
    float FieldAt(int k, int n) { return (n < (int)fst_[k].size() && fst_[k][n] == fs_[k]) ? fd_[k][n] : 1e9f; }
    std::vector<float> fd_[20];
    std::vector<int> fst_[20];
    int fs_[20] = {0};
    bool ButtonStep();
    int EscapeNode();
    int btnNode_ = -1, objective_ = -1;
    float btnDist_ = 0;
    float U() { return std::uniform_real_distribution<float>(0, 1)(rng_); }
    float N() { return std::normal_distribution<float>(0, 1)(rng_); }
    float Dist(float x, float y, float z);
    host::Core &c_;
    nav::Graph &g_;
    std::mt19937 rng_;
    long t_ = 0;
    float X = 0, Y = 0, Z = 0, yaw = 0;
    int node_ = -1;
    std::vector<int> path_;
    int pi_ = 0;
    bool run_ = false;
    long nextPlan_ = 0, nextSee_ = 0, freezeUntil_ = -1, alarm_ = -1, lookUntil_ = -1;
    float lookYaw_ = 0;
    bool stay_ = false;
    float aimErr_ = 0, aimErrP_ = 0;
    long nextAim_ = 0;
    std::vector<char> seen_;
    std::vector<float> dist_;
    std::vector<int> prev_;
    std::vector<int> stamp_;
    int st_ = 0;
    std::vector<int> touched_;
    int goalDown_ = -1, goalFrontier_ = -1;
    float yGoal_ = 0, planVal_ = 0, planStay_ = 0;
    int lastFloor_ = -99;
    struct Box {
        float a[3], b[3];
    };
    std::vector<Box> boxes_;
    bool behindVoice_ = false, dontlook_ = false;
    float watchX_ = 0, watchZ_ = 0;
    long watchUntil_ = -1;
    float avoidX_ = 0, avoidZ_ = 0;
    long avoidUntil_ = -1;
    float lx_ = 0, lz_ = 0;
    long lt_ = 0;
    int unstick_ = 0;
    int usx_ = 0;
    std::map<long, long> been_;
    static long BeenKey(float, float, float);
    int rule_ = -1;
    bool Rule() {
        if (rule_ < 0)
            rule_ = U() < sk.lore;
        return rule_ != 0;
    } /* does this person know that a 173 must be watched */
    int topFloor_ = -99;
    long topT_ = 0;
    int dareFloor_ = -99;
    long dareT_ = 0;
    int progFloor_ = -99;
    float progBest_ = 1e9f;
    long progT_ = 0;
    long btnBlock_ = -1;
    int btn_ = -1;
    long btnSince_ = 0;
    std::map<int, int> tried_;
    bool interact_ = false;
    int wander_ = -1;
    long pressAt_ = -1;
    long idle_ = 0;
    std::map<int, int> know_;
    int blockFront_ = -1;
    long waitBlock_ = -1;
    int side_ = -1;
    long sideUntil_ = -1;
    float edgeCare_ = 0.995f;
    int keepGoal_ = -1;
    long keepT_ = 0;
    bool sprinting_ = false, bold_ = false;
    long anchorT_ = 0, boldUntil_ = -1;
    float anchorX_ = 0, anchorZ_ = 0;
};
} // namespace ai
