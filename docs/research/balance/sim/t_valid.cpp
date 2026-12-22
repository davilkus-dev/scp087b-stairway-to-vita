// the numbers to compare with the console's boot.log: colliders, triangles, nodes, entities
#include "core.h"
#include "engine/collision/mesh_collider.h"
#include "engine/render/resource_set.h"
#include <cstdio>
#include <fstream>
#include <sstream>
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    std::ifstream in(std::string(v[1]) + "/meshes.txt");
    std::string l;
    int m = 0, wo = 0;
    long tr = 0, no = 0;
    const char *un[] = {"gfx/map9.x.m", "gfx/map10.x.m"};
    while (std::getline(in, l)) {
        std::istringstream s(l);
        std::string n;
        s >> n;
        auto *me = g.R().set->FindMesh(n.c_str());
        if (!me)
            continue;
        if (n == un[0] || n == un[1])
            continue;
        if (me->collider) {
            ++m;
            tr += me->collider->TriangleCount();
            no += me->collider->NodeCount();
        } else
            ++wo;
    }
    printf("COLLIDER: meshes=%d without=%d triangles=%ld nodes=%ld (console: meshes=47 without=2 triangles=30046 "
           "nodes=5159)\n",
           m, wo, tr, no);
    {
        int m2 = 0;
        long t2 = 0, n2 = 0;
        in.clear();
        in.seekg(0);
        while (std::getline(in, l)) {
            std::istringstream s(l);
            std::string n;
            s >> n;
            auto *me = g.R().set->FindMesh(n.c_str());
            if (me && me->collider) {
                ++m2;
                t2 += me->collider->TriangleCount();
                n2 += me->collider->NodeCount();
            }
        }
        printf("with map9, map10: meshes=%d triangles=%ld nodes=%ld\n", m2, t2, n2);
    }
    for (int seed : {1, 2, 3, 12345, 87087, 20261203})
        for (auto sec : {game::Section::Upper, game::Section::Lower, game::Section::Second}) {
            g.Start(sec, seed);
            int gl = g.S().glimpses.Size();
            printf("seed %d sec %d entities %d glimpses %d diff %d\n", seed, (int)sec, g.Sc().EntityCount(), gl,
                   g.Sc().EntityCount() - gl);
        }
}
