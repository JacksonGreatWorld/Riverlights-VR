#pragma once
#include "Journey.h"
#include <cstdio>
#include <string>
namespace valley
{
// The 100 field counters, 20 shrine counters, latest region and selected spell survive upgrades.
// Timed runs, fire defence and the outside wind-lamp trial restart on load.
struct SaveBook
{
    static constexpr size_t payload = 6 + Expedition::entries;
    using Page = std::array<unsigned char, payload + 4>;
    static uint32_t sum(const Page &p)
    {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < payload; i++)
            h = (h ^ p[i]) * 16777619u;
        return h;
    }
    static Page encode(const Expedition &w)
    {
        Page p = {
            'M', 'S', 'A', 1, static_cast<unsigned char>(w.region), static_cast<unsigned char>(w.spell)};
        std::copy(w.progress.begin(), w.progress.end(), p.begin() + 6);
        auto h = sum(p);
        std::memcpy(p.data() + payload, &h, 4);
        return p;
    }
    static bool decode(const Page &p, Journey &g)
    {
        uint32_t h;
        std::memcpy(&h, p.data() + payload, 4);
        if (h != sum(p) || std::memcmp(p.data(), "MSA\1", 4) || p[4] >= 20 || p[5] > 2)
            return false;
        for (int i = 0; i < Expedition::entries; i++)
            if (p[6 + i] > Expedition::goal(i))
                return false;
        auto &w = g.world;
        std::copy_n(p.begin() + 6, Expedition::entries, w.progress.begin());
        w.spell = p[5];
        w.enterZone(p[4]);
        g.save = g.player = g.focus = Expedition::arrival(w.region);
        g.yaw = g.body = Expedition::arrivalYaw(w.region, g.player);
        g.cam = g.player - front(g.yaw) * 3.2f + up * 2.08f;
        w.banner = 0;
        return true;
    }
    static bool read(const std::string &file, Journey &g)
    {
        auto f = std::fopen(file.c_str(), "rb");
        if (!f)
            return false;
        Page p{};
        bool valid = std::fread(p.data(), 1, p.size(), f) == p.size() && std::fgetc(f) == EOF;
        std::fclose(f);
        return valid && decode(p, g);
    }
    static bool write(const std::string &file, const Expedition &w)
    {
        std::string tmp = file + ".tmp";
        auto f = std::fopen(tmp.c_str(), "wb");
        if (!f)
            return false;
        auto p = encode(w);
        bool wrote = std::fwrite(p.data(), 1, p.size(), f) == p.size();
        return std::fclose(f) == 0 && wrote && std::rename(tmp.c_str(), file.c_str()) == 0;
    }
};
} // namespace valley
