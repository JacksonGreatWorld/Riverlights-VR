#pragma once
#include "RiverlightTrial.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <cstdint>
#include <cstring>
#include <stdexcept>
namespace valley
{
using namespace Riverlights;
constexpr float pi = 3.14159265f;
struct V
{
    float x = 0, y = 0, z = 0;
    V operator+(V b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    V operator-(V b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    V operator*(float t) const
    {
        return {x * t, y * t, z * t};
    }
    float dot(V b) const
    {
        return x * b.x + y * b.y + z * b.z;
    }
    V cross(V b) const
    {
        return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
    }
    float len() const
    {
        return std::sqrt(dot(*this));
    }
    V unit() const
    {
        return *this * (1 / std::max(.00001f, len()));
    }
    V flat() const
    {
        return {x, y, 0};
    }
};
#include "Points.h"
inline V front(float a)
{
    return {std::sin(a), std::cos(a), 0};
}
inline V right(float a)
{
    return {std::cos(a), -std::sin(a), 0};
}
constexpr V up{0, 0, 1};
inline float sq(float x)
{
    return x * x;
}
inline float river(float y)
{
    return 64 + 19 * std::sin(y * .019f) + 10 * std::sin(y * .043f + .3f);
}
// One immutable, centimetre-quantized grid is shared by terrain, footsteps and markers.
struct Elevation
{
    static inline std::vector<int16_t> z;
    static void load(const unsigned char *p, size_t n)
    {
        if (n != 501 * 501 * 2)
            throw std::runtime_error("height field");
        z.resize(501 * 501);
        std::memcpy(z.data(), p, n);
    }
    static float sample(float x, float y)
    {
        float a = std::clamp((x + 450) * .5f, 0.f, 500.f), b = std::clamp((y + 200) * .5f, 0.f, 500.f);
        int i = std::min(499, int(a)), j = std::min(499, int(b)), k = j * 501 + i;
        a -= i;
        b -= j;
        return .01f * (z[k] * (1 - std::max(a, b)) + z[k + 502] * std::min(a, b) +
                       z[k + 1] * std::max(0.f, a - b) + z[k + 501] * std::max(0.f, b - a));
    }
};
inline float ground(float x, float y)
{
    if (!Elevation::z.empty() && (x < -160 || x > 224 || y < -96 || y > 352))
        return Elevation::sample(x, y);
    auto rise = [](float t) { return 1 - std::exp(-t * t); };
    float d = x - river(y);
    float h =
        -3.3f + .7f * std::sin(y * .007f) + 25 * rise(d / 64) + 46 * rise(d / 150) +
        (3.5f * std::sin(x * .082f + y * .032f) + 2.6f * std::cos(x * .031f - y * .052f)) * rise(d / 38) +
        19 * std::exp(-sq((x - 142) / 63) - sq((y - 182) / 88)) +
        13 * std::exp(-sq((x + 112) / 47) - sq((y - 70) / 82));
    if (std::abs(x - points[4].x) < 3.7f && std::abs(y - 252) < 3.65f)
        h = std::max(h, points[4].z);
    return h;
}
inline V floorAt(float x, float y)
{
    return {x, y, ground(x, y)};
}
inline V wing(int i)
{
    return i ? floorAt(17, 203) : floorAt(21, 195);
}
inline V tower()
{
    return floorAt(104, 247);
}
struct Solid
{
    float x, y, bottom, r, top;
};
struct Input
{
    float x = 0, y = 0, turn = 0;
    bool jump = false, use = false, sprint = false, grab = false, climb = false, home = false;
    float turnY = 0;
    bool recenter = false;
    bool tracking = false, change = false;
    V hand{}; // Right grip in metres relative to the tracked head, in yaw space.
};
enum Hint
{
    Welcome,
    Camp,
    Find,
    Bring,
    One,
    Jump,
    Ready,
    Launch,
    Lift,
    Locked,
    Trail,
    Done,
    Grab,
    Respawn,
    Fly,
    Finish,
    Climb,
    Learn,
    Walk,
    Shake,
    Dropping,
    Gather,
    Collected,
    Rest,
    Roast,
    Toasting,
    Warm,
    Fed,
    Edge,
    Deploy,
    Sailing,
    Empty,
    CampGuide,
    Warming,
    HeldGlide,
    HintCount
};

// Close to the spawn, clear of the lamp and the route to the wing puzzle.
inline V orchard()
{
    return floorAt(29.25f, 161.6f);
}
inline V hearth()
{
    return floorAt(30.4f, 165.2f);
}
constexpr float ridgeStart = 32.8f, ridgeEnd = 40.6f, ridgeY = 162.45f, halfWidth = 1.26f;
inline float ridgeTop(float x, float y)
{
    return ground(ridgeStart, y) - .057f * (x - ridgeStart);
}
inline bool onRidge(float x, float y)
{
    return x >= ridgeStart && x <= ridgeEnd && std::abs(y - ridgeY) <= halfWidth;
}

struct Apple
{
    enum State
    {
        OnTree,
        Falling,
        Landed,
        Picked
    };
    State state = OnTree;
    V pos{}, speed{};
    float age = 0;
    static V branch(int i)
    {
        float a = 2 * pi * i / 10.f + .36f;
        return orchard() + front(a) * (1.28f + .21f * std::sin(i * 17.f)) +
               up * (2.16f + .32f * std::cos(i * 9.f) + .14f * std::sin(i * 5.f));
    }
    void release(int i)
    {
        pos = branch(i);
        speed = front(i * 2.4f) * .13f + V{.035f, 0, .14f};
        state = Falling;
        age = 0;
    }
    void step(float dt)
    {
        age += dt;
        if (state == Picked && age > 32)
            state = OnTree;
        if (state != Falling)
            return;
        speed.z -= 9.81f * dt;
        pos = pos + speed * dt;
        float floor = ground(pos.x, pos.y) + .112f;
        if (pos.z <= floor)
        {
            pos.z = floor;
            if (speed.z < -.89f && age < 1.24f)
            {
                speed.z *= -.237f;
                speed.x = .16f + .22f * speed.x;
                speed.y *= .43f;
            }
            else
            {
                state = Landed;
                speed = {};
                age = 0;
            }
        }
    }
};
#include "Expedition.h"
struct Journey
{
    Expedition world;
    std::vector<Solid> solids;
    V player = points[0], vel{}, save = player, focus = player, cam = player - front(0) * 3.2f + up * 2.08f;
    float yaw = 0, body = 0, time = 0, gait = 0, energy = 1, vy = 0, wind = 0;
    float cueTime = 0, camArm = 3.2f;
    bool air = false, glide = false, climbing = false, tired = false;
    bool armed = true, flipped = false;
    float homeHeld = 0;
    Input prev;
    Trial trial;
    Hint cue = Welcome;
    int chime = 0;
    std::array<Apple, 10> fruit{};
    int apples = 0;
    float shake = 0, warmth = 0, restTime = 0, restMix = 0;
    bool suppressHold = false;
    bool visitedTree = false, resting = false, cooking = false, sailToggle = false;
    bool byTree() const
    {
        return !air && near(orchard(), 2.22f);
    }
    bool byFire() const
    {
        return !air && near(hearth(), 1.94f);
    }
    bool onShelf() const
    {
        return !air && onRidge(player.x, player.y) && player.z >= ridgeTop(player.x, player.y) - .12f;
    }
    int ripe() const
    {
        // Prefer the branch facing the player.
        float best = 1e5f;
        int id = -1;
        for (int i = 0; i < int(fruit.size()); i++)
            if (fruit[i].state == Apple::OnTree)
            {
                float d = (Apple::branch(i) - player).flat().len();
                if (d < best)
                {
                    best = d;
                    id = i;
                }
            }
        return id;
    }
    int harvest() const
    {
        float best = 1.6f;
        int id = -1;
        for (int i = 0; i < int(fruit.size()); i++)
            if (fruit[i].state == Apple::Landed)
            {
                float d = (fruit[i].pos - player).len();
                if (d < best)
                {
                    best = d;
                    id = i;
                }
            }
        return id;
    }
    void dropApple()
    {
        int id = ripe();
        if (id < 0)
        {
            event(Empty);
            return;
        }
        shake = .67f;
        fruit[id].release(id);
        event(Dropping, 2);
        cueTime = .90f;
    }
    void campStep(Input in, float dt)
    {
        shake = std::max(0.f, shake - dt);
        warmth = std::max(0.f, warmth - dt);
        for (auto &a : fruit)
            a.step(dt);
        if (!air && near(orchard(), 2.39f) && !visitedTree)
        {
            visitedTree = true;
            dropApple();
        }
        if (resting && (!byFire() || std::hypot(in.x, in.y) > .21f || in.jump || in.climb))
        {
            resting = cooking = false;
            restTime = 0;
        }
        restMix = std::clamp(restMix + (resting ? dt : -dt) * 3.6f, 0.f, 1.f);
        if (!resting)
            return;
        restTime += dt;
        energy = std::min(1.f, energy + dt * .92f);
        if (restTime >= 2.f)
        {
            if (cooking)
                --apples;
            warmth = std::max(warmth, cooking ? 60.f : 25.f);
            energy = 1.f;
            event(cooking ? Fed : Warm, 4);
            resting = cooking = false;
            restTime = 0;
        }
    }
    bool campUse()
    {
        if (air || resting || trial.Carry() >= 0)
            return false;
        int i = harvest();
        if (i >= 0)
        {
            fruit[i].state = Apple::Picked;
            fruit[i].age = 0;
            ++apples;
            event(Collected, 3);
            return true;
        }
        if (byFire())
        {
            vel = {};
            resting = true;
            cooking = apples > 0;
            restTime = 0;
            cueTime = 0;
            chime = 1;
            return true;
        }
        if (byTree())
        {
            visitedTree = true;
            for (const auto &f : fruit)
                if (f.state == Apple::Falling)
                    return true;
            if (shake <= 0)
                dropApple();
            return true;
        }
        return false;
    }
    bool near(V v, float radius = 2.35f) const
    {
        return (player - v).flat().len() <= radius && std::abs(player.z - v.z) < 2.4f;
    }
    int loose() const
    {
        for (int i = 0; i < 2; i++)
            if (!trial.Attached(i) && near(wing(i), 1.95f))
                return i;
        return -1;
    }
    V gripTarget() const
    {
        V h = prev.hand;
        // Map a small movement of the real hand to the character's local work area.
        if (!prev.tracking)
            return player + up * 1.68f;
        return player + right(yaw) * std::clamp(h.x * 2.6f, -1.5f, 1.5f) +
               front(yaw) * std::clamp(h.y * 2.6f, .3f, 1.8f) +
               up * std::clamp(1.65f + h.z * 1.8f, .35f, 2.4f);
    }
    void event(Hint h, int note = 1)
    {
        cue = h;
        cueTime = 1.6f;
        chime = note;
    }
    Hint hint() const
    {
        if (trial.Finished() && near(tower(), 4))
            return Done;
        if (wind > 0)
            return Lift;
        if (climbing)
            return Climb;
        if (glide)
            return sailToggle ? Sailing : HeldGlide;
        if (air && vy <= 0 && !tired && player.z - ground(player.x, player.y) > .46f)
            return Deploy;
        if (resting)
            return cooking ? Toasting : Warming;
        if (!air && harvest() >= 0 && trial.Carry() < 0)
            return Gather;
        if (cueTime > 0 && !(byFire() && cue == Collected))
            return cue;
        if (trial.Carry() < 0 && byFire())
            return apples ? Roast : Rest;
        if (trial.Carry() < 0 && byTree())
        {
            for (const auto &f : fruit)
                if (f.state == Apple::Falling)
                    return Dropping;
            return ripe() >= 0 ? Shake : Empty;
        }
        if (onShelf())
            return Edge;
        if (near(points[0], 4.3f) && time > 3.f && int(time / 4) % 2)
            return CampGuide;
        if (trial.Finished())
            return Done;
        if (trial.IsLit(Site::Final) && near(tower(), 4))
            return Finish;
        if (near(points[4], 3))
            return trial.Count() == 3 ? Launch : Locked;
        if (trial.IsLit(Site::Final))
            return Fly;
        if (trial.Count() == 3)
            return Ready;
        if (trial.Carry() >= 0)
            return Bring;
        if (loose() != -1)
            return Grab;
        if (!trial.IsLit(Site::CampBell) && near(points[1]))
            return Camp;
        if (!trial.IsLit(Site::WillowBend) && near(points[2], 8))
            return Find;
        if (!trial.IsLit(Site::StoneLookout) && near(points[3], 6))
            return Jump;
        if (time < 7)
            return Welcome;
        if (time < 12)
            return Learn;
        return int(time / 6) % 2 ? Trail : Walk;
    }
    // The XR camera stays independent of the avatar's weight transfer.
    float airTime = 0, landTime = 1, landing = 0, glideMix = 0, climbMix = 0, carryMix = 0;
    float turnLean = 0, push = 0, landingAirTime = 0, fallSpeed = 0;
    static float ramp(float x)
    {
        x = std::clamp(x, 0.f, 1.f);
        return x * x * (3 - 2 * x);
    }
    void animate(float dt, float oldSpeed, float oldBody, bool wasAir, float impact)
    {
        const float v = vel.flat().len();
        if (!air)
        {
            // Full stride length grows with speed. Clip phases share right foot contact.
            float stride = 1.03f + 1.21f * ramp((v - 1.1f) / 2.15f) + .85f * ramp((v - 3.25f) / 2.45f);
            gait += (2 * pi * dt * v) / stride;
        }
        else if (climbing)
            gait += dt * 10.5f;
        gait = std::fmod(gait, 2 * pi);
        if (!air && wasAir && !(cue == Respawn && cueTime >= 1.59f))
        {
            landing = std::clamp(-impact * .19f, .16f, 1.f);
            landTime = 0;
            landingAirTime = airTime;
            fallSpeed = impact;
        }
        landTime += dt;
        airTime = air ? airTime + dt : 0;
        auto fade = [dt](float &value, bool on, float duration) {
            value = std::clamp(value + (on ? dt : -dt) / duration, 0.f, 1.f);
        };
        fade(glideMix, glide, .15f);
        fade(climbMix, climbing, .11f);
        fade(carryMix, trial.Carry() >= 0, .18f);
        float damping = 1 - std::exp(-dt * 11);
        turnLean +=
            damping * (std::clamp((body - oldBody) / std::max(.001f, dt) * .165f, -1.f, 1.f) - turnLean);
        push += damping * (std::clamp((v - oldSpeed) / std::max(.001f, dt) * .065f, -1.f, 1.f) - push);
    }
    void reset()
    {
        if (trial.Finished())
        {
            fruit = {};
            apples = 0;
            visitedTree = false;
            warmth = 0;
            trial = Trial{};
            save = points[0];
        }
        trial.Release();
        player = focus = save;
        vel = {};
        vy = wind = 0;
        energy = 1;
        glide = air = climbing = tired = false;
        resting = cooking = sailToggle = suppressHold = false;
        shake = restMix = restTime = 0;
        body = yaw = gait = 0;
        armed = true;
        flipped = false;
        airTime = landing = glideMix = climbMix = carryMix = turnLean = push = 0;
        landTime = 1;
        landingAirTime = fallSpeed = 0;
        camArm = 3.2f;
        event(Respawn);
    }
    void orbit(const Input &in, float dt)
    {
        // Horizontal rotation only. Leave pitch and roll entirely to the headset.
        float x = std::clamp(in.turn, -1.f, 1.f), y = std::clamp(in.turnY, -1.f, 1.f);
        if (x * x + y * y < .22f * .22f)
        {
            armed = true;
            flipped = false;
        }
        if (in.recenter && !prev.recenter)
        {
            yaw = std::remainder(body, 2 * pi);
            armed = false;
            flipped = true;
        }
        if (flipped)
            return;
        // A horizontal sweep through the bottom of the stick must never flip the view.
        if (std::abs(x) > .38f || y > .36f)
            armed = false;
        if (armed && y < -.79f && std::abs(x) < .32f)
        {
            yaw = std::remainder(yaw + pi, 2 * pi);
            armed = false;
            flipped = true;
            return;
        }
        float amount = std::clamp((std::abs(x) - .16f) / .84f, 0.f, 1.f);
        float rate = amount * (.28f + .72f * amount) * (150.f * pi / 180.f);
        yaw = std::remainder(yaw + std::copysign(rate * dt, x), 2 * pi);
    }
    void controls(Input in, float dt)
    {
        float held = homeHeld;
        homeHeld = in.home ? homeHeld + dt : 0;
        if (held < .8f && homeHeld >= .8f)
        {
            reset();
            return;
        }
        orbit(in, dt);
        if (in.jump && !prev.jump && air && !climbing && wind <= 0 && !tired && energy > 0)
        {
            sailToggle = !sailToggle;
            chime = sailToggle ? 3 : 1;
        }
        if (in.jump && !prev.jump && !air && !climbing)
        {
            vy = 4.75f;
            air = true;
            chime = 1;
        }
        if (world.inside)
            return;
        if (in.use && !prev.use && campUse())
            return;
        if (in.grab && !prev.grab && trial.PickUp(loose()))
        {
            event(Bring, 2);
            return;
        }
        if ((in.use && !prev.use) || (in.grab && !prev.grab))
        {
            if (near(points[1]) && trial.LightCamp())
            {
                save = floorAt(player.x, player.y);
                event(Trail, 3);
            }
            else if (near(points[2]) && trial.Assemble())
            {
                save = floorAt(player.x, player.y);
                event(trial.IsLit(Site::WillowBend) ? Trail : One, 3);
            }
            else if (near(points[4], 3))
            {
                if (trial.OpenWind())
                {
                    save = points[4];
                    wind = 8;
                    vy = 0;
                    air = true;
                    event(Lift, 5);
                }
                else
                    event(Locked, 1);
            }
            else if (near(tower(), 4) && trial.ReachTower())
                event(Done, 6);
        }
    }
    static bool blockedByTree(V probe)
    {
        V delta = probe - orchard();
        return delta.z > -.12f && delta.z < 4.12f && delta.flat().len() < (delta.z > 1.48f ? .69f : .4f);
    }
    void step(Input in, float dt)
    {
        dt = std::clamp(dt, 0.f, .05f);
        bool rawUse = in.use;
        if (world.step(*this, in, dt))
        {
            prev = in;
            return;
        }
        time += dt;
        cueTime -= dt;
        const bool wasAir = air;
        const float oldSpeed = vel.flat().len(), oldBody = body, impact = vy;
        controls(in, dt);
        if (!world.inside)
            campStep(in, dt);
        bool wasJump = prev.jump;
        prev = in;
        prev.use = rawUse;
        float len = std::hypot(in.x, in.y);
        V dir = (right(yaw) * in.x + front(yaw) * in.y).unit() * std::clamp((len - .16f) / .84f, 0.f, 1.f);
        bool sprint = in.sprint && len > .2f && !tired;
        if (!air || tired || energy <= 0 || wind > 0 || climbing)
            sailToggle = false;
        if (!in.jump)
            suppressHold = false;
        if (air && in.jump && !wasJump && !sailToggle && glide)
            suppressHold = true;
        glide = air &&
                (wind > 0 || ((sailToggle || (in.jump && !suppressHold)) && vy <= 0 && energy > 0 && !tired));
        float speed = glide ? 7.8f : sprint ? 5.7f : 3.25f;
        V target = dir * speed;
        if (glide && dir.len() < .01f)
            target = front(body) * 4.3f;
        if (resting)
            target = {};
        if (wind > 0)
        {
            // The current is in world space. No forced rotation or pitch of the headset.
            V delta = tower() - player;
            float next = std::min(1.f, 1.f - (wind - dt) / 8);
            float h = points[4].z + (tower().z - points[4].z) * next + 16 * std::sin(pi * next);
            vy = std::clamp((h - player.z) * 8.f, -8.f, 10.f);
            vel = V{std::clamp(delta.x * 1.75f, 0.f, 12.75f),
                    std::clamp(delta.y * .8f + dir.y * 4, -5.f, 5.f), 0};
            wind = std::max(0.f, wind - dt);
        }
        else
        {
            V diff = target - vel;
            float change = (air ? 9.f : len > .16f ? 13.f : 20.f) * dt;
            vel = vel + diff.unit() * std::min(change, diff.len());
            vy = std::max(glide ? -1.55f : -16.f, vy - dt * 10.5f);
        }
        V next = player + vel * dt;
        if (world.inside)
        {
            V c = world.center(), d = (next - c).flat();
            if (d.len() > 10.9f)
                next = c + d.unit() * 10.9f + up * (player.z - c.z);
        }
        climbing = false;
        if (!world.inside)
            for (const auto &c : solids)
            {
                if (player.z >= c.top - .05f || player.z + 1.25f < c.bottom)
                    continue;
                V delta = (next - V{c.x, c.y, 0}).flat();
                float d = delta.len();
                if (d > c.r + .23f)
                    continue;
                if (in.climb && !tired && wind <= 0 && dir.len() > .1f && dir.dot(delta) < 0)
                {
                    climbing = true;
                    vy = 2.4f;
                    air = true;
                    glide = false;
                    if (player.z > c.top - .15f)
                    {
                        vy = 2.3f;
                        vel = dir * 2.2f;
                    }
                }
                next = next + delta.unit() * (c.r + .23f - d);
            }
        if (climbing)
            sailToggle = false;
        // The tree and fire obstruct feet, without creating an invisible climbable wall.
        if (!world.inside)
            for (V base : {orchard(), hearth()})
            {
                V d = (next - base).flat();
                float radius = base.x == orchard().x ? .46f : .72f;
                if (d.len() < radius && player.z < base.z + (radius > .5f ? .65f : 2.2f))
                    next = next + (d.len() > .0001f ? d.unit() : front(0)) * (radius - d.len());
            }
        next.z += vy * dt;
        // A natural lip on the east side of the trail. Step off without jumping.
        if (!world.inside && onRidge(next.x, next.y) && player.z < ridgeTop(next.x, next.y) - .18f)
        {
            if (player.x > ridgeEnd)
                next.x = ridgeEnd + .002f;
            else if (player.y < ridgeY - halfWidth)
                next.y = ridgeY - halfWidth - .002f;
            else if (player.y > ridgeY + halfWidth)
                next.y = ridgeY + halfWidth + .002f;
        }
        float h = world.inside ? Expedition::deck(world.region) : ground(next.x, next.y);
        if (onRidge(next.x, next.y))
            h = std::max(h, ridgeTop(next.x, next.y));
        if (!world.inside)
            for (auto &c : solids)
                if (player.z >= c.top - .08f && sq(next.x - c.x) + sq(next.y - c.y) < sq(c.r + .21f))
                    h = std::max(h, c.top);
        if (wind <= 0 && (next.z <= h || (!air && next.z - h < .18f)))
        {
            next.z = h;
            vy = 0;
            air = glide = sailToggle = false;
        }
        else
        {
            air = true;
        }
        player = next;
        if (!world.inside && near(points[3] + V{0, -1.1f, 0}, 1.42f) && trial.TouchRing(air, player.z - h))
        {
            save = floorAt(points[3].x, points[3].y - 1.25f);
            event(trial.Count() == 3 ? Ready : Trail, 4);
        }
        if (!world.inside)
        {
            player.x = std::clamp(player.x, -450.f, 550.f);
            player.y = std::clamp(player.y, -200.f, 800.f);
            if (player.z < -1.9f + .7f * std::sin(player.y * .007f))
                reset();
        }
        float drain = wind > 0 ? 0 : climbing ? .19f : glide ? .085f : sprint ? .112f : air ? 0 : -.3f;
        if (drain > 0 && warmth > 0)
            drain *= .50f;
        energy = std::clamp(energy - drain * dt, 0.f, 1.f);
        if (energy <= 0)
            tired = true;
        if (energy > .28f)
            tired = false;
        if (resting)
        {
            V face = hearth() - player;
            body += std::remainder(std::atan2(face.x, face.y) - body, 2 * pi) * (1 - std::exp(-dt * 10));
        }
        else if (vel.len() > .08f)
            body += std::remainder(std::atan2(vel.x, vel.y) - body, 2 * pi) * (1 - std::exp(-dt * 13));
        animate(dt, oldSpeed, oldBody, wasAir, impact);
        V gap = player - focus;
        focus = focus + gap.flat() * (1 - std::exp(-dt * 13));
        if (!air || glide || climbing || std::abs(gap.z) > 1.27f)
            focus.z += gap.z * (1 - std::exp(-dt * 5));
        V pivot = focus + up * 2.08f;
        float arm = 3.2f;
        if (!world.inside)
            for (float d = .35f; d <= 3.2f; d += .16f)
            {
                V probe = pivot - front(yaw) * d;
                bool hit = ground(probe.x, probe.y) > probe.z - .16f ||
                           (onRidge(probe.x, probe.y) && ridgeTop(probe.x, probe.y) > probe.z - .16f) ||
                           blockedByTree(probe);
                for (const auto &c : solids)
                    if (probe.z < c.top && probe.z > c.bottom &&
                        sq(probe.x - c.x) + sq(probe.y - c.y) < sq(c.r + .14f))
                    {
                        hit = true;
                        break;
                    }
                if (hit)
                {
                    arm = std::max(.28f, d - .2f);
                    break;
                }
            }
        camArm = std::min(arm, camArm + dt * 3);
        cam = pivot - front(yaw) * camArm;
    }
};
} // namespace valley
