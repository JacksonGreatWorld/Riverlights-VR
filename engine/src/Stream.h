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
    std::array<int, 3> meadowEnds{};
    // Each successive band appends detail to the same index buffer. Skip
    // entire suffixes that have already faded out in the vertex shader.
    int meadowCount(V at) const
    {
        float x = std::max(0.f, std::abs(center.x-at.x)-radius.x);
        float y = std::max(0.f, std::abs(center.y-at.y)-radius.y);
        float d2 = x*x+y*y;
        if (d2 >= 21.5f*21.5f)
            return 0;
        return meadowEnds[d2 >= 16*16 ? 0 : d2 >= 8*8 ? 1 : 2];
    }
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
    if (level == 2 && !detail)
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
#include "Canopy.h"
void canopy(Patch &patch, const std::vector<Tree> &forest, int lod)
{
    // One bent billboard at distance, layered cards in the middle, full trunks
    // and branching, wind-swept foliage at arm's length. Preserve root anchors.
    std::vector<TerrainVertex> v;
    std::vector<GLuint> ids;
    CrownMesh crown;
    V mn{1e5f, 1e5f, 1e5f}, mx{-1e5f, -1e5f, -1e5f};
    for (auto &t : forest)
    {
        V b = t.base;
        float x = b.x, y = b.y, h = t.h, r = t.r;
        mn = {std::min(mn.x, x - r), std::min(mn.y, y - r), std::min(mn.z, b.z - 1)};
        mx = {std::max(mx.x, x + r), std::max(mx.y, y + r), std::max(mx.z, b.z + h)};
        if (lod == 0)
        {
            crown.tree(t);
            continue;
        }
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
            constexpr int cards = 3;
            for (int j = 0; j < cards; j++)
            {
                float angle = j * pi / cards + t.shade;
                V d = right(angle) * r;
                sheet(low - d, d * 2, high, a, mid + .122f, front(angle));
            }
        }
    }
    if (lod == 0)
        uploadPatch(patch, crown.v.data(), crown.v.size(), crown.ids, lod, true);
    else
        uploadPatch(patch, v.data(), v.size(), ids, lod, false);
    patch.center = (mx + mn) * .5f;
    patch.radius = (mx - mn) * .5f + V{2, 2, 2};
}
#include "Meadow.h"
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
    if (!warp && (lastStream - player).flat().len() < 1.45f && g.world.region == lastZone)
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
        int lod = wanted(patch.level, (player - patch.center).flat().len(), 24, 74);
        if (lod != patch.level)
        {
            if (lod == 2 || patch.level == 2)
                farWoods[woodBlock(key)].dirty = true;
            canopy(patch, trees.at(key), lod);
        }
    }
    regroup(farLand, closeLand);
    regroup(farWoods, closeWoods);
    int x = int(std::floor(player.x / fieldSide)), y = int(std::floor(player.y / fieldSide));
    // 29 m load minus the half-cell diagonal (5.66 m) and 1.45 m
    // travel between checks covers the 21.5 m visual fade. A 30 m
    // unload radius caps residency while retaining a hysteresis band.
    for (auto it = meadows.begin(); it != meadows.end();)
    {
        if ((player - it->second.center).flat().len() > 30)
        {
            it->second.drop();
            it = meadows.erase(it);
            tileDrops++;
        }
        else
            ++it;
    }
    for (int j = y - 4; j <= y + 4; j++)
        for (int i = x - 4; i <= x + 4; i++)
        {
            float d = (player - V{fieldSide * (i+.5f), fieldSide * (j+.5f), 0}).flat().len();
            if (d > 29)
                continue;
            auto &patch = meadows[(j + 100) * 256 + i + 100];
            int level = fieldTier(patch.level, d);
            if (patch.level != level)
                meadow(patch, i, j, level);
        }
    if (g.world.region != lastZone)
    {
        std::array<int,3> levels{};
        for (auto &cell : meadows)
            levels[cell.second.level]++;
        LOG("FOLIAGE level=%d field=%d/%d/%d boughs=%zu", g.world.region,
            levels[0], levels[1], levels[2],
            size_t(std::count_if(closeWoods.begin(), closeWoods.end(), [](auto p){ return p->level == 0; })));
        lastZone = g.world.region;
        LOG("LEVEL id=%d terrain=%zu groves=%zu meadow=%zu uploads=%d evictions=%d", lastZone, tiles.size(),
            groves.size(), meadows.size(), tileLoads, tileDrops);
    }
}
void drawTerrain(const Journey &g, V pos, const std::array<V, 5> &planes, bool mirrored = false)
{
    terrainCalls = 0;
    auto render = [&](const Patch &p, int mode) {
        int count = mode == 32 ? p.meadowCount(g.player) : p.count;
        if (!count || !p.visible(pos, planes))
            return;
        terrainCalls++;
        glUniform1i(locMode, mode);
        glBindVertexArray(p.vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
        submitted += count / 3;
    };
    glBindTexture(GL_TEXTURE_2D, images.at("Alpine"));
    for (auto p : closeLand)
        render(*p, 30);
    for (auto &[_, b] : farLand)
        render(b.mesh, 30);
    glBindTexture(GL_TEXTURE_2D, images.at("Grove"));
    for (auto p : closeWoods)
        if (p->level == 1)
            render(*p, 31);
    for (auto &[_, b] : farWoods)
        if ((b.mesh.center - g.cam).flat().len() < (mirrored ? 245.f : 545.f))
            render(b.mesh, 20);
    glBindTexture(GL_TEXTURE_2D, images.at("Boughs"));
    for (auto p : closeWoods)
        if (p->level == 0)
            render(*p, 36);
    if (mirrored)
        return;
    for (auto &[_, p] : meadows)
        render(p, 32);
}
