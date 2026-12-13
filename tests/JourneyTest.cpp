#include "Journey.h"
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace valley;
int main(int argc, char **argv)
{
    assert(argc == 2);
    std::ifstream f(argv[1], std::ios::binary);
    unsigned header[3];
    f.read((char *)header, 12);
    assert(f && header[2] > 0 && header[2] < 2000);
    Journey j;
    j.solids.resize(header[2]);
    f.read((char *)j.solids.data(), sizeof(Solid) * header[2]);
    auto tick = [&](Input i = {}) { j.step(i, 1.f / 90); };
    auto at = [&](V v) {
        j.player = v;
        j.vel = {};
        j.vy = 0;
        j.air = false;
        tick();
    };
    for (int rate : {36, 72, 90, 120})
    {
        Journey orbit;
        Input pad;
        float dt = 1.f / rate;
        pad.turn = .13f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(orbit.yaw == 0.f);
        pad.turn = 1.f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(std::abs(orbit.yaw - pi * 5 / 6) < .0001f);
        pad.turn = -1.f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(std::abs(orbit.yaw) < .0001f);
        // Dragging through the lower quadrant should not trigger the shortcut.
        pad.turn = 0;
        pad.turnY = -1;
        orbit.step(pad, dt);
        assert(std::abs(orbit.yaw) < .0001f);
        orbit.step({}, dt);
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(std::abs(std::abs(orbit.yaw) - pi) < .0001f && orbit.flipped);
        assert((orbit.cam - orbit.player).y > 3 && (orbit.player - points[0]).len() < .01f);
        orbit.step({}, dt);
        orbit.step(pad, dt);
        assert(std::abs(orbit.yaw) < .0001f);
        orbit.step({}, dt);
        pad = {};
        pad.turn = .63f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(orbit.yaw > .7f && orbit.yaw < 1.2f);
        const float orientation = orbit.yaw;
        pad = {};
        pad.y = 1.f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        assert(orbit.vel.unit().dot(front(orientation)) > .999f);
        pad = {};
        pad.turn = -1.f;
        for (int i = 0; i < rate; i++)
            orbit.step(pad, dt);
        pad = {};
        pad.recenter = true;
        orbit.step(pad, dt);
        assert(front(orbit.body).dot(front(orbit.yaw)) > .99999f);
        pad = {};
        pad.home = true;
        for (int i = 0; i < rate / 2; i++)
            orbit.step(pad, dt);
        assert((orbit.player - orbit.save).len() > 1);
        for (int i = 0; i < rate / 2; i++)
            orbit.step(pad, dt);
        assert((orbit.player - orbit.save).len() < .05f);
    }
    puts("PASS: camera dead zone, analog orbit, diagonal guard, 180 latch, movement, center, long return at "
         "36/72/90/120 Hz");
    Input use, grab, jump, home;
    use.use = grab.grab = jump.jump = home.home = true;
    at(points[4]);
    tick(use);
    assert(!j.wind && j.hint() == Locked);
    at(points[3]);
    tick(use);
    assert(j.trial.Count() == 0);
    tick(jump);
    for (int i = 0; i < 50; i++)
        tick(jump);
    assert(j.trial.IsLit(Site::StoneLookout) && j.air);
    at(points[2]);
    tick(use);
    assert(j.trial.Count() == 1);
    for (int i = 0; i < 2; i++)
    {
        at(wing(i));
        tick(grab);
        assert(j.trial.Carry() == i);
        at(points[2]);
        tick(use);
        assert(j.trial.Attached(i) && j.trial.Carry() == -1);
        at(wing(i));
        tick(grab);
        assert(j.trial.Carry() == -1);
    }
    at(points[1]);
    tick(use);
    assert(j.trial.Count() == 3);
    at({35, 250, -2});
    assert(j.near(points[1]));
    for (int fps : {36, 72, 90, 120})
    {
        at(points[4]);
        tick(use);
        assert(j.wind > 0);
        for (int i = 0; i < fps * 10; i++)
            j.step({}, 1.f / fps);
        printf("wind @%d Hz: tower distance %.2fm, landed %d\n", fps, (j.player - tower()).len(), !j.air);
        assert(j.near(tower(), 4) && !j.air);
    }
    tick(use);
    assert(j.trial.Finished());
    for (int i = 0; i < 80; i++)
        tick(home);
    tick();
    assert(j.trial.Count() == 0);
    float start = j.time;
    // Continuous run. No teleport or state writes between spawn and tower.
    auto walk = [&](V target) {
        for (int i = 0; i < 1900; i++)
        {
            V delta = (target - j.player).flat();
            if (delta.len() < .45f)
                break;
            Input stick;
            stick.x = delta.unit().x;
            stick.y = delta.unit().y;
            tick(stick);
        }
        for (int i = 0; i < 18; i++)
            tick();
        if (!j.near(target, .8f))
            printf("stuck at %.2f %.2f %.2f going to %.2f %.2f\n", j.player.x, j.player.y, j.player.z,
                   target.x, target.y);
        assert(j.near(target, .8f));
    };
    walk(points[1]);
    tick(use);
    assert(j.trial.Count() == 1);
    walk(wing(0));
    tick(grab);
    assert(j.trial.Carry() == 0);
    Input tracked;
    tracked.tracking = true;
    tracked.hand = {.25f, .43f, -.18f};
    tick(tracked);
    assert(j.gripTarget().x > j.player.x + .5f);
    walk(points[2]);
    tick(use);
    assert(j.trial.Attached(0));
    walk(wing(1));
    tick(grab);
    assert(j.trial.Carry() == 1);
    walk(points[2]);
    tick(use);
    assert(j.trial.Count() == 2);
    walk(points[3] + V{0, -1.1f, 0});
    tick(jump);
    for (int i = 0; i < 105; i++)
        tick();
    assert(j.trial.Count() == 3);
    walk(points[4]);
    tick(use);
    for (int i = 0; i < 900; i++)
        tick();
    tick(use);
    assert(j.trial.Finished());
    printf("PASS: continuous route including wing tracking, endpoint in %.1fs\n", j.time - start);
    for (int i = 0; i < 80; i++)
        tick(home);
    tick();
    Input move;
    move.y = 1;
    move.sprint = true;
    move.turn = 1;
    for (int k = 0; k < 90; k++)
        tick(move);
    assert(j.vel.len() > 5 && j.energy < 1 && std::abs(j.yaw - pi * 5 / 6) < .01);
    move.jump = true;
    for (int k = 0; k < 55; k++)
        tick(move);
    assert(j.glide);
    Journey cliff;
    cliff.solids.push_back({points[0].x, points[0].y + .9f, points[0].z - 1, .44f, points[0].z + 2});
    Input upWall;
    upWall.y = 1;
    upWall.climb = true;
    for (int i = 0; i < 48; i++)
        cliff.step(upWall, 1.f / 90);
    assert(cliff.climbing && cliff.player.z > points[0].z + .6f && cliff.energy < 1);
    for (int i = 0; i < 110; i++)
        cliff.step({}, 1.f / 90);
    assert(!cliff.air && !cliff.climbing);
    puts("PASS: climb, release and land");
    puts("PASS: lock, jump, unique parts, water, current, tower, restart, sprint, turn, glide");
}
