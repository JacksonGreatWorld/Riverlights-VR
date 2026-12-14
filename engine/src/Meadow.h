// Included within Draw. Root positions and colours are stable across the three mesh tiers.
// One indexed buffer per cell keeps the flowers, rosettes and blades in one draw.
static constexpr int fieldSide = 8;
static int fieldTier(int old, float d)
{
    if (d < 16.f + (old == 0 ? 2 : 0))
        return 0;
    if (d < 24.f + (old == 1 ? 2 : 0))
        return 1;
    return 2;
}
struct MeadowMesh
{
    std::vector<Vertex> vertices;
    std::vector<GLuint> indices;
    std::array<int,3> ends{};
    float tier = 0;
    void strip(V base, V waist, V end, V w, V middle, V normal, V tone, float bend, bool detailed)
    {
        GLuint k = vertices.size();
        const V tip = tone * 1.24f + V{.047f, .037f, .004f};
        vertices.push_back({base - w, normal, tier, 0, tone * .49f});
        vertices.push_back({base + w, normal, tier + 1, 0, tone * .61f});
        if (detailed)
        {
            vertices.push_back({waist - middle, normal, tier, bend * .43f, tone * .90f});
            vertices.push_back({waist + middle, normal, tier + 1, bend * .43f, tone});
            vertices.push_back({end, normal, tier + .5f, bend, tip});
            indices.insert(indices.end(), {k, k+1, k+2, k+2, k+1, k+3, k+2, k+3, k+4});
        }
        else
        {
            vertices.push_back({end, normal, tier + .5f, bend, tip});
            indices.insert(indices.end(), {k, k+1, k+2});
        }
    }
    void flower(V root, V d, V tint, float h, int variety, bool fine)
    {
        V stalk = root + up * h + d * (.18f * h);
        V side = d.cross(up);
        for (V a : {side, d})
            strip(root, {}, stalk + up * .018f, a * .009f, {}, up, tint, h, false);
        const V petals[] = {{1,.73f,.12f}, {.63f,.52f,.94f}, {.97f,.96f,.76f}, {1,.45f,.30f}};
        V color = petals[variety];
        float radius = .056f + h * .072f;
        V axis = (up + d * .65f).unit(), forward = side.cross(axis);
        const int count = variety == 0 ? 8 : 5;
        GLuint center = vertices.size();
        vertices.push_back({stalk, axis, tier+.5f, h, color * .59f});
        for (int j = 0; j < count; j++)
        {
            float a = j * 2 * pi / count;
            V out = forward * std::cos(a) + side * std::sin(a);
            V edge = out.cross(axis) * (radius * (variety == 0 ? .29f : .48f));
            V shoulder = stalk + out * (radius * .69f) + axis * (radius * .30f);
            GLuint k = vertices.size();
            vertices.push_back({shoulder-edge, axis, tier, h, color});
            vertices.push_back({shoulder+edge, axis, tier+1, h, color});
            indices.insert(indices.end(), {center,k,k+1});
            if (fine)
            {
                vertices.push_back({stalk + out * radius + axis * (radius * .39f), axis,
                                    tier+.5f, h, color * 1.14f});
                indices.insert(indices.end(), {k,k+1,k+2});
            }
        }
        if (!fine)
            return;
        V core = stalk + axis * (radius * .24f);
        GLuint k = vertices.size();
        vertices.push_back({core+axis*.013f, axis, tier+.5f, h, {1,.89f,.23f}});
        for (int j = 0; j < 6; j++)
        {
            float a = j * pi / 3;
            V p = core + (forward * std::cos(a) + side * std::sin(a)) * (radius * .29f);
            vertices.push_back({p, axis, tier+.5f, h, {.96f,.46f,.04f}});
            indices.insert(indices.end(), {k,k+1+unsigned(j),k+1+unsigned((j+1)%6)});
        }
    }
    void generate(int x, int y, int lod)
    {
        const unsigned seed = hash32(unsigned(x * 397 + y * 193));
        const int count = lod == 0 ? 437 : lod == 1 ? 153 : 46;
        vertices.reserve(count * 22);
        indices.reserve(count * 36);
        for (int i = 0; i < count; ++i)
        {
            if (i == 46)
                ends[0] = int(indices.size());
            if (i == 153)
                ends[1] = int(indices.size());
            unsigned s = hash32(seed + i);
            float X = fieldSide * (x + random01(s)), Y = fieldSide * (y + random01(s));
            V b = floorAt(X,Y);
            float path = std::abs(X - river(Y) + 42 - .09f * (Y - 158));
            bool trail = Y > 141 && Y < 262;
            if (b.z < -.9f || b.z > 106 || (trail && path < 1.36f) ||
                (b - hearth()).len() < 1.38f || (b - orchard()).len() < .54f)
                continue;
            // The hand-placed river verge already contains dense sedges.
            if (trail && path < 3.4f && i > 152 && (i & 3))
                continue;
            float wave = .50f + .25f * std::sin(X * 1.32f + Y * .73f) +
                         .25f * std::cos(Y * 1.66f - X * .58f);
            if (wave < .28f && random01(s) > .54f)
                continue;
            V tone = Y < 35 ? V{.64f,.51f,.103f} :
                     Y > 520 ? V{.205f,.415f,.204f} : V{.255f,.49f,.083f};
            tone = (tone + V{.16f, .095f, .012f} * (wave - .28f)) * (.75f + .39f * random01(s));
            float h = (.135f + .22f * random01(s)) * (.63f + .69f * wave);
            float angle = random01(s) * (2 * pi);
            b.z -= .031f;
            // Two spare UV units per density band. The shader buries a band
            // before its last cell is evicted, with the same cutoff in both eyes.
            tier = i < 46 ? 0 : i < 153 ? 2 : 4;
            int blades = lod == 0 ? 6 : lod == 1 ? 4 : 3;
            const float baseTier = tier;
            for (int j = 0; j < blades; ++j)
            {
                tier = std::max(baseTier, j < 3 ? 0.f : j < 4 ? 2.f : 4.f);
                V d = front(angle + j * 2.39996f);
                V side = d.cross(up);
                float height = h * (.66f + random01(s) * .61f);
                V w = side * (.013f + .014f * random01(s));
                V root = b + d * (.125f * random01(s));
                V bow = d * (height * (.28f + .55f * random01(s)));
                V waist = root + up * (height * .60f) + bow * .23f;
                V tip = root + up * height + bow;
                V n = (up + d * .63f).unit();
                strip(root, waist, tip, w, w * .68f + d * .004f, n, tone, height,
                      lod == 0 && j < 3);
            }
            // Plants have their own random stream so the botanical layout
            // stays fixed when the number of grass blades changes.
            unsigned variety = hash32(seed + i + 57311);
            bool bloom = variety % 19 == 0;
            tier = std::max(baseTier, 2.f);
            if (bloom && i < 153)
                flower(b, front(angle), tone, h + .155f, int((variety >> 8) % 4), lod == 0);
            if (lod == 0 && (bloom || variety % 12 == 0))
            {
                tier = 4.f;
                float size = h + .083f;
                for (int j=0; j<6; ++j)
                {
                    V d = front(angle + j * 2.39996f);
                    V cross = d.cross(up);
                    float len = size * (.40f + .39f * random01(variety));
                    V middle = b + d * (.51f * len) + up * (.54f * len);
                    V end = b + d * len + up * (len * (.27f + .56f * random01(variety)));
                    strip(b, middle, end, cross*.007f, cross*(len*.173f), (up+d*.4f).unit(),
                          V{.106f,.31f,.084f} + tone * .24f, len*.55f, true);
                }
            }
        }
        for (int j=2-lod; j<3; ++j)
            ends[j] = int(indices.size());
    }
};
void meadow(Patch &patch, int x, int y, int lod)
{
    MeadowMesh m;
    m.generate(x, y, lod);
    uploadPatch(patch, m.vertices.data(), m.vertices.size(), m.indices, lod, true);
    patch.meadowEnds = m.ends;
    float low = 1e5f, high = -1e5f;
    for (const auto &v : m.vertices)
    {
        low = std::min(low, v.p.z);
        high = std::max(high, v.p.z);
    }
    if (m.vertices.empty())
        low = high = 0;
    patch.center = {fieldSide * (x + .5f), fieldSide * (y + .5f), (low+high)*.5f};
    patch.radius = {fieldSide*.5f+.84f, fieldSide*.5f+.84f, (high-low)*.5f+.2f};
}
