// Draw member definitions. Keep a coarse skyline resident. Promote only nearby
// tiles to the collision grid, with a separate finer ring for grass and flowers.
struct TerrainVertex
{
    V p, n;
    float u, v;
};
struct Patch
{
    // Only the coarse tier needs a CPU copy, so neighbours can be regrouped.
    std::vector<TerrainVertex> farVertices;
    std::vector<GLuint> farIndices;
    GLuint vao = 0, buffer = 0, indices = 0;
    int count = 0, level = -1;
    V center{}, radius{};
    void drop()
    {
        if (vao)
            glDeleteVertexArrays(1, &vao);
        if (buffer)
            glDeleteBuffers(1, &buffer);
        if (indices)
            glDeleteBuffers(1, &indices);
        *this = Patch{};
    }
    bool visible(V eye, const std::array<V, 5> &planes) const
    {
        Batch b;
        b.center = center;
        b.radius = radius;
        return b.visible(eye, planes);
    }
};
std::map<int, Patch> tiles, meadows, groves;
struct Tree
{
    V base;
    float h, r, shade;
    int kind;
};
std::map<int, std::vector<Tree>> trees;
int tileLoads = 0, tileDrops = 0, terrainCalls = 0;
struct Block
{
    bool dirty = true;
    Patch mesh;
    std::vector<const Patch *> members;
};
std::map<int, Block> farLand, farWoods;
std::vector<const Patch *> closeLand, closeWoods;
static int landBlock(int k)
{
    return (k / 28 / 4) * 7 + k % 28 / 4;
}
static int woodBlock(int k)
{
    return (k / 100 / 5) * 20 + k % 100 / 5;
}
void regroup(std::map<int, Block> &blocks, std::vector<const Patch *> &close)
{
    close.clear();
    for (auto &[_, b] : blocks)
    {
        for (auto p : b.members)
            if (p->level < 2)
                close.push_back(p);
        if (!b.dirty)
            continue;
        b.dirty = false;
        std::vector<TerrainVertex> vertices;
        std::vector<GLuint> ids;
        V lo{1e5f, 1e5f, 1e5f}, hi{-1e5f, -1e5f, -1e5f};
        for (auto p : b.members)
        {
            if (p->level != 2)
                continue;
            GLuint base = vertices.size();
            vertices.insert(vertices.end(), p->farVertices.begin(), p->farVertices.end());
            for (auto i : p->farIndices)
                ids.push_back(i + base);
            V a = p->center - p->radius, c = p->center + p->radius;
            lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)};
            hi = {std::max(hi.x, c.x), std::max(hi.y, c.y), std::max(hi.z, c.z)};
        }
        uploadPatch(b.mesh, vertices.data(), vertices.size(), ids, 3, false);
        if (!ids.empty())
        {
            b.mesh.center = (lo + hi) * .5f;
            b.mesh.radius = (hi - lo) * .5f;
        }
    }
}
V lastStream{1e5f, 1e5f, 1e5f};
int lastZone = -1;
void uploadPatch(Patch &a, const void *data, size_t count, const std::vector<GLuint> &ids, int level,
                 bool detail)
{
    if (a.level >= 0)
    {
        if (a.vao)
            tileDrops++;
        a.drop();
    }
    a.level = level;
    a.count = int(ids.size());
    if (ids.empty())
        return;
    if (level == 2)
    {
        auto v = static_cast<const TerrainVertex *>(data);
        a.farVertices.assign(v, v + count);
        a.farIndices = ids;
        return;
    }
    layout(a.vao, a.buffer, detail);
    glBufferData(GL_ARRAY_BUFFER, count * (detail ? sizeof(Vertex) : sizeof(TerrainVertex)), data,
                 GL_STATIC_DRAW);
    glGenBuffers(1, &a.indices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, a.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ids.size() * sizeof(GLuint), ids.data(), GL_STATIC_DRAW);
    tileLoads++;
}
static int groveKey(float x, float y)
{
    return int(std::floor((x + 600) / 20)) + 100 * int(std::floor((y + 400) / 20));
}
static bool clearPath(float x, float y)
{
    int region = Expedition::sector({x, y, 0});
    // Leave the whole approach clear, including an orbit around the landing.
    // A 3.2 m boom plus the largest crown can exceed the radius of a quest pad.
    V spawn = Expedition::arrival(region);
    if (sq(spawn.x - x) + sq(spawn.y - y) < 100.f)
        return true;
    for (const auto &q : regions[region].jobs)
    {
        float dx = x - q.x, dy = y - q.y;
        if (q.kind == Expedition::Sprint)
            dy -= std::clamp(dy, 0.f, 15.f);
        if (dx * dx + dy * dy < (q.kind >= 8 ? 137.f : 58.f))
            return true;
    }
    return false;
}
void readTrees(const unsigned char *data, unsigned n)
{
    if (n % 8)
        throw std::runtime_error("forest grouping");
    for (unsigned i = 0; i < n; i += 8)
    {
        TerrainVertex v[8];
        memcpy(v, data + i * 32, sizeof(v));
        float x = v[0].n.x, y = v[0].p.y;
        if (x < -450 || x > 550 || y < -200 || y > 800)
            continue;
        if (clearPath(x, y))
            continue;
        float h = (v[2].p.z - v[0].p.z) / 1.09f;
        trees[groveKey(x, y)].push_back({floorAt(x, y), h, v[0].n.y, v[0].n.z, int(v[0].u * 4)});
    }
}
static unsigned hash32(unsigned x)
{
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}
static float random01(unsigned &seed)
{
    seed = hash32(seed + 17);
    return (seed & 65535) / 65535.f;
}
void terrain(Patch &tile, int row, int col, int lod)
{
    // Perimeter tiles close the horizon outside the traversable kilometre.
    float left = -450 + 50 * col, low = -200 + 50 * row;
    int stride = lod == 0 ? 2 : lod == 1 || low >= 550 ? 5 : 10, side = 50 / stride;
    std::vector<TerrainVertex> v;
    std::vector<GLuint> ids;
    float lo = 1e5f, hi = -1e5f;
    auto elev = [](float x, float y) {
        float extra = std::max({-450.f - x, x - 550.f, -200.f - y, y - 800.f, 0.f});
        float k = std::min(1.f, extra / 160.f);
        return ground(x, y) +
               k * (64 + 32 * std::sin(x * .043f + y * .029f) + 21 * std::cos(y * .066f - x * .049f));
    };
    for (int j = 0; j <= side; j++)
        for (int i = 0; i <= side; i++)
        {
            float x = left + i * stride, y = low + j * stride, z = elev(x, y);
            V n = V{elev(x - 1, y) - elev(x + 1, y), elev(x, y - 1) - elev(x, y + 1), 2}.unit();
            lo = std::min(lo, z);
            hi = std::max(hi, z);
            v.push_back({{x, y, z}, n, (x + 960) / 2096, (y - 352) / 968});
            if (i && j)
            {
                unsigned d = unsigned(v.size() - 1), a = d - side - 2;
                ids.insert(ids.end(), {a, a + 1, d, a, d, d - 1});
            }
        }
    auto skirt = [&](unsigned i, unsigned j) {
        auto a = v[i], b = v[j];
        a.p.z -= 17;
        b.p.z -= 17;
        unsigned k = v.size();
        v.push_back(a);
        v.push_back(b);
        ids.insert(ids.end(), {i, j, k, k, j, k + 1});
    };
    for (int j = 0; j < side; j++)
    {
        skirt(j, j + 1);
        skirt(side * (side + 1) + j, side * (side + 1) + j + 1);
        skirt(j * (side + 1), (j + 1) * (side + 1));
        skirt(j * (side + 1) + side, (j + 1) * (side + 1) + side);
    }
    uploadPatch(tile, v.data(), v.size(), ids, lod, false);
    tile.center = {left + 25, low + 25, (lo + hi) * .5f - 8.5f};
    tile.radius = {25, 25, (hi - lo) * .5f + 8.6f};
}
void canopy(Patch &patch, const std::vector<Tree> &forest, int lod)
{
    // One bent billboard at distance, layered cards in the middle, full trunks
    // and branching, wind-swept foliage at arm's length. Preserve root anchors.
    std::vector<TerrainVertex> v;
    std::vector<GLuint> ids;
    V mn{1e5f, 1e5f, 1e5f}, mx{-1e5f, -1e5f, -1e5f};
    for (auto &t : forest)
    {
        V b = t.base;
        float x = b.x, y = b.y, h = t.h, r = t.r;
        mn = {std::min(mn.x, x - r), std::min(mn.y, y - r), std::min(mn.z, b.z - 1)};
        mx = {std::max(mx.x, x + r), std::max(mx.y, y + r), std::max(mx.z, b.z + h)};
        float a = (t.kind + .012f) * .25f, mid = a + .122f;
        auto sheet = [&](V base, V along, V top, float u, float w, V normal) {
            unsigned k = v.size();
            v.insert(v.end(), {{base, normal, u, .99f},
                               {base + along, normal, w, .99f},
                               {base + along + top, normal, w, .01f},
                               {base + top, normal, u, .01f}});
            ids.insert(ids.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
        };
        V low = b - up * (.09f * h), high = up * (1.09f * h);
        if (lod == 2)
        {
            V n{x, r, t.shade};
            sheet(low - V{r, 0, 0}, {r, 0, 0}, high, a, mid, n);
            sheet(low, {r, 0, 0}, high, mid, mid + .122f, n);
        }
        else
        {
            int cards = lod == 0 ? 5 : 3;
            for (int j = 0; j < cards; j++)
            {
                float angle = j * pi / cards + t.shade;
                V d = right(angle) * r;
                sheet(low - d, d * 2, high, a, mid + .122f, front(angle));
            }
            if (lod == 0)
            {
                for (int j = 0; j < 12; j++)
                {
                    float angle = j * 2.4f;
                    V d = right(angle) * (.43f * r);
                    V o = b + front(angle) * (.49f * r) + up * ((.22f + .026f * j) * h);
                    sheet(o - d, d * 2, up * ((.47f - .014f * j) * h), a, mid + .122f, front(angle));
                }
            }
        }
    }
    uploadPatch(patch, v.data(), v.size(), ids, lod, false);
    patch.center = (mx + mn) * .5f;
    patch.radius = (mx - mn) * .5f + V{1, 1, 1};
}
void meadow(Patch &patch, int x, int y, int lod)
{
    Art plants;
    unsigned seed = hash32(unsigned(x * 397 + y * 193));
    for (int i = 0; i < (lod ? 45 : 152); ++i)
    {
        unsigned s = hash32(seed + i);
        float X = 10 * x + 10 * random01(s), Y = 10 * y + 10 * random01(s);
        V b = floorAt(X, Y);
        if (b.z < -.9f || b.z > 106 || std::abs(X - river(Y) + 42 - .09f * (Y - 158)) < 1.55f ||
            (b - hearth()).len() < 1.3f || (b - orchard()).len() < .5f)
            continue;
        V tint = Y < 35 ? V{.66f, .51f, .12f} : Y > 520 ? V{.28f, .45f, .28f} : V{.25f, .46f, .09f};
        tint = tint * (.72f + .52f * random01(s));
        float h = (.095f + .185f * random01(s)) * (.91f + .32f * std::cos(.86f * X + .55f * Y));
        float phi = random01(s) * 6.28f;
        b.z -= .035f;
        for (int j = 0; j < (lod ? 3 : 7); j++)
        {
            V d = right(phi + 2.39f * j), w = d.cross(up) * (.019f + .013f * random01(s));
            V root = b + d * (.066f * random01(s)), tip = root + up * h + d * (h * .45f);
            if (lod)
                plants.tri(root - w, root + w, tip, tint);
            else
            {
                V m = root + up * (.57f * h) + d * (h * .10f);
                plants.tri(root - w, root + w, m + w * .68f, tint * .64f);
                plants.tri(root - w, m + w * .68f, m - w * .68f, tint * .78f);
                plants.tri(m - w * .68f, m + w * .68f, tip, tint * 1.25f);
            }
        }
        if (i % 11 == 0 && !lod)
        {
            V c = b + up * (h + .075f);
            plants.bar(b, c, .006f, .004f, tint, 4);
            V petals = i % 3 == 0 ? V{1, .84f, .27f} : i % 3 == 1 ? V{.84f, .62f, 1} : V{1, .97f, .81f};
            for (int j = 0; j < 6; j++)
            {
                V d = front(j * pi / 3), w = d.cross(up) * .028f;
                V m = c + d * .057f + up * .019f;
                plants.tri(c, m - w, m + w, petals);
                plants.tri(m + w, m - w, m + d * .026f + up * .02f, petals);
            }
            plants.gem(c + up * .012f, .018f, gold);
        }
    }
    // Trunks and branch wood are kept in the same near-only mesh as the ground cover.
    if (!lod)
    {
        auto it = trees.find(groveKey(x * 10 + 5, y * 10 + 5));
        if (it != trees.end())
            for (auto &t : it->second)
            {
                if (int(std::floor(t.base.x / 10)) != x || int(std::floor(t.base.y / 10)) != y)
                    continue;
                plants.bar(t.base - up * .24f, t.base + up * t.h * .83f, t.h * .023f, t.h * .004f,
                           {.295f, .16f, .082f}, 9);
                for (int k = 0; k < 10; k++)
                {
                    V base = t.base + up * t.h * (.22f + k * .055f);
                    plants.bar(base, base + front(k * 2.4f) * t.r * .61f + up * t.h * .1f, .066f, .008f,
                               {.38f, .21f, .13f}, 5);
                }
            }
    }
    std::vector<GLuint> indices(plants.vertices.size());
    for (unsigned i = 0; i < indices.size(); i++)
        indices[i] = i;
    uploadPatch(patch, plants.vertices.data(), plants.vertices.size(), indices, lod, true);
    patch.center = floorAt(x * 10 + 5, y * 10 + 5);
    patch.radius = {11, 11, 50};
}
// Continue the original water material at the exact end vertices of River_Course.
void extendWater(int first, int last)
{
    Batch b;
    b.mode = 3;
    b.tex = images.at("Jade_Water");
    b.detail = images.at("Riverbed");
    std::vector<TerrainVertex> v;
    std::vector<GLuint> ids;
    for (int y = first; y <= last; y += 2)
        for (float d : {-14.f, 0.f, 14.f})
        {
            float x = river(y) + d;
            GLuint i = v.size();
            v.push_back({{x, float(y), -1.85f + .7f * std::sin(y * .007f)}, up, x * .29f, y * .11f});
            if (y > first && d > -14)
                ids.insert(ids.end(), {i - 4, i - 3, i, i - 4, i, i - 1});
        }
    b.bounds(reinterpret_cast<unsigned char *>(v.data()), v.size());
    b.count = ids.size();
    total += b.count / 3;
    layout(b.vao, b.buf, false);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(TerrainVertex), v.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &b.idx);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b.idx);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ids.size() * sizeof(GLuint), ids.data(), GL_STATIC_DRAW);
    batches.push_back(b);
}
void startTerrain()
{
    extendWater(-212, -180);
    extendWater(570, 812);
    for (int y = -4; y < 24; y++)
        for (int x = -4; x < 24; x++)
        {
            // Don't duplicate the twelve authored valley meshes. The outer grid
            // uses the same 2m samples at the border; the shader clips the overlap.
            if (-450 + 50 * x >= -160 && -400 + 50 * x <= 224 && -200 + 50 * y >= -96 && -150 + 50 * y <= 352)
                continue;
            terrain(tiles[(y + 4) * 28 + x + 4], y, x, 2);
        }
    for (int i = 0; i < 9200; i++)
    {
        unsigned seed = hash32(i * 721u + 189);
        float x = random01(seed) * 998 - 449, y = random01(seed) * 998 - 199;
        if ((x > -160 && x < 224 && y > -96 && y < 352) || y > 360 || clearPath(x, y))
            continue;
        V p = floorAt(x, y);
        if (p.z < 3 || std::sin(x * .049f) + std::cos(y * .075f) + .8f * std::sin((x + y) * .08f) < -.35f)
            continue;
        float h = 4 + random01(seed) * 7;
        trees[groveKey(x, y)].push_back(
            {p, h, h * (.23f + .17f * random01(seed)), random01(seed), int(seed % 4)});
    }
    for (auto &item : trees)
        canopy(groves[item.first], item.second, 2);
    for (auto &[k, p] : tiles)
        farLand[landBlock(k)].members.push_back(&p);
    for (auto &[k, p] : groves)
        farWoods[woodBlock(k)].members.push_back(&p);
}
void streamTerrain(const Journey &g)
{
    if (g.world.inside)
        return;
    V player = g.player;
    bool warp = (lastStream - player).flat().len() > 22;
    if (!warp && (lastStream - player).flat().len() < 2.25f && g.world.region == lastZone)
        return;
    lastStream = player;
    auto wanted = [](int old, float d, float near, float mid) {
        float cushion = old == 0 ? 3.f : 0.f;
        return d < near + cushion ? 0 : d < mid + (old == 1 ? 5 : 0) ? 1 : 2;
    };
    for (auto &[key, tile] : tiles)
    {
        int lod = wanted(tile.level, (player - tile.center).flat().len(), 85, 192);
        if (lod != tile.level)
        {
            if (lod == 2 || tile.level == 2)
                farLand[landBlock(key)].dirty = true;
            terrain(tile, key / 28 - 4, key % 28 - 4, lod);
        }
    }
    for (auto &[key, patch] : groves)
    {
        int lod = wanted(patch.level, (player - patch.center).flat().len(), 33, 74);
        if (lod != patch.level)
        {
            if (lod == 2 || patch.level == 2)
                farWoods[woodBlock(key)].dirty = true;
            canopy(patch, trees.at(key), lod);
        }
    }
    regroup(farLand, closeLand);
    regroup(farWoods, closeWoods);
    int x = int(std::floor(player.x / 10)), y = int(std::floor(player.y / 10));
    for (auto it = meadows.begin(); it != meadows.end();)
    {
        if ((player - it->second.center).flat().len() > 36)
        {
            it->second.drop();
            it = meadows.erase(it);
            tileDrops++;
        }
        else
            ++it;
    }
    for (int j = y - 3; j <= y + 3; j++)
        for (int i = x - 3; i <= x + 3; i++)
        {
            float d = (player - V{10.f * i + 5, 10.f * j + 5, 0}).flat().len();
            if (d > 31)
                continue;
            auto &patch = meadows[(j + 100) * 256 + i + 100];
            int level = wanted(patch.level, d, 14, 40);
            if (patch.level != level)
                meadow(patch, i, j, level);
        }
    if (g.world.region != lastZone)
    {
        lastZone = g.world.region;
        LOG("LEVEL id=%d terrain=%zu groves=%zu meadow=%zu uploads=%d evictions=%d", lastZone, tiles.size(),
            groves.size(), meadows.size(), tileLoads, tileDrops);
    }
}
void drawTerrain(const Journey &g, V pos, const std::array<V, 5> &planes, bool mirrored = false)
{
    terrainCalls = 0;
    auto render = [&](const Patch &p, int mode) {
        if (!p.count || !p.visible(pos, planes))
            return;
        terrainCalls++;
        glUniform1i(locMode, mode);
        glBindVertexArray(p.vao);
        glDrawElements(GL_TRIANGLES, p.count, GL_UNSIGNED_INT, nullptr);
        submitted += p.count / 3;
    };
    glBindTexture(GL_TEXTURE_2D, images.at("Alpine"));
    for (auto p : closeLand)
        render(*p, 30);
    for (auto &[_, b] : farLand)
        render(b.mesh, 30);
    glBindTexture(GL_TEXTURE_2D, images.at("Grove"));
    for (auto p : closeWoods)
        render(*p, 31);
    for (auto &[_, b] : farWoods)
        if ((b.mesh.center - g.cam).flat().len() < (mirrored ? 245.f : 545.f))
            render(b.mesh, 20);
    if (mirrored)
        return;
    for (auto &[_, p] : meadows)
        render(p, 32);
}
