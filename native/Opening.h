#pragma once
#include "Journey.h"

namespace valley
{
// Require a relaxed grip after reconnecting or returning from a system overlay.
struct LeftGrip
{
    bool armed = false, down = false;
    bool read(bool active, float value)
    {
        if (!active)
            armed = down = false;
        else if (value <= .32f)
        {
            armed = true;
            down = false;
        }
        else if (armed && value >= .60f)
            down = true;
        return down;
    }
};
// Three independent, gently overlapping bells. The audio callback owns the oscillators.
struct DawnChime
{
    struct Bell
    {
        float phase = 0, step = 0, gain = 0, tail = 0;
    } bells[3];
    void strike(int note)
    {
        const int id = note == 1 ? 0 : note == 4 ? 1 : 2;
        constexpr float hz[] = {293.665f, 440.f, 587.33f};
        bells[id] = {0, 2 * pi * hz[id] / 48000, 0, .096f};
    }
    float sample()
    {
        float wave = 0;
        for (auto &b : bells)
        {
            if (b.tail < .000015f)
                continue;
            b.gain += (b.tail - b.gain) * .0028f;
            b.tail *= .999912f;
            b.phase += b.step;
            if (b.phase > 2 * pi)
                b.phase -= 2 * pi;
            wave +=
                b.gain * (std::sin(b.phase) + .25f * std::sin(2 * b.phase) + .12f * std::sin(3 * b.phase));
        }
        return wave;
    }
};
struct Opening
{
    static constexpr float duration = 3.2f;
    float elapsed = 0, skip = 0;
    bool skipping = false;
    bool active() const
    {
        return elapsed < duration;
    }

    // Called only while the view is valid and the game has focus. Never advance the trials here.
    int advance(Journey &g, const Input &in, float dt)
    {
        if (!active())
            return 0;
        dt = std::clamp(dt, 0.f, .05f);
        float before = elapsed;
        if ((in.use && !g.prev.use) || in.jump || std::hypot(in.x, in.y) > .35f)
            skipping = true;
        if (skipping)
            skip = std::min(1.f, skip + dt / .18f);
        elapsed = skip >= 1.f ? duration : std::min(duration, elapsed + dt);
        g.time += dt;
        g.prev = in; // A held through the reveal must not interact with the scene.
        if (!active())
        {
            g.cue = Welcome;
            g.cueTime = 3.8f;
        }
        if (skipping)
            return 0;
        auto crossed = [&](float t) { return before < t && elapsed >= t; };
        return crossed(.18f) ? 1 : crossed(.70f) ? 4 : crossed(1.28f) ? 7 : 0;
    }
};
} // namespace valley
