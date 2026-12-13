#include "RiverlightRoute.h"
#include <algorithm>
#include <array>
#include <cassert>

int main()
{
    using namespace Riverlights;
    std::array Order{Site::CampBell, Site::WillowBend, Site::StoneLookout};
    do
    {
        Route Trial;
        assert(Trial.Count() == 0);
        for (int Index = 0; Index < Route::SiteCount; ++Index)
        {
            assert(Trial.Activate(Site::Final) == Result::Locked);
            assert(Trial.Activate(Order[Index]) == Result::Lit);
            assert(Trial.Activate(Order[Index]) == Result::AlreadyLit);
            assert(Trial.Count() == Index + 1);
        }
        assert(Trial.Activate(Site::Final) == Result::Complete);
        assert(Trial.IsLit(Site::Final));
        assert(Trial.Activate(Site::Final) == Result::Finished);
        assert(Trial.Activate(Site::CampBell) == Result::Finished);
    }
    while (std::next_permutation(Order.begin(), Order.end()));
}
