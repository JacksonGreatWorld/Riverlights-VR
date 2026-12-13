#include "Opening.h"
#include <cassert>
#include <cstdio>
using namespace valley;
int main()
{
    LeftGrip grip;
    assert(!grip.read(true, .9f));
    assert(!grip.read(true, 0) && !grip.read(true, .59f));
    assert(grip.read(true, .61f) && grip.read(true, .38f));
    assert(!grip.read(false, .9f) && !grip.read(true, .9f));
    assert(!grip.read(true, .30f));
    for (int fps : {36, 72, 90, 120})
    {
        Journey game;
        float dt = 1.f / fps;
        Opening intro;
        int chimes = 0;
        for (int i = 0; i < fps * 4; ++i)
            chimes += intro.advance(game, {}, dt) > 0;
        assert(!intro.active() && !intro.skipping && chimes == 3);
        assert((game.player - points[0]).len() < .001f && game.yaw == 0 && game.hint() == Welcome);
        assert(std::abs(game.time - Opening::duration) < dt + .0001f);
        auto tick = [&](float value) {
            Input in;
            in.jump = grip.read(true, value);
            game.step(in, dt);
        };
        tick(.79f);
        assert(game.air && game.vy > 0);
        for (int i = 0; i < fps * .55f; ++i)
            tick(i % 2 ? .41f : .78f);
        assert(game.glide && !game.sailToggle);
        tick(.2f);
        assert(!game.glide);
        tick(.8f);
        tick(.2f);
        assert(game.glide && game.sailToggle);
        tick(.8f);
        assert(!game.glide && !game.sailToggle);
        tick(0);
        for (int key : {0, 1, 2})
        {
            Journey fresh;
            Opening skip;
            Input press;
            press.use = key == 0;
            press.jump = key == 1;
            press.y = key == 2 ? .81f : 0;
            for (int i = 0; i < fps / 3; ++i)
                skip.advance(fresh, press, dt);
            assert(!skip.active() && skip.skipping && !fresh.trial.Count());
            fresh.step(press, dt);
            assert(!fresh.air && !fresh.trial.Count() && !fresh.chime);
        }
    }
    puts(
        "PASS: opening, skip, squeeze hysteresis, reconnect, jump, hold and toggle glide at 36/72/90/120 Hz");
}
