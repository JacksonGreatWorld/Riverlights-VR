#pragma once
#include "RiverlightRoute.h"

namespace Riverlights
{
// Each trial changes the world. A generic interact press cannot bypass either test.
class Trial
{
    Route Lights;
    unsigned Wings = 0;
    int Held = -1;
    bool Arrived = false;

  public:
    bool IsLit(Site Id) const { return Lights.IsLit(Id); }
    int Count() const { return Lights.Count(); }
    int Carry() const { return Held; }
    bool Attached(int Wing) const { return (Wing == 0 || Wing == 1) && (Wings & (1u << Wing)); }
    bool Finished() const { return Arrived; }
    bool PickUp(int Wing)
    {
        if ((Wing != 0 && Wing != 1) || Held != -1 || Attached(Wing))
            return false;
        Held = Wing;
        return true;
    }
    void Release() { Held = -1; }
    bool Assemble()
    {
        if (Held < 0)
            return false;
        Wings |= 1u << Held;
        Release();
        if (Wings == 3)
            Lights.Activate(Site::WillowBend);
        return true;
    }
    bool TouchRing(bool InAir, float FeetAboveSurface)
    {
        return InAir && FeetAboveSurface >= .42f && Lights.Activate(Site::StoneLookout) == Result::Lit;
    }
    bool LightCamp() { return Lights.Activate(Site::CampBell) == Result::Lit; }
    bool OpenWind()
    {
        Lights.Activate(Site::Final);
        return Lights.IsLit(Site::Final);
    }
    bool ReachTower()
    {
        if (!IsLit(Site::Final) || Arrived)
            return false;
        Arrived = true;
        return true;
    }
};
} // namespace Riverlights
