#include "Traveller.h"
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace valley;
int main(int argc, char **argv)
{
    assert(argc == 2);
    std::ifstream file(argv[1], std::ios::binary);
    unsigned header[3];
    file.read(reinterpret_cast<char *>(header), 12);
    assert(file && header[2] > 0 && header[2] < 4000);
    Journey start;
    start.solids.resize(header[2]);
    file.read(reinterpret_cast<char *>(start.solids.data()), header[2] * sizeof(Solid));
    assert(file);
    for (int rate : {36, 72, 90, 120})
    {
        Journey g = start;
        const float dt = 1.f / rate;
        Input use, jump;
        use.use = jump.jump = true;
        auto tick = [&](Input in = {}) { g.step(in, dt); };
        auto wait = [&](float t) {
            for (int k = 0; k < int(t * rate); k++)
                tick();
        };
        auto go = [&](float x, float y) {
            V goal = floorAt(x, y);
            for (int k = 0; k < rate * 5; k++)
            {
                V v = (goal - g.player).flat();
                if (v.len() < .34f)
                    break;
                Input in;
                in.x = v.unit().x;
                in.y = v.unit().y;
                tick(in);
            }
            wait(.25f);
            assert((g.player - goal).flat().len() < .5f);
        };
        go(30.35f, 160.63f);
        assert(g.visitedTree);
        wait(1.4f);
        int i = g.harvest();
        assert(i >= 0 && g.hint() == Gather);
        assert(std::abs(g.fruit[i].pos.z - ground(g.fruit[i].pos.x, g.fruit[i].pos.y) - .112f) < .001f);
        tick(use);
        for (int k = 0; k < rate; k++)
            tick(use);
        assert(g.apples == 1 && g.fruit[i].state == Apple::Picked);
        tick();
        tick(use);
        assert(g.shake > 0);
        wait(1.5f);
        assert(g.harvest() >= 0);
        tick(use);
        tick();
        assert(g.apples == 2);
        go(31.26f, 164.18f);
        assert(g.byFire() && g.harvest() < 0);
        tick(use);
        assert(g.resting && g.cooking && g.hint() == Toasting);
        wait(.75f);
        Input cancel;
        cancel.x = .55f;
        tick(cancel);
        assert(!g.resting && g.apples == 2 && g.warmth == 0);
        tick();
        tick(use);
        wait(2.1f);
        assert(!g.resting && g.apples == 1 && g.warmth > 59 && g.energy == 1 && g.hint() == Fed);
        assert(!g.trial.Count());
        go(32.24f, ridgeY);
        Input right;
        right.x = 1;
        for (int k = 0; k < rate * 4 && !g.air; k++)
            tick(right);
        assert(g.air && g.player.x >= ridgeEnd && !g.glide && !g.wind);
        for (int k = 0; k < rate / 4; k++)
            tick(right);
        assert(g.hint() == Deploy && g.vy < -2);
        float launch = g.player.z;
        right.jump = true;
        tick(right);
        assert(g.glide && g.hint() == Sailing);
        right.jump = false;
        for (int k = 0; k < rate / 2; k++)
            tick(right);
        assert(g.glide && g.player.z > launch - 1 && g.energy > .97f);
        right.jump = true;
        tick(right);
        assert(!g.glide);
        tick(right);
        assert(!g.glide);
        right.jump = false;
        tick(right);
        right.jump = true;
        tick(right);
        assert(g.glide);
        right.jump = false;
        float furthest = g.player.x;
        for (int k = 0; k < rate * 11 && g.air; k++)
        {
            tick(right);
            furthest = std::max(furthest, g.player.x);
        }
        printf("Route %d Hz: apples %d, ledge %.2f m, max X %.2f, end %.2f %.2f %.2f, cue %d\n", rate,
               g.apples, launch, furthest, g.player.x, g.player.y, g.player.z, int(g.hint()));
        fflush(stdout);
        assert(!g.air && !g.glide && !g.sailToggle && g.player.x > ridgeEnd + 10 && g.cue != Respawn);
        wait(35);
        assert(g.fruit[i].state == Apple::OnTree);
        g = start;
        go(31.31f, 164.27f);
        g.energy = .03f;
        g.tired = true;
        tick(use);
        wait(2.1f);
        assert(!g.resting && !g.tired && g.energy == 1 && g.warmth > 24 && g.warmth < 25 && g.hint() == Warm);
        wait(26);
        assert(g.warmth == 0);
        g = start;
        g.player.z += 8;
        g.air = true;
        g.energy = .005f;
        tick(jump);
        wait(.22f);
        assert(!g.glide && g.tired && !g.sailToggle);
        wait(2);
        assert(!g.air && !g.sailToggle && !g.glide);
        g = start;
        tick(jump);
        wait(.56f);
        tick(jump);
        tick();
        assert(g.glide);
        g.reset();
        assert(!g.air && !g.glide && !g.sailToggle);
    }
    puts("PASS: walk to tree, drop, shake, collect twice, cancel and cook, rest, boost expiry, ledge fall, "
         "tap deploy, close, reopen, land, exhaustion and respawn");
}
