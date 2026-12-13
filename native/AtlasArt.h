#pragma once
#include "Glyphs.h"
#include "Hints.h"
struct AtlasArt
{
    static constexpr V ink{.025f, .09f, .14f}, cream{1, .955f, .80f};
    static constexpr V colors[] = {{1, .30f, .055f}, {.15f, .91f, 1.f}, {.77f, .45f, 1}};
    static constexpr V accents[] = {
        {.24f, .94f, .78f}, {1, .67f, .13f}, {.35f, .68f, 1}, {.86f, .42f, 1}, {1, .37f, .17f}};
    static void monument(Art &a, Art &l, V c, int id, bool sealed, float time)
    {
        V color = sealed ? gold : accents[Expedition::job(Expedition::shrine(id)).kind - 8];
        V rock{.16f, .26f, .31f}, jade{.035f, .41f, .43f};
        int count = 4 + regions[id].tier;
        int family = Expedition::job(Expedition::shrine(id)).kind - 8;
        for (int k : {-1, 1})
        {
            V p = c + V{k * 2.43f, 0, 0};
            a.bar(p - up * 6, p + up * .28f, .64f, .58f, rock, 8);
            for (int j = 0; j < 3; ++j)
            {
                V b = p - up * (.38f + j * .26f);
                a.bar(b, b + up * .245f, .65f + .17f * j, .61f + .16f * j, rock, 8);
            }
            a.bar(p + up * .28f, p + up * 3.7f, .39f, .27f, jade, 8);
            for (int j = 0; j < count; ++j)
            {
                V at = p + up * (.61f + j * 2.9f / count);
                a.bar(at, at + up * .088f, .44f, .44f, brass, 8);
            }
            a.bar(p + up * 3.64f, p + up * 4.04f, .36f, .61f, rock);
            V crown = c + up * (4.35f + .44f * family);
            a.bar(p + up * 4.09f, crown, .32f, .19f, brass);
            V pier = p + V{k * 1.41f, 0, 0};
            a.bar(pier - up * 5, pier + up * 2, .61f, .21f, rock);
            a.bar(pier + up * 2, p + up * 3.38f, .19f, .29f, jade);
            l.gem(pier + up * 2.51f, .25f, color);
            if (family == 0 || family == 4)
            {
                a.bar(crown, p + V{1.22f * k, 0, 4.48f}, .27f, .12f, rock);
                a.bar(p + V{1.22f * k, 0, 4.48f}, p + V{2.24f * k, 0, 5.04f}, .15f, .025f, brass);
            }
            l.gem(p + up * 4.62f, .41f, color);
        }
        V mid = c + up * 2.04f;
        a.loop(mid, {1, 0, 0}, up, 2.06f, .19f, rock, 40);
        l.loop(mid, {1, 0, 0}, up, 1.88f, .046f, color, 44);
        for (int i = 0; i < 12; i++)
        {
            float phase = 2 * pi * i / 12 + time * .24f;
            l.gem(mid + V{1.61f * std::cos(phase), 0, 1.61f * std::sin(phase)}, i % 3 ? .064f : .133f, color);
        }
        V astral = c + up * (5.25f + .44f * family + .14f * std::sin(time));
        l.gem(astral, .42f, color);
        l.loop(astral, right(.25f * time), up, .76f, .027f, gold, 4 + family);
        for (int i = 0; i < 4 + family; i++)
        {
            float theta = (i + .5f) * pi / (4 + family);
            V petal{std::cos(theta), 0, std::sin(theta)};
            a.bar(mid + petal * 2.15f, mid + petal * 2.59f, .14f, .022f, jade, 5);
        }
    }
    static void sanctuary(const Journey &g, Art &a, Art &l)
    {
        auto &w = g.world;
        V c = w.center();
        int family = Expedition::job(w.quest).kind - 8;
        V edge = accents[family], stone{.20f, .30f, .365f}, tile{.14f, .215f, .28f};
        // Per-shrine floor inlay and horizon. Every entry shows its sequence as an arc of crystals.
        const int steps = Expedition::goal(w.quest);
        const V mood[] = {{.15f, .39f, .35f},
                          {.42f, .29f, .20f},
                          {.16f, .26f, .39f},
                          {.31f, .19f, .42f},
                          {.37f, .16f, .16f}};
        tile = mood[family] * .82f;
        stone = stone * .59f + mood[family] * .41f;
        for (int j = 0; j < steps; j++)
        {
            float phase = 1.87f * ((j + .5f) / steps - .5f);
            V mark = c + front(phase) * 10.49f + up * (3.64f + .42f * std::cos(phase * 3));
            V tone = accents[Expedition::stage(w.region, j) - 8];
            l.gem(mark, j == w.done() ? .39f : .21f, j < w.done() ? gold : tone);
            if (j == w.done())
                l.loop(mark, right(phase), up, .53f, .029f, gold, 12);
        }
        for (int i = 0; i < 5 + family; i++)
        {
            V axis = front((i + .5f) * 2 * pi / (5 + family)), r = axis.cross(up);
            V base = c + axis * 18.f;
            if (family == 1 || family == 2)
            {
                l.loop(base + up * 4, r, up, 3.29f, .055f, edge, 32);
                a.loop(base + up * 4, r, up, 3.57f, .21f, brass, 32);
            }
            else if (family == 0)
            {
                for (int side : {-1, 1})
                {
                    V branch = base + up * 3 + r * (3.4f * side);
                    a.bar(base - up * 2, branch, .62f, .27f, stone);
                    l.bar(branch, branch + up * 3, .24f, .022f, edge);
                }
            }
            else
            {
                a.bar(base - up * 4, base + up * 7, .85f, .62f, stone, 5);
                for (int sign : {-1, 1})
                {
                    V tip = base + up * 7 + r * (sign * 4.5f);
                    a.bar(base + up * 4, tip, .37f, .08f, brass);
                    l.gem(tip, .56f, edge);
                }
            }
        }
        // Suspended terraces, tiled radial floor, luminous inlay, stepped lintels.
        a.bar(c - up * 3, c - up * .018f, 9.2f, 12.65f, stone, 64);
        int columns = 8 + 2 * regions[w.region].tier;
        for (int i = 0; i < 48; i++)
        {
            V d = front(i * pi / 24), e = front((i + 1) * pi / 24);
            for (int j = 0; j < 6; j++)
            {
                float h = j * 2.05f, r = h + 2.045f;
                V tint = ((i + j) % 2 ? tile : stone) * (1.f - .048f * j);
                a.tri(c + d * h, c + d * r, c + e * r, tint);
                a.tri(c + d * h, c + e * r, c + e * h, tint);
            }
        }
        for (float r : {1.25f, 4.f, 8.25f, 11.25f, 12.11f})
            l.loop(c + up * .008f, {1, 0, 0}, {0, 1, 0}, r, .018f, r == 11.25f ? edge : brass, 64);
        for (int i = 0; i < columns; i++)
        {
            float phase = (i + .5f) * 2 * pi / columns;
            V axis = front(phase), root = c + axis * 12.1f;
            float h = 4.7f + .6f * family + 1.33f * std::cos(phase * (family + 2));
            a.bar(root - up * .6f, root + up * .49f, .8f, .69f, stone);
            a.bar(root + up * .45f, root + up * h, .48f, .29f, stone);
            a.bar(root + up * h, root + up * (h + .23f), .64f, .61f, brass);
            l.bar(root - axis * .47f + up * .8f, root - axis * .31f + up * (h - .32f), .036f, .031f, edge, 5);
            l.gem(root + up * (h + .86f + .17f * std::sin(g.time + phase)), .54f, edge);
            if (i % 2 == 0)
            {
                V end = c + front(phase + 2 * pi / columns) * 12.1f;
                a.bar(root + up * 3.25f, end + up * 3.25f, .24f, .24f, slate, 6);
            }
            V out = c + axis * (23.f + 5 * std::cos(phase * 7)) + up * (2.f + 5 * std::sin(phase * 4));
            a.bar(out - up * 6, out, .09f, 2.1f, stone, 6);
            a.bar(out, out + up * .26f, 2.1f, 2.15f, brass, 6);
            l.gem(out + up * 1.5f, .7f, edge);
        }
        V overhead = c + up * 10;
        for (int i = 0; i < 3; i++)
        {
            float t = .19f * g.time + i * 2.15f;
            l.loop(overhead, right(t), front(t) * .85f + up * .53f, 2.5f + i * .43f, .042f, edge, 48);
        }
        l.gem(overhead, 1.42f, gold);
        l.loop(c - front(0) * 9.5f + up * .03f, {1, 0, 0}, {0, 1, 0}, 1.18f, .044f, aqua);
        if (w.done() >= Expedition::goal(w.quest))
        {
            V reward = c + up * (1.85f + .2f * std::sin(g.time * 2));
            l.gem(reward, .78f, gold);
            l.loop(reward, right(g.time), up, .93f, .036f, aqua);
            return;
        }
        if (w.kind() == Expedition::Dial)
        {
            V disk = c + up * 2.2f;
            a.bar(c, disk, .28f, .18f, slate);
            a.loop(disk, {1, 0, 0}, up, 1.68f, .158f, brass, 48);
            auto arm = [&](float f) { return V{std::sin(f), 0, std::cos(f)}; };
            for (int i = -8; i < 8; i++)
                l.bar(disk + arm(i * w.tolerance() / 8) * 1.66f,
                      disk + arm((i + 1) * w.tolerance() / 8) * 1.66f, .16f, .16f, gold, 6);
            l.bar(disk, disk + arm(w.needle()) * 1.55f, .075f, .017f, aqua);
            l.gem(disk, .23f, gold);
        }
        if (w.kind() == Expedition::Sequence)
        {
            for (int i = 0; i < Expedition::goal(w.quest); i++)
            {
                if (Expedition::stage(w.region, i) != Expedition::Sequence)
                    continue;
                V mark = w.station(i);
                a.bar(mark, mark + up * 1.25f, .36f, .29f, stone, 6);
                l.gem(mark + up * 1.6f, i == w.done() ? .4f : .23f,
                      i < w.done()    ? aqua
                      : i == w.done() ? gold
                                      : slate);
            }
        }
    }
    static void objects(const Journey &g, Art &a, Art &l, V hand)
    {
        using E = Expedition;
        const auto &w = g.world;
        if (w.inside)
            sanctuary(g, a, l);
        else
            for (int j = 0; j < 20; j++)
            {
                V p = E::altar(j);
                if ((g.player - p).flat().len() < 145)
                    monument(a, l, p, j, w.progress[E::shrine(j)] >= E::goal(E::shrine(j)), g.time);
            }
        if (w.quest >= 0 && (w.inside || w.quest < E::fieldCount) && w.done() < E::goal(w.quest))
        {
            V p = w.target();
            float t = g.time;
            if (w.kind() != E::Dial && !w.combat())
            {
                l.loop(p + up * .09f, {1, 0, 0}, {0, 1, 0}, .91f, .026f, gold);
                l.gem(p + up * (2.42f + .12f * std::sin(2 * t)), .16f, gold);
            }
            switch (w.kind())
            {
            case E::Seed: {
                V seed = p + up * (1.11f + .1f * std::sin(3 * t));
                l.gem(seed, .27f, aqua);
                l.loop(seed, right(t), up, .39f, .021f, gold);
                for (int k = 0; k < 8; k++)
                    l.gem(seed + front(t + k * pi * .25f) * .47f + up * (.1f * std::sin(k + t)), .037f, gold);
                break;
            }
            case E::Inscribe:
                a.bar(p - up * .5f, p + up * 1.47f, .55f, .38f, slate, 6);
                a.bar(p + up * 1.47f, p + up * 1.68f, .42f, .53f, brass, 6);
                l.gem(p + up * 1.95f, .23f, aqua);
                break;
            case E::Flower:
                for (int i = 0; i < 6; i++)
                {
                    V blossom = p + front(i * pi / 3) * .39f + up * (.55f + .12f * std::sin(i + t));
                    a.bar(p, blossom, .015f, .009f, {.24f, .51f, .08f}, 4);
                    for (int j = 0; j < 5; j++)
                        l.gem(blossom + front(j * pi * .4f) * .085f, .09f, {1, .39f, .64f});
                    l.gem(blossom, .08f, cream);
                }
                break;
            case E::SkySteps:
            case E::JumpRing:
            case E::Sprint:
                for (int j = w.done(); j < E::goal(w.quest); j++)
                {
                    if (w.inside && E::stage(w.region, j) != E::SkySteps)
                        continue;
                    V v = w.station(j);
                    l.loop(v + up * 1.31f, {1, 0, 0}, up, 1.13f, .045f, j == w.done() ? gold : slate, 32);
                    if (w.kind() == E::SkySteps)
                        l.loop(v + up * .04f, {1, 0, 0}, {0, 1, 0}, .76f, .03f, aqua);
                }
                break;
            case E::Prism:
            case E::Crystal:
                l.gem(p + up * 1.3f, .76f, colors[w.element()]);
                a.bar(p, p + up * .54f, .43f, .31f, slate, 6);
                l.loop(p + up * 1.3f, right(t), up, .86f, .024f, colors[w.element()]);
                break;
            case E::Guard:
                a.bar(p, p + up * .68f, .33f, .47f, slate);
                l.gem(p + up * 1.05f, .48f, gold);
                for (int k = 0; k < w.ember; k++)
                    l.gem(p + up * 1.72f + right(g.yaw) * ((k - 1) * .29f), .12f, gold);
                break;
            }
            for (int j = 0; j < 5; j++)
            {
                auto &e = w.foes[j];
                if (!e.hp)
                    continue;
                V d = (g.player - e.pos).flat().unit(), side = d.cross(up);
                V m = e.pos + up * (1.13f + .092f * std::sin(3.4f * t + j));
                V shell = e.flash > 0 ? cream : e.slow > 0 ? aqua : V{.16f, .083f, .28f};
                V aura = e.warn > 0 ? V{1, .095f, .047f} : colors[(w.region + j) % 3];
                CampArt::oval(a, m, {.49f, .48f, .51f}, shell, 14, 9);
                for (int sign : {-1, 1})
                {
                    V wing = m + side * (.38f * sign);
                    V tip = m + side * (1.08f * sign) + up * (.41f + .27f * std::sin(t * 5 + j));
                    a.tri(wing, tip, wing - up * .42f, shell);
                    l.bar(wing, tip, .048f, .009f, aura);
                    a.bar(wing + up * .23f, wing + side * (.18f * sign) + up * .74f, .15f, .012f, brass);
                    V eye = m + d * .43f + side * (.16f * sign) + up * .04f;
                    l.bar(eye - side * (.071f * sign), eye + side * (.068f * sign) + up * .061f, .05f, .023f,
                          cream);
                }
                l.gem(m + d * .48f - up * .12f, .112f, aura);
                for (int k = 0; k < e.hp; k++)
                    l.gem(m + up * .97f + side * ((k - (e.hp - 1) * .5f) * .16f), .081f, aura);
                if (w.lock(g.player, g.yaw) == j)
                    l.loop(m, side, up, .66f, .012f, gold, 24);
                if (e.warn > 0)
                {
                    for (int k = 0; k < 32; k++)
                    {
                        auto pt = [&](int u) {
                            V v = e.mark + front(u * pi / 16) * 1.38f;
                            if (!w.inside)
                                v.z = ground(v.x, v.y);
                            return v + up * .07f;
                        };
                        l.bar(pt(k), pt(k + 1), .044f, .044f, {1, .10f, .026f}, 4);
                    }
                    l.gem(e.mark + up * (e.warn * 1.3f + .1f), .17f, aura);
                }
            }
        }
        // Three silhouettes read independently of the HUD and colour.
        if ((w.inside || w.combat() || w.crystals() || w.cast > 0) && !w.map && !g.glide && !g.climbing &&
            g.trial.Carry() < 0)
        {
            V side = right(g.body), facing = front(g.body), core = colors[w.spell];
            V palm = hand + side * .066f;
            if (w.spell == 0)
            {
                l.loop(palm, up, facing, .15f, .016f, core, 20);
                for (int i = 0; i < 5; i++)
                {
                    float phase = i * 2 * pi / 5 + g.time;
                    l.gem(palm + (up * std::cos(phase) + facing * std::sin(phase)) * .15f, .037f, gold);
                }
            }
            else if (w.spell == 1)
            {
                V stem = up * .53f + facing * .25f;
                a.bar(palm - stem * .6f, palm + stem, .032f, .018f, brass, 8);
                l.gem(palm + stem, .116f, core);
                l.loop(palm + stem, up, side, .155f, .013f, cream, 16);
            }
            else
            {
                V book = palm + up * .14f + side * .15f;
                for (int k : {-1, 1})
                {
                    V wing = side * (k * .132f) + up * .058f;
                    V s = facing * .144f;
                    a.tri(book - s, book + s, book + wing + s, cream);
                    a.tri(book - s, book + wing + s, book + wing - s, cream);
                    l.bar(book + wing - s, book + wing + s, .016f, .016f, core, 5);
                }
                l.gem(book + up * .139f, .082f, core);
            }
        }
        for (auto &b : w.bolts)
            if (b.age > 0)
            {
                V dir = (b.aim - b.pos).unit();
                l.gem(b.pos, .16f, cream);
                l.bar(b.pos, b.pos - dir * .84f, .116f, .007f, colors[b.element]);
                for (int i = 0; i < 4; i++)
                    l.gem(b.pos + right(g.yaw) * (.11f * std::sin(g.time * 16 + i)) - dir * (i * .27f), .06f,
                          colors[b.element]);
            }
        if (w.cast > 0)
            l.loop(hand, up, right(g.yaw), .07f + .6f * w.cast, .017f, colors[w.spell], 16);
    }

    struct Book
    {
        V o, x, z;
        Art plates, letters;
        void panel(float u, float v, float width, float height, V color)
        {
            size_t first = plates.vertices.size();
            plates.quad(o + x * u + z * v, x * (width * .5f), z * (height * .5f), 0, 1);
            for (size_t i = first; i < plates.vertices.size(); i++)
                plates.vertices[i].tint = color;
        }
        static std::u32string decode(const string &text)
        {
            std::u32string s;
            for (size_t i = 0; i < text.size();)
            {
                unsigned char c = text[i++];
                int extra = c < 128 ? 0 : c < 224 ? 1 : c < 240 ? 2 : 3;
                char32_t k = c < 128 ? c : (c & (127 >> (extra + 1)));
                while (extra-- > 0 && i < text.size())
                    k = (k << 6) | (text[i++] & 63);
                s.push_back(k);
            }
            return s;
        }
        void label(const string &text, float x0, float y, float size, V color = cream)
        {
            auto s = decode(text);
            float width = 0;
            for (auto ch : s)
                width += ch < 128 ? .56f : .93f;
            float cursor = x0 - size * width * .5f;
            for (auto ch : s)
            {
                float advance = size * (ch < 128 ? .56f : .93f);
                auto glyph = std::lower_bound(std::begin(glyphs), std::end(glyphs) - 1, ch);
                int index = int(glyph - glyphs);
                if (ch != ' ' && *glyph == ch)
                {
                    size_t first = letters.vertices.size();
                    letters.quad(o + x * (cursor + advance * .5f) + z * y, x * size * .55f, z * size * .55f,
                                 float(index / 32) / 32, float(index / 32 + 1) / 32);
                    for (size_t i = first; i < letters.vertices.size(); i++)
                    {
                        auto &v = letters.vertices[i];
                        v.u = (index % 32 + v.u) / 32;
                        v.tint = color;
                    }
                }
                cursor += advance;
            }
        }
    };
    static Book book(const Journey &g)
    {
        using E = Expedition;
        auto &w = g.world;
        Book b{g.cam + front(g.yaw) * 2.55f, right(g.yaw), up, {}, {}};
        auto number = [](int n) { return std::to_string(n); };
        if (w.map)
        {
            b.panel(0, -.255f, 3.05f, 2.03f, ink);
            b.panel(0, .385f, 2.79f, .004f, brass);
            b.panel(0, -.738f, 2.79f, .004f, brass);
            b.label("林克   /   远行图", -.88f, .55f, .104f, gold);
            b.label("任务 " + number(w.cleared()) + "/100     圣印 " + number(w.seals()) + "/20", .77f, .55f,
                    .091f);
            for (int i = 0; i < 20; i++)
            {
                float x = (i % 5 - 2) * .568f, y = (i / 5 - 1.5f) * .268f - .195f;
                bool on = i == w.select;
                b.panel(x, y, .542f, .242f, on ? gold : (w.next(i) < 0 ? V{.025f, .4f, .32f} : slate));
                b.label(regions[i].name, x, y + .038f, .082f, on ? ink : cream);
                int n = 0;
                for (int j = 0; j < 5; j++)
                    n += w.progress[i * 5 + j] >= E::goal(i * 5 + j);
                string seal = w.progress[E::shrine(i)] >= E::goal(E::shrine(i)) ? "  印" : "";
                b.label((i == w.region ? "当前 " : "") + number(n) + "/5" + seal, x, y - .064f, .062f,
                        on ? ink : aqua);
            }
            int id = w.next(w.select);
            b.label(string(regions[w.select].hall) + "   /   " + (id < 0 ? "区域完成" : E::job(id).title), 0,
                    -.878f, .086f, gold);
            b.label("左摇杆选择   ·   A 传送   ·   Y 返回", 0, -1.113f, .079f);
            return b;
        }
        bool local = !w.inside && (g.player - points[0]).flat().len() < 154;
        bool portal = !w.inside && g.near(E::altar(w.region), 2.65f);
        string headline = regions[w.region].name;
        string instruction = "按 Y 查看地图";
        V accent = gold;
        if (w.quest >= 0)
        {
            int k = w.kind();
            V d = (w.target() - g.player).flat();
            float side = d.dot(right(g.yaw)), f = d.dot(front(g.yaw));
            string direction = f < -.55f * d.len()               ? "身后"
                               : std::abs(side) > .38f * d.len() ? side > 0 ? "右侧" : "左侧"
                                                                 : "前方";
            headline =
                string(E::job(w.quest).title) + "   " + number(w.done()) + "/" + number(E::goal(w.quest));
            if ((k != E::Dial || !w.inside) && w.done() < E::goal(w.quest))
                headline += "    " + direction + " " + number(int(std::round(d.len()))) + "m";
            instruction = E::prompt[k];
            if (!w.inside && w.quest >= E::fieldCount)
                instruction = "前往神庙入口按 A";
            else if (w.crystals())
            {
                instruction = "X 换到" + string(E::spells[w.element()]) + "   ·   右扳机净化";
                accent = colors[w.element()];
            }
            else if (k == E::Guard)
                instruction = "火种 " + number(w.ember) + "/3   ·   击中雾灵打断蓄力";
            else if (w.combat())
                instruction = "右扳机施法  ·  X 切换  ·  避开红圈";
            else if (k == E::Sprint && w.race > 0)
                instruction = "穿越金门   " + number(int(std::ceil(w.race))) + " 秒";
            if (w.inside && k == E::Dial && w.done() < E::goal(w.quest))
            {
                b.panel(-1.15f, .116f, 1.14f, .106f, ink);
                b.panel(-1.15f, .116f, w.tolerance() * .34f, .059f, gold);
                b.panel(-1.15f + w.needle() * .17f, .116f, .025f, .112f, aqua);
            }
            if (w.inside && w.done() >= E::goal(w.quest))
                instruction = "获得圣印   ·   按 A 返回";
        }
        if (w.inside && (g.player - (w.center() - front(0) * 9.5f)).flat().len() < 1.42f)
            instruction = "按 A 返回野外";
        if (portal)
            instruction = "A 进入" + string(regions[w.region].hall);
        if (w.banner > 0)
            headline = w.message;
        if (w.quest >= 0 && w.done() < E::goal(w.quest) && (!w.inside || w.kind() != E::Dial))
        {
            V d = (w.target() - g.player).flat().unit();
            float a = std::atan2(d.dot(b.x), d.dot(front(g.yaw)));
            V needle = b.x * std::sin(a) + up * std::cos(a), tangent = b.x * std::cos(a) - up * std::sin(a);
            V origin = b.o + up * .365f;
            b.plates.tri(origin + needle * .087f, origin - tangent * .054f - needle * .051f,
                         origin - needle * .018f, accent);
            b.plates.tri(origin + needle * .087f, origin + tangent * .054f - needle * .051f,
                         origin - needle * .018f, cream);
        }
        b.panel(-1.15f, .368f, 1.65f, .315f, ink);
        b.panel(-1.948f, .368f, .018f, .275f, accent);
        b.label(headline, -1.133f, .427f, .083f, accent);
        b.label(instruction, -1.133f, .30f, .076f);
        b.panel(1.41f, .362f, 1.055f, .30f, ink);
        b.label(string(E::spells[w.spell]) + "  " + (w.inside ? "长按 Y 退出" : "Y 地图"), 1.41f, .418f,
                .074f, colors[w.spell]);
        b.label(w.combat() ? "生命 " + number(w.life) + "/5" : "任务 " + number(w.cleared()) + "/100", 1.41f,
                .30f, .072f);
        if (local)
        {
            b.panel(0, -1.77f, 2.13f, .157f, ink);
            b.label(hints[g.hint()], 0, -1.772f, .087f);
        }
        return b;
    }
};
