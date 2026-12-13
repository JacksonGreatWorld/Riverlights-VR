#include "RiverlightTrial.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>

int main()
{
    using namespace Riverlights;
    std::array<int, 3> order{0, 1, 2};
    int cases = 0;
    do
    {
        for (int first : {0, 1})
        {
            Trial trial;
            assert(!trial.PickUp(-1) && !trial.PickUp(2));
            assert(!trial.ReachTower() && !trial.Assemble());
            assert(!trial.TouchRing(false, 1.5f) && !trial.TouchRing(true, .41f));
            for (int n = 0; n < 3; ++n)
            {
                assert(!trial.OpenWind());
                if (order[n] == 0)
                {
                    assert(trial.LightCamp());
                    assert(!trial.LightCamp());
                }
                else if (order[n] == 1)
                {
                    assert(trial.PickUp(first));
                    trial.Release();
                    assert(!trial.Assemble());
                    assert(trial.PickUp(first));
                    assert(!trial.PickUp(1 - first));
                    assert(trial.Assemble() && !trial.PickUp(first));
                    assert(!trial.OpenWind() && !trial.IsLit(Site::WillowBend));
                    assert(trial.PickUp(1 - first));
                    assert(trial.Assemble() && !trial.Assemble());
                }
                else
                {
                    assert(trial.TouchRing(true, .42f));
                    assert(!trial.TouchRing(true, .9f));
                }
                assert(trial.Count() == n + 1 && !trial.Finished());
            }
            assert(!trial.ReachTower());
            assert(trial.OpenWind() && trial.OpenWind());
            assert(trial.ReachTower() && trial.Finished() && !trial.ReachTower());
            ++cases;
        }
    } while (std::next_permutation(order.begin(), order.end()));
    std::printf("PASS: %d combinations of trial and vane order, recovery and lock checks\n", cases);
}
