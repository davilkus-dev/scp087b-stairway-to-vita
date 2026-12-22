// See nav.cpp.
#pragma once
// Where the player's collider can really walk: a grid of standing places joined by REAL ellipsoid sweeps
// (collision::World, radii .2/.72) against the REAL rooms. Lazy, memoised by the rooms around a cell, so it is shared
// between seeds.
#include "core.h"
#include <cstdint>
#include <unordered_map>
#include <vector>
namespace nav {
constexpr float H = 0.15f, OFF = 0.025f; // OFF keeps the cells off the walls, which stand on whole and half units
constexpr int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DZ[8] = {0, 1, 1, 1, 0, -1, -1, -1};
struct Edge {
    int to = -2;
    float drop = 0;
}; // -2 not computed, -1 blocked
struct Node {
    int ix, iz;
    float y;
    Edge e[8];
    bool done = false;
    int comp = 0;
    float clear = -1;
};
class Graph {
  public:
    explicit Graph(host::Core &c) : c_(c) {}
    void Reset();                          // a new map
    int NodeAt(float x, float y, float z); // the node nearest to a standing collider, -1
    const Node &N(int i) const { return n_[i]; }
    int Size() const { return (int)n_.size(); }
    float X(int i) const { return n_[i].ix * H + OFF; }
    float Z(int i) const { return n_[i].iz * H + OFF; }
    int NodeNear(float x, float y, float z) const; // -1 if none known
    void Expand(int i);
    bool Has(float x, float y, float z,
             float tol = 0.7f) const; // is there a known standing place within a cell of this point
    float Clear(int i);               // rough distance to the nearest blocked neighbour ring (0,1,2 cells)
    static long expansions, memoHits;

  private:
    int Get(int ix, int iz, float y);
    host::Core &c_;
    std::vector<Node> n_;
    std::unordered_map<std::uint64_t, std::vector<int>> col_;
    struct Box {
        int floor;
        int room;
        float a[3], b[3];
    };
    std::vector<Box> boxes_;
    std::vector<int> byBand_[220];
};
struct Path {
    std::vector<int> nodes;
    float cost = 0;
    bool ok = false;
};
void LoadMemo(const char *);
void SaveFresh(const char *);
} // namespace nav
