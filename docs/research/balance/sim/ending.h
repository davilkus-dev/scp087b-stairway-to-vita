// See ending.cpp.
#pragma once
#include "agent.h"
#include "lab.h"
namespace ai {
// A player who KNOWS the solution of the first ending and carries it out with human (or perfect) hands.
struct EndSkill {
    const char *name;
    float cone;
    float noise;
    float turn;
    float react;
    bool run;
    float keep;
    int rule = 2; /* 0 knows only the way, 1 knows the 173 must be watched, 2 also waits on the ledge */
};
EndSkill EndPerfect();
EndSkill EndExpert();
EndSkill EndAverage();
struct EndRes {
    bool won = false;
    bool dead = false;
    int ft = 0;
    long ticks = 0;
    long trigTick = -1;
    int trigFt = 0;
    float x = 0, z = 0;
    std::string why;
    int killer = 0;
    float minMental = 99;
    long t[12] = {};
    float outMax = 0;
};
EndRes PlayEnding2(host::Core &g, int seed, const EndSkill &s, unsigned as, bool trace = false);
EndRes PlayEnding1(host::Core &g, int seed, const EndSkill &s, unsigned as, bool trace = false, float skipBtn = 0);
} // namespace ai
