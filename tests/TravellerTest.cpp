#include "Traveller.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>

using namespace valley;
int main(int argc, char **argv)
{
    assert(argc == 2);
    std::string path(argv[1]);
    std::ifstream mesh(path.substr(0, path.find_last_of('/') + 1) + "traveller.bin", std::ios::binary);
    uint32_t header[3];
    mesh.read(reinterpret_cast<char *>(header), sizeof header);
    assert(mesh && !std::memcmp(header, "RLT1", 4));
    assert(header[1] > 10000 && header[1] < 60000 && header[2] % 3 == 0 && header[2] <= 240000);
    std::vector<int> joints;
    std::array<int, 17> used{};
    for (unsigned i = 0; i < header[1]; ++i)
    {
        float v[12];
        mesh.read(reinterpret_cast<char *>(v), sizeof v);
        for (float f : v)
            assert(std::isfinite(f));
        assert(v[11] >= 0 && v[11] < 17 && int(v[11]) == v[11]);
        ++used[int(v[11])];
        joints.push_back(int(v[11]));
    }
    for (int count : used)
        assert(count > 0);
    for (unsigned i = 0; i < header[2]; i += 3)
    {
        uint32_t t[3];
        mesh.read(reinterpret_cast<char *>(t), sizeof t);
        for (auto v : t)
            assert(v < header[1]);
        assert(joints[t[0]] == joints[t[1]] && joints[t[1]] == joints[t[2]]);
    }
    assert(mesh && mesh.peek() == EOF);
    Journey g;
    Traveller person;
    for (int mode = 0; mode < 7; mode++)
    {
        g.air = mode >= 3 && mode <= 5;
        g.climbing = mode == 4;
        g.glide = mode == 5;
        g.glideMix = g.glide ? 1.f : 0.f;
        g.climbMix = g.climbing ? 1.f : 0.f;
        g.carryMix = mode == 6 ? 1.f : 0.f;
        g.airTime = g.air ? .3f : 0.f;
        if (mode == 6)
        {
            g.trial.PickUp(0);
            g.prev.tracking = true;
        }
        for (int k = 0; k < 180; k++)
        {
            g.time = k / 60.f;
            g.body = g.gait = k * pi / 45;
            g.vel = front(g.body) * (mode == 0 ? 0.f : mode == 1 ? 2.5f : 5.7f);
            g.prev.hand = V{.4f * std::sin(g.time), .33f, .07f};
            person.pose(g);
            for (float f : person.palette)
                assert(std::isfinite(f));
            for (unsigned j = 0; j < person.bones.size(); ++j)
            {
                const auto &bone = person.bones[j];
                assert(person.palette[j * 16 + 15] == 1 && person.palette[j * 16 + 12] == bone.origin.x);
                assert(std::abs(bone.x.len() - 1) < .002f && std::abs(bone.y.len() - 1) < .002f);
                assert(bone.x.cross(bone.y).dot(bone.z) > .85f);
            }
            for (int leg : {3, 9})
            {
                for (int joint = 0; joint < 5; ++joint)
                {
                    if (joint == 2)
                        continue;
                    constexpr float lengths[] = {.33f, .332f, 0, .215f, .196f};
                    V end = person.bones[leg + joint].transform({0, 0, -lengths[joint]});
                    assert((end - person.bones[leg + joint + 1].origin).len() < .001f);
                }
                if (g.glide)
                    assert(person.hands[leg == 9].z > g.player.z + 1.24f);
            }
        }
    }
    // Check the full transitions, not just steady-state poses. The worst old
    // case was a discontinuity from the airborne arms to a sprint on impact.
    for (int scene = 0; scene < 7; scene++)
    {
        Journey motion;
        Traveller previous{};
        if (scene == 4)
            motion.solids.push_back({points[0].x, points[0].y + .9f, points[0].z - 1, .44f, points[0].z + 2});
        float maxTravel = 0, maxLand = 0;
        for (int tick = 0; tick < 450; tick++)
        {
            Input in;
            in.y = tick > 25 && tick < 390 ? (scene == 0 ? .52f : 1.f) : 0.f;
            in.sprint = scene >= 2;
            in.jump = (scene == 2 && tick == 120) || (scene == 3 && tick >= 120 && tick < 225);
            in.climb = scene == 4 && tick < 100;
            if (scene == 5)
            {
                in.x = std::sin(tick * .025f);
                in.y = std::cos(tick * .025f);
            }
            if (scene == 6)
            {
                if (tick == 100)
                    motion.trial.PickUp(0);
                if (tick == 250)
                    motion.trial.Release();
            }
            motion.step(in, 1 / 90.f);
            person.pose(motion);
            for (int j = 0; j < 17; j++)
            {
                const auto &bone = person.bones[j];
                assert(bone.x.cross(bone.y).dot(bone.z) > .85f && bone.z.len() < 1.25f);
                if (tick == 0)
                    continue;
                float delta = (bone.origin - previous.bones[j].origin).len();
                maxTravel = std::max(maxTravel, delta);
                if (motion.landTime < .19f && !motion.air && (j == 8 || j == 14))
                    maxLand = std::max(maxLand, delta);
            }
            previous = person;
        }
        assert(maxTravel < .21f);
        if (scene >= 2 && scene <= 4)
        {
            assert(maxLand > 0 && maxLand < .16f);
            printf("PASS: transition %d landing peak wrist travel at 90 Hz %.3f m\n", scene, maxLand);
        }
    }
    auto gesture = [](Hint hint) {
        Journey trial;
        trial.event(hint);
        trial.cueTime = 1.15f;
        Traveller hero;
        hero.pose(trial);
        return hero.hands[0] - trial.player;
    };
    assert((gesture(Trail) - gesture(Welcome)).len() > .29f);
    assert((gesture(One) - gesture(Welcome)).len() > .24f);
    assert((gesture(Bring) - gesture(Welcome)).len() > .24f);
    puts("PASS: 3150 transition frames and 3 interaction gestures");
    printf("PASS: traveller %u triangles, 17 joints, 1260 poses including carry, jump, climb and glide\n",
           header[2] / 3);
}
