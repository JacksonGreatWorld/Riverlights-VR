#pragma once

#include <cstdint>

namespace Riverlights
{
    enum class Site : std::uint8_t { CampBell, WillowBend, StoneLookout, Final };
    enum class Result : std::uint8_t { Lit, AlreadyLit, Locked, Complete, Finished };

    class Route
    {
    public:
        static constexpr int SiteCount = 3;
        static constexpr float InteractionRadius = 230.0f;

        Result Activate(Site Target)
        {
            if (Completed)
                return Result::Finished;
            if (Target == Site::Final)
            {
                if (Count() != SiteCount)
                    return Result::Locked;
                Completed = true;
                return Result::Complete;
            }

            const auto Bit = static_cast<std::uint8_t>(1u << static_cast<unsigned>(Target));
            if ((LitSites & Bit) != 0)
                return Result::AlreadyLit;
            LitSites |= Bit;
            return Result::Lit;
        }

        bool IsLit(Site Target) const
        {
            return Target == Site::Final ? Completed
                : (LitSites & (1u << static_cast<unsigned>(Target))) != 0;
        }

        int Count() const
        {
            return static_cast<int>(IsLit(Site::CampBell)) +
                   static_cast<int>(IsLit(Site::WillowBend)) +
                   static_cast<int>(IsLit(Site::StoneLookout));
        }

    private:
        std::uint8_t LitSites = 0;
        bool Completed = false;
    };
}
