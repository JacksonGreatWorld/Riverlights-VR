#pragma once
#include "SaveBook.h"

namespace valley
{
// Both processes use the same region order, goal rules and validated save format.
struct Journal
{
    static bool depart(Journey &g, int z)
    {
        auto &w = g.world;
        if (z < 0 || z >= Expedition::count || z == w.region)
            return false;
        w.enterZone(z);
        w.relocate(g, Expedition::arrival(z));
        g.save = g.player;
        g.yaw = g.body = Expedition::arrivalYaw(z, g.player);
        g.cam = g.player - front(g.yaw) * 3.2f + up * 2.08f;
        w.transition = w.banner = 0;
        g.chime = 0;
        return true;
    }

    static std::string page(const Expedition &w, int z)
    {
        using E = Expedition;
        using std::to_string;
        const auto &r = regions[z];
        const int next = w.next(z);
        const int shrine = E::shrine(z);
        int jobs = 0;
        for (int i = z * 5; i < z * 5 + 5; ++i)
            jobs += w.progress[i] >= E::goal(i);
        std::string out = std::string(r.name) + "|" + r.hall + "|" + to_string(jobs) + "|" +
            to_string(w.progress[shrine] >= E::goal(shrine)) + "|";
        if (next < 0)
            return out + "区域探索完成|已取得圣印，可以前往下一片区域";
        const auto &job = E::job(next);
        return out + job.title + "  " + to_string(w.progress[next]) + "/" + to_string(E::goal(next)) +
            "|" + (next == shrine ? "在神庙入口按 A 进入" : E::prompt[job.kind]);
    }
};
} // namespace valley
