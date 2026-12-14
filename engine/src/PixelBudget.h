#pragma once
#include <algorithm>
#include <cmath>
struct PixelBudget
{
    int step = 0, count = 0, late = 0, headroom = 0;
    static float scale(int width, int height, int maxW, int maxH)
    {
        return std::min({3072.f / std::max(width, height), float(maxW) / width, float(maxH) / height});
    }
    float factor() const
    {
        return 1.f - .0625f * step;
    }
    bool observe(float dt, float period)
    {
        if (period < .004f || period > .04f || dt <= 0 || dt > .1f)
            return false;
        late += dt > period * 1.35f;
        if (++count < 90)
            return false;
        const int old = step;
        if (late > 15)
        {
            step = std::min(5, step + 1);
            headroom = 0;
        }
        else if (late < 3 && ++headroom >= 3)
        {
            step = std::max(0, step - 1);
            headroom = 0;
        }
        else if (late >= 3)
            headroom = 0;
        count = late = 0;
        return step != old;
    }
};
