#pragma once
#include "Journey.h"
#include <array>
#include <cstdint>

namespace valley
{
struct Frame
{
    V x, y, z, origin;

    V transform(V local) const
    {
        return origin + x * local.x + y * local.y + z * local.z;
    }
    Frame moved(V translation) const
    {
        return {x, y, z, transform(translation)};
    }
    Frame lean(float angle) const
    {
        float c = std::cos(angle), s = std::sin(angle);
        return {x, y * c - z * s, y * s + z * c, origin};
    }
    Frame turn(float angle) const
    {
        float c = std::cos(angle), s = std::sin(angle);
        return {x * c - y * s, y * c + x * s, z, origin};
    }
    Frame roll(float angle) const
    {
        float c = std::cos(angle), s = std::sin(angle);
        return {x * c + z * s, y, z * c - x * s, origin};
    }
    static Frame link(V a, V b, V lateral)
    {
        V z = (a - b).unit();
        if (std::abs(z.dot(lateral)) > .98f)
            lateral = up;
        V y = z.cross(lateral).unit();
        return {y.cross(z), y, z, a};
    }
    void matrix(float *out) const
    {
        int k = 0;
        for (V v : {x, y, z, origin})
        {
            out[k++] = v.x;
            out[k++] = v.y;
            out[k++] = v.z;
            out[k] = k == 15 ? 1.f : 0.f;
            ++k;
        }
    }
};

#include "Motion.h"
struct Motion
{
    // Root offset, torso/hip angles, then ankle, foot pitch/yaw and two arm vectors per side.
    std::array<V, 11> key;
    static Motion sample(Clip clip, float t)
    {
        float at = std::clamp(t, 0.f, 1.f) * 48;
        int j = std::min(47, int(at));
        Motion m;
        for (int i = 0; i < 11; ++i)
        {
            auto read = [&](int frame) {
                const auto &v = motionKeys[clip][frame][i];
                return V{float(v[0]), float(v[1]), float(v[2])} * .0001f;
            };
            m.key[i] = read(j) * (j + 1 - at) + read(j + 1) * (at - j);
        }
        return m;
    }
    void mix(const Motion &other, float weight, bool upperOnly = false)
    {
        for (int i = 0; i < 11; i++)
        {
            if (upperOnly && !(i == 1 || i == 5 || i == 6 || i == 9 || i == 10))
                continue;
            key[i] = key[i] * (1 - weight) + other.key[i] * weight;
        }
    }
    static Motion body(const Journey &g)
    {
        const float v = g.vel.flat().len();
        float cycle = std::fmod(g.gait / (2 * pi), 1.f), idle = std::fmod(g.time * .4f, 1.f);
        float jog = Journey::ramp((v - 1.15f) / 2.1f), sprint = Journey::ramp((v - 3.25f) / 2.45f);
        Motion pose = sample(Idle_Loop, idle);
        // Narrow the default stance and unweight the trailing heel.
        for (int foot : {3, 7})
        {
            pose.key[foot].x *= .69f;
            pose.key[foot].y *= .54f;
        }
        Motion move = sample(Walk_Loop, cycle);
        move.mix(sample(Jog_Fwd_Loop, cycle), jog);
        move.mix(sample(Sprint_Loop, cycle), sprint);
        move.key[0].z = .712f + (move.key[0].z - .712f) * .56f;
        move.key[1].x *= .62f;
        move.key[1].y *= .68f;
        pose.mix(move, Journey::ramp(v / .85f));
        if (g.tired)
            pose.mix(sample(Crouch_Idle_Loop, idle), .27f * Journey::ramp(1 - v));
        if (g.cueTime > 0 &&
            (g.cue == One || g.cue == Trail || g.cue == Ready || g.cue == Bring || g.cue == Done))
        {
            float t = (1.6f - g.cueTime) / 1.12f;
            Clip clip = g.cue == Bring ? PickUp_Table : g.cue == One ? Interact : Spell_Simple_Shoot;
            pose.mix(sample(clip, t), Journey::ramp(t * 4) * Journey::ramp((1 - t) * 2.8f), true);
        }
        if (g.restMix > 0)
        {
            float t = Journey::ramp(g.restMix);
            pose.mix(sample(Crouch_Idle_Loop, idle), .63f * t);
            pose.key[1].x += .14f * t;
            for (int sign : {-1, 1})
            {
                int arm = sign < 0 ? 5 : 9;
                float reach = .09f * std::sin(g.time * 4.1f + sign);
                pose.key[arm] = pose.key[arm] * (1 - t) + V{.24f * sign, .76f, -.55f + reach} * t;
                pose.key[arm + 1] = pose.key[arm + 1] * (1 - t) + V{-.12f * sign, .92f, .28f + reach} * t;
            }
        }
        if (g.cueTime > 0 && (g.cue == Collected || g.cue == Dropping))
        {
            bool pickup = g.cue == Collected;
            float t = 1 - g.cueTime / (pickup ? 1.6f : .9f),
                  amount =
                      Journey::ramp(t * 5) * Journey::ramp((1 - t) * 2.7f) * (1 - Journey::ramp(v / 2.8f));
            if (pickup)
                pose.mix(sample(Crouch_Idle_Loop, idle), amount * .76f);
            pose.mix(sample(pickup ? PickUp_Table : Interact, t), amount, true);
        }
        if (g.air || g.landTime < .19f)
        {
            // Drive take-off, knee tuck and descent by vertical velocity, even on uneven ground.
            float rise = std::clamp((4.75f - (g.air ? g.vy : g.fallSpeed)) / 9.5f, 0.f, 1.f);
            Motion jump = sample(Jump_Start, .065f + .82f * rise);
            jump.mix(sample(Jump_Loop, idle), Journey::ramp((rise - .71f) * 4));
            // Bend and stagger the elbows for a running leap, keeping the leading knee high.
            float tuck = Journey::ramp(rise * 5) * Journey::ramp((1 - rise) * 2);
            jump.key[5] = jump.key[5] * (1 - .72f * tuck) + V{-.25f, .77f, -.48f} * (.72f * tuck);
            jump.key[6] = jump.key[6] * (1 - .85f * tuck) + V{.23f, .65f, .76f} * (.85f * tuck);
            jump.key[9] = jump.key[9] * (1 - .81f * tuck) + V{.32f, -.87f, -.42f} * (.81f * tuck);
            jump.key[10] = jump.key[10] * (1 - .77f * tuck) + V{.15f, .14f, -.94f} * (.77f * tuck);
            float leaving =
                g.air ? Journey::ramp(g.airTime / .115f)
                      : Journey::ramp(g.landingAirTime / .115f) * Journey::ramp(1 - g.landTime / .19f);
            pose.mix(jump, leaving);
        }
        if (!g.air && g.landTime < .36f)
        {
            float t = g.landTime / .36f;
            float blend = g.landing * Journey::ramp(t * 4) * Journey::ramp((1 - t) * 1.6f);
            pose.mix(sample(Jump_Land, t), blend * (.52f - .21f * jog));
        }
        return pose;
    }
};

struct Traveller
{
    std::array<Frame, 17> bones;
    std::array<V, 2> hands;
    std::array<float, 17 * 16> palette;
    void pose(const Journey &g)
    {
        auto motion = Motion::body(g);
        const auto &key = motion.key;
        float speed = g.vel.flat().len(), walk = Journey::ramp(speed / 2.8f);
        float glide = Journey::ramp(g.glideMix), climb = Journey::ramp(g.climbMix);
        float free = 1 - std::max(glide, climb);
        auto blend = [](V a, V b, float t) { return a * (1 - t) + b * t; };
        Frame base{right(g.body), front(g.body), up, g.player};
        V offset = blend(key[0], {0, 0, .72f}, glide);
        offset =
            blend(offset, {.043f * std::sin(g.gait), -.06f, .683f + .017f * std::sin(2 * g.gait)}, climb);
        V angle = blend(key[1], {.12f, 0, 0}, glide);
        angle = blend(angle, {.145f, .145f * std::sin(g.gait), .1f * std::cos(g.gait)}, climb);
        V hipAngle = key[2] * free;
        float bank = g.turnLean * (walk * .16f + glide * .12f);
        Frame waist = base.moved(offset);
        bones[2] = waist.turn(hipAngle.y).roll(hipAngle.z).lean(hipAngle.x);
        auto &chest = bones[0];
        float tilt = angle.x + .106f * g.push * free;
        chest = waist.turn(angle.y).lean(tilt).roll(angle.z - bank);
        float glance = (1 - walk) * .19f * std::sin(g.time * 1.46f) * std::sin(g.time * .69f);
        bones[1] = chest.moved({0, .004f, .268f})
                       .roll(-angle.z * .85f + bank * .45f)
                       .lean(-tilt * .78f - .047f + .041f * std::sin(2 * g.time))
                       .turn(-.77f * angle.y + glance + .17f * g.turnLean);
        bones[15] = bones[1]
                        .moved({0, -.105f, .166f})
                        .lean(.49f * walk + .25f * glide + .085f * std::sin(5 * g.time + g.gait))
                        .roll(-.26f * g.turnLean + .14f * std::sin(4 * g.time))
                        .moved({0, .105f, -.166f});
        bones[16] = chest;
        for (int sign : {-1, 1})
        {
            int k = sign < 0 ? 3 : 9, j = sign < 0 ? 3 : 7;
            float phase = sign * std::sin(g.gait);
            V ankle = key[j];
            float toe = key[j + 1].x, yaw = key[j + 1].y;
            if (!g.air)
            {
                // Keep heel and toe clear of the contact plane during foot roll.
                float clearance =
                    std::max(.124f * std::sin(toe), -.044f * std::sin(toe)) + .073f * std::cos(toe);
                ankle.z = std::max(clearance, ankle.z - .008f);
            }
            ankle = blend(ankle,
                          {.096f * sign, -.23f + .087f * sign + .038f * std::sin(g.time * 4 + sign),
                           .185f + .068f * sign + .024f * std::sin(g.time * 3)},
                          glide);
            ankle = blend(
                ankle,
                {.135f * sign, .112f - .06f * std::max(0.f, sign * std::cos(g.gait)), .23f - .175f * phase},
                climb);
            toe = free * toe + .58f * glide + .11f * climb;
            V hip = bones[2].transform({.061f * sign, 0, -.006f});
            V foot = base.transform(ankle);
            if (!g.air && std::abs(ground(g.player.x, g.player.y) - g.player.z) < .04f)
            {
                foot.z += std::clamp(ground(foot.x, foot.y) - g.player.z, -.144f, .144f);
                float grade = ground(foot.x + base.y.x * .1f, foot.y + base.y.y * .1f) -
                              ground(foot.x - base.y.x * .05f, foot.y - base.y.y * .05f);
                toe -= std::clamp(grade / .15f, -.42f, .42f) * Journey::ramp((.205f - ankle.z) / .12f);
            }
            V span = foot - hip;
            V pole = base.y + base.x * sign * (.08f + .62f * climb);
            V bend = pole - span.unit() * span.unit().dot(pole);
            float arc = std::sqrt(std::max(.00032f, .331f * .331f - .25f * span.dot(span)));
            V knee = (hip + foot) * .5f + bend.unit() * arc;
            bones[k] = Frame::link(hip, knee, base.x);
            bones[k + 1] = Frame::link(knee, foot, base.x);
            bones[k].z = (hip - knee) * (1.f / .33f);
            bones[k + 1].z = (knee - foot) * (1.f / .332f);
            bones[k + 2] = Frame{base.x, base.y, up, foot}.turn(free * yaw + .065f * sign).lean(toe);
            V shoulder = chest.transform({.121f * sign, 0, .19f});
            auto axis = [&](V v) { return base.x * v.x + base.y * v.y + up * v.z; };
            V upper = axis(key[j + 2]).unit(), fore = axis(key[j + 3]).unit();
            if (sign > 0 && g.world.cast > 0 && !g.climbing && !g.glide && g.carryMix < .1f)
            {
                float strength = std::sin(pi * g.world.cast / .28f);
                V aim = front(g.yaw);
                upper = blend(upper, (aim + base.x * .24f - up * .13f).unit(), strength).unit();
                fore = blend(fore, (aim + up * .26f).unit(), strength).unit();
            }
            float hold = sign > 0 ? Journey::ramp(g.carryMix) * free : 0;
            float weight = std::max({climb, glide, hold});
            if (weight > 0)
            {
                V target;
                if (glide >= std::max(climb, hold))
                    target = shoulder + base.x * (sign * .189f) + up * (.371f + .025f * sign * bank) +
                             base.y * .035f;
                else if (climb >= hold)
                    target = shoulder + base.y * (.22f - .074f * std::max(0.f, sign * std::cos(g.gait))) +
                             up * (.118f + .232f * phase);
                else
                    target = g.gripTarget();
                V delta = target - shoulder;
                V direction = delta.len() < .0001f ? base.y : delta.unit();
                float reach = std::clamp(delta.len(), .12f, .41f);
                V hint = base.x * (.33f * sign) - base.y * .55f - up * .79f;
                if (std::abs(hint.unit().dot(direction)) > .995f)
                    hint = base.x * sign;
                float length = (reach * reach + .215f * .215f - .196f * .196f) / (2 * reach);
                V centre =
                    direction * length + (hint - direction * hint.dot(direction)).unit() *
                                             std::sqrt(std::max(.00001f, .215f * .215f - length * length));
                auto swing = [&](V start, V end) {
                    // A curved arc passes in front of the chest, even between opposite directions.
                    V arc = (base.y + base.x * (.75f * sign)).unit();
                    float offset = std::max(0.f, -start.dot(end) - .25f) * std::sin(pi * weight);
                    return (blend(start, end, weight) + arc * offset).unit();
                };
                upper = swing(upper, centre.unit());
                fore = swing(fore, (direction * reach - centre).unit());
            }
            V elbow = shoulder + upper * .215f;
            V wrist = elbow + fore * .196f;
            bones[k + 3] = Frame::link(shoulder, elbow, base.x);
            bones[k + 4] = Frame::link(elbow, wrist, base.x);
            bones[k + 5] = bones[k + 4].moved({0, 0, -.196f});
            hands[sign > 0] = bones[k + 5].transform({0, 0, -.049f});
        }
        for (size_t i = 0; i < bones.size(); ++i)
            bones[i].matrix(palette.data() + 16 * i);
    }
};
} // namespace valley
