#include "SaveBook.h"
#include "PixelBudget.h"
#include <cassert>
#include <fstream>
#include <set>
#include <cstdio>
#include <filesystem>
#include <unistd.h>
using namespace valley;
using E = Expedition;
static void run(Journey g, int rate)
{
    auto &w = g.world;
    float dt = 1.f / rate;
    Input press, y, change, grip;
    press.use = y.home = change.change = grip.jump = true;
    auto tick = [&](Input input = {}) { g.step(input, dt); };
    auto map = [&](int z) {
        tick(y);
        tick();
        assert(w.map);
        for (int i = 0; i < 9 && w.select != z; i++)
        {
            Input in;
            if (w.select / 5 != z / 5)
                in.y = w.select / 5 < z / 5 ? 1 : -1;
            else
                in.x = w.select % 5 < z % 5 ? 1 : -1;
            tick(in);
            tick();
        }
        assert(w.select == z);
        tick(press);
        tick();
        assert(!w.map && w.region == z && E::sector(g.player) == z);
    };
    auto walk = [&](V target, float limit) {
        for (int i = 0; i < rate * 38; i++)
        {
            V d = (target - g.player).flat();
            if (d.len() < limit)
                return;
            Input go;
            go.x = right(g.yaw).dot(d.unit());
            go.y = front(g.yaw).dot(d.unit());
            go.sprint = true;
            if (i > rate * 14)
                go.climb = true;
            tick(go);
        }
        fprintf(stderr, "Stuck zone=%d id=%d kind=%d %.1f %.1f %.1f target %.1f %.1f %.1f\n", w.region + 1,
                w.quest + 1, w.kind(), g.player.x, g.player.y, g.player.z, target.x, target.y, target.z);
        assert(false);
    };
    std::set<std::string> names;
    for (int i = 0; i < E::entries; i++)
    {
        assert(names.insert(E::job(i).title).second);
        assert(E::sector(E::anchor(i)) == (i < 100 ? i / 5 : i - 100));
        assert(E::anchor(i).z > -1.f);
    }
    for (int z = 0; z < 20; z++)
    {
        map(z);
        for (int slot = 0; slot < 6; slot++)
        {
            int j = slot == 5 ? E::shrine(z) : z * 5 + slot;
            assert(w.quest == j);
            if (j >= 100)
            {
                walk(E::altar(z), 1.3f);
                for (int k = 0; k < rate; k++)
                    tick();
                tick(press);
                tick();
                if (!w.inside)
                    fprintf(stderr, "Portal %d player %.1f %.1f %.1f\n", j, g.player.x, g.player.y,
                            g.player.z);
                assert(w.inside);
            }
            int previous = w.cleared() + w.seals();
            for (int attempts = 0; w.progress[j] < E::goal(j) && attempts < 32; attempts++)
            {
                const int kind = w.kind();
                V target = w.target();
                int before = w.done();
                if (w.combat())
                {
                    if ((g.player - target).flat().len() > 13)
                        walk(target, 10);
                    for (int i = 0; i < rate * 24 && w.quest == j && w.combat() && w.progress[j] < E::goal(j);
                         i++)
                    {
                        Input attack;
                        for (const auto &enemy : w.foes)
                            if (enemy.hp > 0)
                            {
                                V v = enemy.pos - g.player;
                                float gap = std::remainder(std::atan2(v.x, v.y) - g.yaw, 2 * pi);
                                if (std::abs(gap) > .12f)
                                    attack.turn = std::clamp(gap * 2, -1.f, 1.f);
                                break;
                            }
                        if (w.spell != 0)
                            attack.change = !g.prev.change;
                        attack.grab = true;
                        tick(attack);
                    }
                }
                else if (kind == E::Dial)
                {
                    for (int i = 0; i < rate * 7 && std::abs(w.needle()) > w.tolerance() * .68f; i++)
                        tick();
                    tick(press);
                    tick();
                }
                else if (kind == E::Sprint)
                {
                    walk(target, .65f);
                    tick();
                    tick(press);
                    tick();
                    if (w.race <= 0)
                        fprintf(stderr, "race id=%d P %.2f %.2f %.2f goal %.2f %.2f %.2f air=%d\n", j + 1,
                                g.player.x, g.player.y, g.player.z, target.x, target.y, target.z, g.air);
                    assert(w.race > 0);
                    for (int n = 0; n < 3; n++)
                        walk(w.station(n), 1.15f);
                }
                else if (w.crystals())
                {
                    walk(target, .95f);
                    for (int k = 0; k < rate / 2; k++)
                        tick();
                    for (int k = 0; k < 3 && w.spell != w.element(); k++)
                    {
                        tick(change);
                        tick();
                    }
                    Input fire;
                    fire.grab = true;
                    for (int k = 0; k < rate * 2 && w.quest == j && w.done() == before; k++)
                        tick(fire);
                    tick();
                }
                else
                {
                    walk(target, .8f);
                    if (w.quest != j || w.done() != before)
                        continue;
                    for (int k = 0; k < rate / 2; k++)
                        tick();
                    if (kind == E::JumpRing || kind == E::SkySteps)
                    {
                        tick(grip);
                        for (int i = 0; i < rate; i++)
                            tick();
                    }
                    else if (kind != E::Seed)
                    {
                        tick(press);
                        tick();
                    }
                }
                if (w.quest == j && w.done() == before)
                {
                    fprintf(
                        stderr,
                        "No progress zone=%d id=%d kind=%d step=%d P %.1f %.1f %.1f goal %.1f %.1f %.1f\n",
                        z + 1, j + 1, kind, before, g.player.x, g.player.y, g.player.z, target.x, target.y,
                        target.z);
                    assert(false);
                }
            }
            assert(w.cleared() + w.seals() == previous + 1);
            if (w.inside)
            {
                tick();
                tick(press);
                tick();
                assert(!w.inside);
            }
        }
        assert(w.next(z) < 0 && w.seals() == z + 1);
        Journey copy;
        auto record = SaveBook::encode(w);
        assert(SaveBook::decode(record, copy) && copy.world.progress == w.progress && copy.world.region == z);
        record[12] ^= 1;
        assert(!SaveBook::decode(record, copy));
        printf("PASS zone %02d: %s %d/100 contracts, %d/20 seals at %d Hz\n", z + 1, regions[z].name,
               w.cleared(), w.seals(), rate);
    }
    assert(w.cleared() == 100 && w.seals() == 20);
}
static void regressions(Journey g)
{
    auto &w = g.world;
    std::set<std::string> patterns;
    for (int z = 0; z < 20; z++)
    {
        assert(patterns.insert(regions[z].stages).second);
        assert(E::sector(E::arrival(z)) == z);
        assert(E::arrival(z).z > -1);
        for (int n = 0; n < E::goal(E::shrine(z)); n++)
            assert(E::stage(z, n) >= E::Sequence);
    }
    Input change, fire, use, y;
    change.change = fire.grab = use.use = y.home = true;
    auto tick = [&](Input i = {}) { g.step(i, 1.f / 90); };
    tick(y);
    tick();
    assert(w.map);
    tick(y);
    tick();
    assert(!w.map);
    // Deliberately enter before the field quests, take one seal step, leave by holding Y.
    g.player = E::altar(7);
    tick(use);
    tick();
    assert(w.inside && w.quest == 107);
    g.player = w.target();
    Input jump;
    jump.jump = true;
    tick(jump);
    for (int i = 0; i < 100; i++)
        tick();
    assert(w.done() == 1);
    for (int i = 0; i < 85; i++)
        tick(y);
    tick();
    assert(!w.inside && !w.map && w.progress[107] == 1 && w.quest == 35);
    tick(use);
    tick();
    assert(w.inside && w.done() == 1);
    for (int i = 0; i < 85; i++)
        tick(y);
    tick();
    // A nearby enemy receives slow and the second enemy only takes damage from chain.
    w.choose(36);
    g.player = floorAt(31, 173);
    g.yaw = 0;
    w.foes[0].hp = w.foes[1].hp = 4;
    w.foes[0].pos = g.player + front(0) * 4;
    w.foes[1].pos = w.foes[0].pos + right(0) * 3;
    w.foes[0].cool = w.foes[1].cool = 10;
    tick(change);
    tick();
    tick(fire);
    for (int i = 0; i < 50; i++)
        tick();
    assert(w.spell == 1 && w.foes[0].slow > 2 && w.foes[0].hp == 3 && w.foes[1].hp == 4);
    tick(change);
    tick();
    tick(fire);
    for (int i = 0; i < 45; i++)
        tick();
    assert(w.spell == 2 && w.foes[0].hp == 2 && w.foes[1].hp == 3);
    const auto file =
        std::filesystem::temp_directory_path() / ("riverlights-" + std::to_string(getpid()) + ".page");
    assert(SaveBook::write(file.string(), w));
    Journey restored;
    assert(SaveBook::read(file.string(), restored));
    assert(restored.world.progress == w.progress && restored.world.spell == 2);
    {
        std::ofstream append(file, std::ios::app);
        append << "x";
    }
    assert(!SaveBook::read(file.string(), restored));
    std::filesystem::remove(file);
    // Ignore the first defence. After the third hit a fresh wave starts with full fire.
    w.enterZone(0);
    w.choose(2);
    w.relocate(g, w.center());
    assert(w.kind() == E::Guard);
    auto rev = w.revision;
    for (int i = 0; i < 90 * 14 && w.revision == rev; i++)
        tick();
    assert(w.revision > rev && w.ember == 3 && w.done() == 0);
    tick();
    w.foes[0].warn = .5f;
    w.strike(0, 1);
    assert(!w.foes[0].warn);
    // Walk a zone boundary and check the automatic region switch, no map action.
    w.relocate(g, floorAt(-250.15f, -100));
    Input go;
    go.x = 1;
    for (int i = 0; i < 90; i++)
        tick(go);
    assert(w.region == 1 && !w.map && !w.inside);
    puts("PASS: 20 shrine patterns, early entry, hold Y, resume, ice, chain, guard loss, interrupt, disk "
         "round trip, trailing junk, walking across regions");
}
int main(int argc, char **argv)
{
    assert(argc == 2);
    setbuf(stdout, nullptr);
    Journey g;
    std::ifstream stage(argv[1], std::ios::binary);
    unsigned header[3];
    stage.read((char *)header, 12);
    g.solids.resize(header[2]);
    stage.read((char *)g.solids.data(), header[2] * sizeof(Solid));
    assert(stage);
    auto root = std::string(argv[1]);
    root.resize(root.find_last_of('/') + 1);
    std::ifstream map(root + "heights.bin", std::ios::binary);
    std::vector<unsigned char> data{std::istreambuf_iterator<char>(map), {}};
    Elevation::load(data.data(), data.size());
    PixelBudget budget;
    assert(PixelBudget::scale(2160, 2000, 2160, 2200) == 1.f);
    assert(std::abs(PixelBudget::scale(2160, 2000, 4096, 4096) * 2160 - 3072) < .1f);
    for (int i = 0; i < 900; i++)
        budget.observe(2.f / 90, 1.f / 90);
    assert(budget.step == 5);
    for (int i = 0; i < 1350; i++)
        budget.observe(1.f / 90, 1.f / 90);
    assert(!budget.step);
    regressions(g);
    for (int rate : {36, 90})
        run(g, rate);
}
