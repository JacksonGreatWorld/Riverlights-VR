// Included after V and Input, in namespace valley. Distances are in metres.
struct Contract
{
    const char *title;
    int kind, x, y;
};
struct Region
{
    const char *name, *hall;
    int tier;
    const char *stages;
    std::array<Contract, 6> jobs;
};
#include "Regions.h"
struct Expedition
{
    enum Kind
    {
        Seed,
        Hunt,
        Inscribe,
        JumpRing,
        Sprint,
        Flower,
        Crystal,
        Guard,
        Sequence,
        SkySteps,
        Dial,
        Prism,
        Sanctuary
    };
    static constexpr int count = 20, fieldCount = 100, entries = fieldCount + count;
    static int shrine(int z)
    {
        return fieldCount + z;
    }
    static int stage(int z, int n)
    {
        switch (regions[z].stages[n])
        {
        case 'S':
            return Sequence;
        case 'J':
            return SkySteps;
        case 'D':
            return Dial;
        case 'P':
            return Prism;
        case 'W':
            return Sanctuary;
        default:
            throw std::runtime_error("unknown shrine action");
        }
    }
    static constexpr const char *spells[] = {"日焰环", "寒露杖", "雷鸣书"};
    static constexpr const char *prompt[] = {"走近光种收集",
                                             "右扳机施法驱散雾灵",
                                             "靠近石碑按 A 铭刻",
                                             "在风环内捏左握把跳跃",
                                             "按 A 起跑，再按住 B 穿过三道门",
                                             "靠近星花按 A 采集",
                                             "X 换同色法术，右扳机净化棱晶",
                                             "保护火种，驱散两波雾灵",
                                             "依次靠近金柱按 A",
                                             "逐个跳跃穿过金环",
                                             "指针进入金弧时按 A",
                                             "用同色法术净化棱晶",
                                             "驱散守卫，避开红色预警圈"};
    struct Foe
    {
        V pos{}, mark{};
        int hp = 0;
        float warn = 0, slow = 0, cool = 0, flash = 0;
    };
    struct Bolt
    {
        V pos{}, aim{};
        float age = 0;
        int id = -1, element = 0;
    };
    std::array<Foe, 5> foes{};
    std::array<Bolt, 10> bolts{};
    std::array<unsigned char, entries> progress{};
    int region = 7, select = 7, spell = 0, life = 5, quest = 35, wave = 0, revision = 0, ember = 3;
    bool map = false, stickLatch = false, inside = false;
    float elapsed = 0, cool = 0, banner = 0, race = 0, invulnerable = 0, cast = 0, transition = 0;
    const char *message = "";
    V exitPoint{};

    static int sector(V p)
    {
        return std::clamp(int((p.x + 450) / 200), 0, 4) + 5 * std::clamp(int((p.y + 200) / 250), 0, 3);
    }
    static const Contract &job(int id)
    {
        return id < fieldCount ? regions[id / 5].jobs[id % 5] : regions[id - fieldCount].jobs[5];
    }
    static V anchor(int id)
    {
        auto q = job(id);
        return floorAt(float(q.x), float(q.y));
    }
    static V altar(int zone)
    {
        return anchor(shrine(zone));
    }
    static float deck(int zone)
    {
        return altar(zone).z + 48.f;
    }
    static int goal(int id)
    {
        if (id >= fieldCount)
            return int(std::strlen(regions[id - fieldCount].stages));
        int tier = regions[id / 5].tier;
        switch (job(id).kind)
        {
        case Inscribe:
            return 1;
        case Sprint:
            return 3;
        case Hunt:
            return 2 + tier / 2;
        case Guard:
            return 4;
        case JumpRing:
            return 1 + tier / 2;
        default:
            return 2 + tier % 3;
        }
    }
    int cleared() const
    {
        int n = 0;
        for (int i = 0; i < fieldCount; i++)
            n += progress[i] >= goal(i);
        return n;
    }
    int seals() const
    {
        int n = 0;
        for (int i = fieldCount; i < entries; i++)
            n += progress[i] >= goal(i);
        return n;
    }
    int next(int z) const
    {
        for (int j = 5 * z; j < 5 * z + 5; j++)
            if (progress[j] < goal(j))
                return j;
        int id = shrine(z);
        return progress[id] < goal(id) ? id : -1;
    }
    int kind() const
    {
        if (quest < 0)
            return -1;
        if (inside && quest >= fieldCount)
            return stage(region, std::min(done(), goal(quest) - 1));
        return job(quest).kind;
    }
    int done() const
    {
        return quest < 0 ? 0 : progress[quest];
    }
    bool combat() const
    {
        return kind() == Hunt || kind() == Guard || (inside && kind() == Sanctuary);
    }
    bool crystals() const
    {
        return kind() == Crystal || (inside && kind() == Prism);
    }
    int element() const
    {
        return (region + done() * (region % 2 ? 2 : 1)) % 3;
    }
    static float arrivalYaw(int zone, V at)
    {
        V d = altar(zone) - at;
        return zone == 7 ? 0 : std::atan2(d.x, d.y);
    }
    static V arrival(int zone)
    {
        if (zone == 7)
            return points[0];
        V a = altar(zone);
        float off = (zone % 3 - 1) * 5.f;
        V landing = floorAt(a.x + off, a.y - 10);
        return landing.z > 0 && std::abs(landing.z - a.z) < 3 ? landing : floorAt(a.x, a.y - 7);
    }
    V center() const
    {
        V c = anchor(quest);
        if (inside)
            c.z = deck(region);
        return c;
    }
    V station(int n) const
    {
        V c = center();
        if (inside)
        {
            const int tier = regions[region].tier;
            if (kind() == Dial)
                return c;
            if (stage(region, n) == Sequence)
            {
                int index = (n * (tier % 2 ? 3 : 5) + region) % 8;
                return c + front(index * pi / 4) * float(4 + tier);
            }
            if (stage(region, n) == SkySteps)
                return c +
                       V{(n % 2 ? 1.f : -1.f) * (1.3f + .31f * tier), -6 + 12.f * n / (goal(quest) - 1), 0};
            return c + front((region * .42f + n * 2.4f)) * float(3 + tier);
        }
        if (kind() == Sprint)
            return floorAt(c.x + (n % 2 ? 2.f : -2.f), c.y + 5 * (n + 1));
        if (kind() == Inscribe || combat() || n == 0)
            return c;
        V p = c + front(2.4f * n + region) * float(2 + n);
        return floorAt(p.x, p.y);
    }
    float needle() const
    {
        return std::remainder(elapsed * (1.46f + .32f * regions[region].tier) - done() * 1.89f, 2 * pi);
    }
    float tolerance() const
    {
        return .71f - .06f * regions[region].tier;
    }
    V target() const
    {
        if (quest < 0)
            return altar(region);
        if (!inside && quest >= fieldCount)
            return center();
        if ((kind() == Sprint && race <= 0) || combat() || done() >= goal(quest))
            return center();
        return station(done());
    }
    void show(const char *s, float seconds = 1.7f)
    {
        message = s;
        banner = seconds;
    }
    void choose(int id)
    {
        quest = id;
        ember = 3;
        foes = {};
        bolts = {};
        wave = 0;
        race = 0;
        elapsed = 0;
        cool = 0;
        cast = 0;
        if (id < 0)
            return;
        if ((kind() == Sprint || kind() == Guard) && done() < goal(id))
            progress[id] = 0;
    }
    void enterZone(int z)
    {
        region = select = z;
        inside = map = false;
        choose(next(z));
        life = 5;
        invulnerable = 1;
        show(regions[z].name);
        revision++;
    }
    void spawn()
    {
        if (!combat() || done() >= goal(quest))
            return;
        int amount = kind() == Hunt ? goal(quest) : kind() == Guard ? 2 : 2 + regions[region].tier / 2;
        amount = std::min(amount, goal(quest) - done());
        if (inside)
        {
            // Never spawn enemies from a later wave on top of a puzzle.
            for (int j = 1; j < amount; j++)
                if (stage(region, done() + j) != Sanctuary)
                {
                    amount = j;
                    break;
                }
        }
        for (int i = 0; i < amount; i++)
        {
            V p = center() + front(2 * pi * i / amount + wave * .75f + .34f) * (inside ? 6.f : 3.4f);
            if (!inside)
                p = floorAt(p.x, p.y);
            foes[i] = {p, {}, 2 + regions[region].tier / 2, 0, 0, 2.4f + i * .64f, 0};
        }
        ++wave;
    }
    template <class Game> void clearOne(Game &g)
    {
        if (quest < 0 || done() >= goal(quest))
            return;
        int was = kind();
        progress[quest]++;
        revision++;
        g.chime = 3;
        if (inside && (done() == goal(quest) || kind() != was))
        {
            foes = {};
            bolts = {};
            cool = 0;
            elapsed = 0;
            wave = 0;
            life = 5;
        }
        if (done() != goal(quest))
            return;
        g.chime = 6;
        life = 5;
        show(cleared() == fieldCount && seals() == count ? "百项旅程完成 · 黎明重临"
             : inside                                    ? "获得圣印 · 按 A 离开"
                                                         : "任务完成 · 体力恢复",
             2.5f);
        g.energy = 1;
        g.tired = false;
        if (!inside)
        {
            if (g.player.z > 0)
                g.save = floorAt(g.player.x, g.player.y);
            choose(next(region));
        }
    }
    void strike(int i, int strength)
    {
        Foe &e = foes[i];
        if (e.hp > 0)
        {
            e.hp = std::max(0, e.hp - strength);
            e.flash = .18f;
            if (kind() == Guard)
                e.warn = 0;
        }
    }
    int lock(V player, float yaw) const
    {
        int best = -1;
        float score = 0;
        for (int i = 0; i < 5; i++)
        {
            if (!foes[i].hp)
                continue;
            V delta = (foes[i].pos - player).flat();
            float d = delta.len();
            float w = (d < 2 ? 1.2f : front(yaw).dot(delta.unit())) - .009f * d;
            if (d < 28 && w > .38f && w > score)
            {
                best = i;
                score = w;
            }
        }
        return best;
    }
    template <class Game> void fire(Game &g)
    {
        if (cool > 0)
            return;
        int id = lock(g.player, g.yaw);
        V origin = g.player + up * 1.06f + right(g.yaw) * .24f;
        V aim = origin + front(g.yaw) * 22;
        if (id >= 0)
            aim = foes[id].pos + up * 1.02f;
        else if (crystals() && (inside || quest < fieldCount) && done() < goal(quest))
        {
            V crystal = target() + up * 1.3f;
            V delta = (crystal - origin).flat();
            if (delta.len() < 25 && (delta.len() < 3 || delta.unit().dot(front(g.yaw)) > .48f))
            {
                id = 5;
                aim = crystal;
            }
        }
        constexpr float delay[] = {.35f, .52f, .78f};
        cool = delay[spell];
        cast = .28f;
        g.chime = 2;
        for (auto &b : bolts)
            if (b.age <= 0)
            {
                b = {origin, aim, .001f, id, spell};
                break;
            }
    }
    template <class Game> void projectiles(Game &g, float dt)
    {
        for (auto &b : bolts)
        {
            if (!b.age)
                continue;
            b.age += dt;
            if (b.id >= 0 && b.id < 5)
                b.aim = foes[b.id].pos + up * 1.02f;
            V gap = b.aim - b.pos;
            float step = (b.element == 2 ? 41.f : 25.f) * dt;
            if (gap.len() > step + .15f && b.age < 1.55f)
            {
                b.pos = b.pos + gap.unit() * step;
                continue;
            }
            b.age = 0;
            if (b.id == 5 && crystals() && done() < goal(quest) &&
                (b.aim - target() - up * 1.3f).len() < .45f)
            {
                if (element() == b.element)
                    clearOne(g);
                else
                    show("颜色不符 · 按 X 更换法术");
                return;
            }
            if (b.id < 0 || b.id >= 5 || !foes[b.id].hp)
                continue;
            int before = 0, after = 0;
            for (auto &e : foes)
                before += e.hp > 0;
            strike(b.id, b.element == 0 ? 2 : 1);
            if (b.element == 1)
                foes[b.id].slow = 3.6f;
            if (b.element == 2)
            {
                for (int i = 0; i < 5; i++)
                    if (i != b.id && (foes[i].pos - foes[b.id].pos).len() < 8)
                        strike(i, 1);
            }
            for (auto &e : foes)
                after += e.hp > 0;
            g.chime = 4;
            for (int j = after; j < before; j++)
                clearOne(g);
            return;
        }
    }
    template <class Game> void battle(Game &g, float dt)
    {
        bool living = false;
        for (auto &e : foes)
        {
            if (e.hp <= 0)
                continue;
            living = true;
            e.slow = std::max(0.f, e.slow - dt);
            e.flash = std::max(0.f, e.flash - dt);
            float speed = e.slow > 0 ? .22f : 1.f;
            if (e.warn > 0)
            {
                e.warn = std::max(0.f, e.warn - dt * speed);
                if (e.warn == 0 && kind() == Guard)
                {
                    if (--ember == 0)
                    {
                        choose(quest);
                        show("火种熄灭 · 重新守护");
                        revision++;
                        return;
                    }
                    show("火种受损 · 击中雾灵可打断", 1.2f);
                    continue;
                }
                if (e.warn == 0 && invulnerable <= 0 && (g.player - e.mark).flat().len() < 1.38f &&
                    g.player.z - e.mark.z < .92f)
                {
                    invulnerable = 1.25f;
                    g.chime = 1;
                    if (--life == 0)
                    {
                        life = 5;
                        g.player = g.focus = inside ? center() - front(0) * 8 : g.save;
                        g.vel = {};
                        g.vy = 0;
                        g.cam = g.player - front(g.yaw) * 3.2f + up * 2.08f;
                        choose(quest);
                        show("星火重燃 · 重新挑战");
                        return;
                    }
                    show("避开红圈 · 捏左握把跳跃", 1.1f);
                }
                continue;
            }
            V defend = kind() == Guard ? center() : g.player;
            V d = (defend - e.pos).flat();
            float distance = d.len();
            e.cool -= speed * dt;
            if (e.cool <= 0 && distance < 9)
            {
                e.warn = 1.22f;
                e.cool = kind() == Guard ? 4.5f : 2.75f;
                e.mark = defend;
                e.mark.z = inside ? deck(region) : ground(e.mark.x, e.mark.y);
            }
            else if (distance > 2.6f && distance < 25)
            {
                V moved = e.pos + d.unit() * (dt * speed * (1.34f + regions[region].tier * .18f));
                if ((moved - center()).flat().len() < (inside ? 10.f : 13.f))
                    e.pos = moved;
            }
            if (!inside)
                e.pos.z = ground(e.pos.x, e.pos.y);
        }
        if (!living)
            spawn();
    }
    template <class Game> void relocate(Game &g, V p)
    {
        g.player = g.focus = p;
        g.cam = p - front(0) * 3.2f + up * 2.08f;
        g.vel = {};
        g.yaw = g.body = 0;
        g.vy = g.wind = 0;
        g.air = g.glide = g.sailToggle = g.climbing = g.resting = g.cooking = g.suppressHold = false;
        g.armed = true;
        g.flipped = false;
        g.gait = g.landing = g.airTime = g.turnLean = g.push = g.restTime = 0;
        g.carryMix = g.climbMix = g.glideMix = g.restMix = 0;
        g.trial.Release();
        g.energy = 1;
        g.tired = false;
        g.camArm = 3.2f;
        g.cueTime = 0;
        g.chime = 5;
        transition = .38f;
    }
    template <class Game> void leave(Game &g)
    {
        inside = false;
        relocate(g, exitPoint);
        choose(next(region));
        g.save = exitPoint;
        show(regions[region].name);
        revision++;
    }
    // Called before physics. Navigation consumes input while a destination is being chosen.
    template <class Game> bool step(Game &g, Input &in, float dt)
    {
        transition = std::max(0.f, transition - dt);
        bool use = in.use && !g.prev.use;
        if (!in.home && g.prev.home && g.homeHeld < .8f && !inside)
        {
            map = !map;
            select = region;
            stickLatch = true;
            g.homeHeld = 0;
            if (!map)
                return true;
        }
        if (map)
        {
            if (std::hypot(in.x, in.y) < .3f)
                stickLatch = false;
            if (!stickLatch && std::max(std::abs(in.x), std::abs(in.y)) > .61f)
            {
                stickLatch = true;
                if (std::abs(in.x) > std::abs(in.y))
                    select = select / 5 * 5 + std::clamp(select % 5 + (in.x > 0 ? 1 : -1), 0, 4);
                else
                    select = select % 5 + 5 * std::clamp(select / 5 + (in.y > 0 ? 1 : -1), 0, 3);
            }
            if (use)
            {
                enterZone(select);
                relocate(g, arrival(region));
                g.save = g.player;
                g.yaw = g.body = arrivalYaw(region, g.player);
                g.cam = g.player - front(g.yaw) * 3.2f + up * 2.08f;
            }
            return true;
        }
        if (inside && ((in.home && g.homeHeld + dt >= .8f) ||
                       (use && (done() >= goal(quest) ||
                                (g.player - (center() - front(0) * 9.5f)).flat().len() < 1.42f))))
        {
            leave(g);
            g.homeHeld = .81f;
            return true;
        }
        if (!inside && sector(g.player) != region)
        {
            enterZone(sector(g.player));
            if (!g.air && g.player.z > 0)
                g.save = floorAt(g.player.x, g.player.y);
            else
                g.save = arrival(region);
        }
        if (use && !inside && !g.air && g.near(altar(region), 2.65f))
        {
            inside = true;
            exitPoint = floorAt(g.player.x, g.player.y);
            choose(shrine(region));
            relocate(g, center() - front(0) * 7.2f);
            show(regions[region].hall);
            return true;
        }
        elapsed += dt;
        banner = std::max(0.f, banner - dt);
        cool = std::max(0.f, cool - dt);
        cast = std::max(0.f, cast - dt);
        invulnerable = std::max(0.f, invulnerable - dt);
        if (in.change && !g.prev.change)
        {
            spell = (spell + 1) % 3;
            show(spells[spell]);
            revision++;
        }
        if (quest < 0 && !inside && next(region) >= 0)
            choose(next(region));
        if (quest >= 0 && (inside || quest < fieldCount) && done() < goal(quest))
        {
            V t = target();
            float d = (g.player - t).flat().len();
            bool touch = d < 1.85f && std::abs(t.z - g.player.z) < 2.f;
            if (combat())
            {
                if (d < (kind() == Guard ? 16 : 26))
                    battle(g, dt);
            }
            else if (kind() == Sprint)
            {
                if (race <= 0)
                {
                    if (use && touch)
                    {
                        race = 12;
                        show("疾行开始 · 连穿三门");
                        in.use = false;
                    }
                }
                else if ((race -= dt) <= 0)
                {
                    progress[quest] = 0;
                    show("时间已到 · 返回起点");
                }
                else if (touch)
                    clearOne(g);
            }
            else if (kind() == Dial && use)
            {
                if (std::abs(needle()) < tolerance())
                    clearOne(g);
                else
                    show("等金针进入亮弧再按 A", .9f);
                in.use = false;
            }
            else if (touch &&
                     (kind() == Seed ||
                      ((kind() == Sequence || kind() == Flower || kind() == Inscribe) && use) ||
                      ((kind() == SkySteps || kind() == JumpRing) && g.air && g.player.z > t.z + .32f)))
            {
                if (use)
                    in.use = false;
                clearOne(g);
            }
        }
        if (in.grab && (inside || (g.loose() < 0 && g.trial.Carry() < 0 && !g.near(points[1]) &&
                                   !g.near(points[2]) && !g.near(points[4], 3) && !g.near(tower(), 4))))
            fire(g);
        projectiles(g, dt);
        return false;
    }
};
