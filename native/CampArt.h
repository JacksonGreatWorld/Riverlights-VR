// The fruit, branches and paths use the same metre-space anchors as Journey.
// Static mesh is uploaded once. Only apples, sparks and flames move each tick.
#pragma once
struct CampArt
{
    static V blend(V a, V b, float f)
    {
        return a * (1 - f) + b * f;
    }
    static void oval(Art &a, V c, V radius, V color, int sides = 10, int rows = 6, bool apple = false)
    {
        // Smooth rings, with shallow dimples, tapered base and five lobes on the fruit.
        auto point = [&](int i, int j) {
            float angle = 2 * pi * i / sides, lat = pi * (float(j) / rows - .5f);
            float h = std::sin(lat), r = std::cos(lat);
            V n = front(angle) * r + up * h;
            float bulge = apple ? 1 + .097f * h + .026f * std::cos(5 * angle) : 1;
            V v = c + V{n.x * radius.x * bulge, n.y * radius.y * bulge,
                        radius.z * h * (apple ? 1 - .24f * std::pow(std::abs(h), 13.f) : 1.f)};
            return Vertex{v, n, 0, 0, color * (1 + .115f * h)};
        };
        for (int i = 0; i < sides; i++)
            for (int j = 0; j < rows; j++)
            {
                Vertex x = point(i, j), y = point(i, j + 1), z = point(i + 1, j + 1), w = point(i + 1, j);
                if (j < rows - 1)
                    a.vertices.insert(a.vertices.end(), {x, y, z});
                if (j)
                    a.vertices.insert(a.vertices.end(), {x, z, w});
            }
    }
    static void fruit(Art &a, V c, float r, float angle, float roast = 0)
    {
        V stem = front(angle), side = right(angle), tip = c + stem * (.21f * r) + up * (1.38f * r);
        oval(a, c, {r, r, .97f * r}, blend({.98f, .065f, .035f}, {.89f, .39f, .035f}, roast), 12, 9, true);
        a.bar(c + up * (r * .62f), tip, r * .083f, r * .053f, {.29f, .12f, .03f}, 5);
        V b = tip - up * (r * .32f), e = b + stem * r + up * (.21f * r),
          m = blend(b, e, .47f) + up * .16f * r;
        for (float sign : {-1.f, 1.f})
        {
            V leaf = m + side * (.25f * r * sign) - up * .11f * r;
            a.tri(b, m, leaf, {.32f, .69f, .06f});
            a.tri(m, e, leaf, {.46f, .77f, .12f});
        }
    }
    static void tree(Art &bark, Art &foliage)
    {
        V base = orchard(), fork = base + V{-.13f, .08f, 1.03f}, trunk{.34f, .192f, .095f};
        bark.bar(base - up * .32f, fork, .235f, .132f, trunk, 11);
        V leader = base + V{.16f, .12f, 2.31f};
        bark.bar(fork, leader, .135f, .07f, trunk);
        for (int i = 0; i < 7; i++)
        {
            V toe = base + front(i * 2.4f) * .57f;
            bark.bar(base + up * .24f, floorAt(toe.x, toe.y) - up * .065f, .117f, .044f, trunk, 7);
        }
        unsigned seed = 18746;
        auto rnd = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) / 16777216.f;
        };
        for (int i = 0; i < 16; i++)
        {
            V start = i < 10 ? fork : leader,
              tip = i < 10 ? Apple::branch(i) + up * .15f
                           : base + front(2.4f * i) * .79f + up * (3.15f + rnd() * .49f);
            V elbow = blend(start, tip, .55f) + up * (.14f + .25f * rnd());
            bark.bar(start, elbow, .077f, .055f, trunk, 7);
            bark.bar(elbow, tip, .056f, .017f, trunk, 6);
            for (int j = 0; j < 6; j++)
            {
                V twig = tip + front(j * 2.4f + i) * (.19f + .35f * rnd()) + up * (.23f + rnd() * .42f);
                bark.bar(tip, twig, .022f, .007f, trunk, 5);
                // Curved, double-sided sprays with sunlit tips and dark inner foliage.
                for (int k = 0; k < 28; k++)
                {
                    V out = front(6.28f * rnd());
                    V off = out * std::sqrt(rnd()) * .57f + up * (.71f * rnd() - .28f);
                    V centre = twig + off, axis = (out + up * (rnd() - .65f)).unit();
                    V across = out.cross(up);
                    float rot = rnd() * 2.5f - 1.25f;
                    V dx = (across * std::cos(rot) + axis.cross(across) * std::sin(rot)) *
                           (.061f + .065f * rnd());
                    V dy = axis * (.14f + .142f * rnd());
                    V crease = centre + up * .043f;
                    V green = blend({.079f, .254f, .077f}, {.54f, .743f, .129f},
                                    std::clamp(.17f + .62f * rnd() + .41f * off.z + .092f * off.x, 0.f, 1.f));
                    V N = (off + up * .41f).unit();
                    // Use the first row of the existing leaf atlas on both halves.
                    float u = .1f + .2f * ((i + j + k) % 4);
                    for (float side : {-1.f, 1.f})
                    {
                        V edge = centre + dx * (1.31f * side);
                        Vertex a{centre - dy, N, u, .433f, green}, b{edge, N, u + .103f * side, .225f, green},
                            c{crease, N, u, .225f, green}, d{centre + dy, N, u, .001f, green * 1.12f};
                        Vertex l{edge - dy, N, u + .103f * side, .433f, green},
                            h{edge + dy, N, u + .103f * side, .001f, green};
                        foliage.vertices.insert(foliage.vertices.end(), {a, l, c, l, b, c, c, b, h, c, h, d});
                    }
                }
            }
        }
    }
    static void site(Art &stone, Art &wood)
    {
        V c = hearth(), charcoal{.128f, .078f, .05f};
        for (int i = 0; i < 13; i++)
        {
            V p = c + front(i * 2 * pi / 13) * .575f;
            p.z = ground(p.x, p.y) + .064f;
            float size = .157f + .014f * std::sin(i * 9.7f);
            oval(stone, p, {size, size, .133f + .023f * std::sin(i * 2.f)},
                 V{.39f, .369f, .331f} * (1 + .23f * std::sin(i * 1.8f)), 8, 5);
        }
        for (int i = 0; i < 9; i++)
        {
            V dir = front(i * 2.4f), p = c + dir * .47f;
            p.z = ground(p.x, p.y) + .066f;
            V q = c - dir * .18f + up * (.21f + .11f * std::sin(i * 3.f));
            wood.bar(p, q, .078f, .087f, charcoal * (1 + .56f * std::sin(i * 2.f)), 9);
            wood.bar(p, p - dir * .012f, .057f, .058f, {.57f, .32f, .13f}, 9);
        }
        // A true horizontal run-out into a drop. Textured rim and broken basalt sides.
        auto summit = [](float x, float y) { return V{x, y, ridgeTop(x, y)}; };
        V moss{.38f, .51f, .22f}, shale{.44f, .426f, .40f};
        auto wall = [&](V a, V b, int id) {
            V out = (b - a).cross(up).unit();
            auto mid = [&](V top, int i) {
                V m = top + out * (.23f + .22f * std::cos(7.4f * i));
                m.z = blend(top, floorAt(m.x, m.y), .38f + .14f * std::sin(i * 3.f)).z;
                return m;
            };
            V m = mid(a, id), n = mid(b, id + 1);
            // Broken outcrops soften the silhouette without extending the walking surface.
            V lump = blend(a, b, .53f);
            float jitter = std::sin(1.86f * id + 2.4f * a.x);
            float depth = std::min(.61f, std::max(.0f, (lump.z - ground(lump.x, lump.y)) * .44f));
            if (depth > .055f)
            {
                float radius = .34f + .08f * jitter;
                V edge = lump + out * (.025f + jitter * .115f) - up * (depth * .93f);
                oval(stone, edge, {radius, radius, depth * (1.07f + .13f * jitter)}, shale, 7, 5);
                if (id % 3)
                    oval(stone, edge + out * .16f - up * (depth * 1.4f), {.44f, .43f, .48f + .07f * jitter},
                         shale, 6, 4);
                for (int i = 0; i < 12; i++)
                {
                    float t = i * .0833f;
                    V root = blend(a, b, t) - out * (.098f + .088f * std::cos(i * 1.3f));
                    V tip = root + up * (.065f + .15f * std::abs(std::sin(3.52f * i + id))) +
                            front(i * 2.44f) * .071f;
                    V side = right(i * 2.44f) * .021f;
                    wood.tri(root - side, root + side, tip, moss);
                }
            }
            V p = floorAt(a.x, a.y) - up * .34f, q = floorAt(b.x, b.y) - up * .34f;
            stone.tri(a, m, b, shale);
            stone.tri(b, m, n, shale);
            stone.tri(m, p, n, shale);
            stone.tri(n, p, q, shale);
        };
        for (int i = 0; i < 13; i++)
        {
            float a = ridgeStart + (ridgeEnd - ridgeStart) * i / 13.f,
                  b = ridgeStart + (ridgeEnd - ridgeStart) * (i + 1) / 13.f;
            V p = summit(a, ridgeY - halfWidth), q = summit(b, ridgeY - halfWidth),
              m = summit(a, ridgeY + halfWidth), n = summit(b, ridgeY + halfWidth);
            stone.tri(p, q, m, moss);
            stone.tri(m, q, n, moss);
            wall(p, q, i);
            wall(n, m, 12 - i);
        }
        for (int k = 0; k < 6; k++)
            wall(summit(ridgeEnd, ridgeY - halfWidth + halfWidth * k / 3),
                 summit(ridgeEnd, ridgeY - halfWidth + halfWidth * (k + 1) / 3), k);
    }
    static void moving(const Journey &g, Art &a, Art &sparks, Art &shadows, Art &flames, V hand)
    {
        if ((g.player - orchard()).len() > 58)
            return;
        for (int i = 0; i < int(g.fruit.size()); i++)
        {
            auto &item = g.fruit[i];
            if (item.state == Apple::Picked)
                continue;
            V p = item.state == Apple::OnTree ? Apple::branch(i) : item.pos;
            if (item.state == Apple::OnTree)
                p.x += g.shake * .148f * std::sin(25 * g.shake);
            fruit(a, p, .133f, i * 1.9f);
            if (item.state == Apple::OnTree)
                continue;
            V base = floorAt(p.x, p.y) + up * .032f;
            for (int j = 0; j < 12; j++)
            {
                shadows.vertices.push_back({base, up, 0, 0, {}});
                for (int k : {j, j + 1})
                {
                    V d = front(k * pi / 6), s = base + d * .166f;
                    shadows.vertices.push_back({floorAt(s.x, s.y) + up * .032f, up, d.x, d.y, {}});
                }
            }
            if (item.state == Apple::Landed)
            {
                for (int j = 0; j < 3; j++)
                {
                    float t = std::fmod(g.time * 1.4f + j * .33f, 1.f);
                    sparks.gem(p + up * (.15f + t * .36f) + front(j * 2.1f + t) * .129f,
                               .029f * std::sin(pi * t), {1, .84f, .41f});
                }
            }
        }
        V c = hearth();
        for (int i = 0; i < 31; i++)
        {
            float t = std::fmod(g.time * (.56f + .29f * std::sin(2.4f * i)) + i * .618f, 1.f);
            V p =
                c + front(i * 2.4f + t) * (.27f + t * .12f) + up * (.21f + 1.65f * t) + V{t * t * .46f, 0, 0};
            sparks.gem(p, .022f * (1 - t * t), {1, .83f - .58f * t, .06f});
        }
        for (int i = 0; i < 18; i++)
        {
            V p = c + front(i * 2.4f) * (.146f + .23f * std::sin(.69f * i));
            p.z = ground(p.x, p.y) + .12f;
            sparks.gem(p, .092f + .022f * std::sin(5 * g.time + i), {1, .29f, .027f});
        }
        // Intersecting world-space ribbons bend and narrow independently toward their tips.
        for (int i = 0; i < 15; i++)
        {
            V axis = front(2.4f * i + g.time * .43f);
            V o = c + front(i * 2.4f) * (.023f * i);
            o.z = ground(o.x, o.y) + .104f;
            float t = g.time * (6.2f + std::sin(float(i))) + 1.53f * i;
            float height = (1.12f - .041f * i) * (.81f + .13f * std::sin(t) + .09f * std::sin(t * 1.9f));
            for (int row = 0; row < 7; row++)
            {
                for (int id : {0, 1, 2, 0, 2, 3})
                {
                    float v = (row + (id >= 2 ? 1.f : 0.f)) / 7.f, u = id == 1 || id == 2 ? 1.f : -1.f;
                    float bend = v * .085f * std::sin(t - 6 * v) + .19f * v * v;
                    V p = o + up * (v * height) + V{bend, .075f * v * std::cos(t - 4 * v), 0} +
                          axis * (u * .235f * (1 - v * v));
                    flames.vertices.push_back({p, up, u, v, {}});
                }
            }
        }
        if (g.resting && g.cooking)
        {
            V tip = c + up * (.87f + .032f * std::sin(6 * g.time));
            a.bar(hand, tip, .015f, .012f, {.32f, .15f, .045f}, 6);
            fruit(a, tip, .119f, g.time * 3, g.restTime * .5f);
        }
    }
};
