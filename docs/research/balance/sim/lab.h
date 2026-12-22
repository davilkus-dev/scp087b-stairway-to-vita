// See lab.cpp.
#pragma once
#include "agent.h"
#include "game/act.h"
#include "tune.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace lab {
struct Trial {
    int seed = 0, floor = 0, act = 0;
    int res = 0; /*0 pass 1 dead 2 timeout*/
    long ticks = 0, warn = -1, death = -1, threat = 0;
    float minD = 99;
    int close = 0;
    float stam = 0;
    int fell = 0;
    std::string what;
    int nearTex = 0;
    int actAt = 0;
    float dx = 0, dz = 0;
    long trig = -1;
};
bool Find(int act, int seed, game::Section &sec, int &floor); // the event of this kind in the map of a seed
void Isolate(host::Core &g, int floor); // clears the events of the neighbour floors (neigh=1 keeps them)
Trial Encounter(host::Core &g, nav::Graph &G, int act, int seed, const ai::Skill &sk, unsigned as);
struct RunRes {
    int seed = 0;
    int res = 0;
    int floor = 0;
    int act = 0;
    long ticks = 0;
    int deaths = 0;
    long threat = 0;
    int close = 0;
    long longestCalm = 0;
    long ghost = 0; /* ticks with a monster near that cannot kill any more */
    int fell = 0;
    std::vector<std::pair<int, int>> met;
};
struct Mind {
    std::map<int, int> know;
    int rule = -1;
};
RunRes WholeRun(host::Core &g, nav::Graph &G, game::Section sec, int seed, const ai::Skill &sk, unsigned as,
                int stopFloor, const Mind *mind = nullptr);
struct LearnRes {
    int tries = 0;
    bool done = false;
    std::vector<int> floors;
    std::vector<int> killers;
};
LearnRes Learn(host::Core &g, nav::Graph &G, game::Section sec, int seed, unsigned as, int stopFloor,
               int maxTries); // one newcomer, again and again, with new maps, remembering what killed him
} // namespace lab
