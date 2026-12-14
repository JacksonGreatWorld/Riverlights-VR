#include "Journal.h"
#include <cassert>
#include <iostream>
using namespace valley;

int main()
{
    using E = Expedition;
    Journey g;
    auto &w = g.world;
    assert(!Journal::depart(g, -1) && !Journal::depart(g, 20));
    assert(w.region == 7 && w.revision == 0);
    assert(Journal::page(w, 7).find("晨光河湾·拾光  0/2") != std::string::npos);
    for (int z = 0; z < E::count; ++z)
    {
        assert(Journal::depart(g, z));
        assert(w.region == z && E::sector(g.player) == z && w.quest == z * 5);
        assert(!Journal::depart(g, z));
        for (int j = z * 5; j < z * 5 + 5; ++j)
            w.progress[j] = E::goal(j);
        assert(Journal::page(w, z).find("|5|0|") != std::string::npos);
        w.progress[E::shrine(z)] = E::goal(E::shrine(z));
        Journey restored;
        auto p = SaveBook::encode(w);
        assert(SaveBook::decode(p, restored));
        assert(restored.world.region == z && restored.world.seals() == z + 1);
        assert(Journal::page(restored.world, z).find("|5|1|区域探索完成") != std::string::npos);
        p[4] ^= 1;
        assert(!SaveBook::decode(p, restored));
    }
    std::cout << "Journal: 20 destinations, 100 jobs, 20 seals, invalid ids and checksums passed\n";
}
