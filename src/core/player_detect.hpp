// Which gearbox is the player's: the one whose throttle follows the pad's RT.
// Ported from Manual-6's mod.rs (Finder) by jackonick, GPL-3.0-or-later.
//
// Each gearbox update is evidence: a partly pressed trigger the throttle
// follows is strong (+3), a full or released one it agrees with weak (+1:
// parked cars agree with a released trigger, cars on the gas with a full one),
// any disagreement costs kNeeded (the player only 4). Once a player is found,
// it keeps its place while its gearbox is still updating, so idle traffic
// whose throttle matches a released trigger cannot hop in. The player is
// dropped when that gearbox goes quiet, or when reset() is called after the
// game says the player is out. Fixed storage: no allocation on the physics
// thread. Not thread-safe; the caller decides how updates reach it.
#pragma once

#include <array>
#include <cstdint>

#include "core/gear_logic.hpp"

namespace mt {

class PlayerDetect {
public:
    static constexpr std::uint32_t kNeeded = 20;         // score that makes a candidate the player
    static constexpr std::uint32_t kPlayerCost = 4;      // what a disagreement costs the player
    static constexpr std::uint64_t kForgetMs = 2000;     // a gearbox not updated this long is dropped
    static constexpr std::size_t kCapacity = 128;        // gearboxes tracked at once

    // `gearbox` identifies the gearbox (its address), `throttle` the update's,
    // `rt` the pad's right trigger, `cut` whether the game may be holding the
    // throttle shut itself (see throttle_may_be_cut). Whether it is the player's.
    bool observe(std::uint64_t gearbox, float throttle, float rt, bool cut, std::uint64_t now_ms);

    std::uint64_t player() const { return player_; }

    // Drop every candidate. Used when the game says the player is out of a vehicle,
    // so the next car can be found without waiting for the old one to go quiet.
    void reset();

private:
    struct Candidate {
        std::uint64_t gearbox = 0;  // 0 = empty slot
        std::uint32_t score = 0;
        std::uint64_t seen = 0;
    };
    std::array<Candidate, kCapacity> candidates_{};
    std::uint64_t player_ = 0;
};

// Whether the game may be holding the throttle shut itself: a shift under way
// or revs at the limiter (95% of top or more).
bool throttle_may_be_cut(const GearboxView& b, const EngineReading& e);

}  // namespace mt
