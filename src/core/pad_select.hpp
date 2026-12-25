// Which SDL pad is the player's, and how a second reader or a second pad is
// filtered. Pure logic: the SDL hook feeds pad ids, activity and time.
#pragma once

#include <cstdint>

namespace mt {

class PadSelect {
public:
    static constexpr std::uint64_t kQuietMs = 1000;  // owner idle this long: another active pad may take over
    static constexpr float kRtActive = 0.05f;

    // `active`: a watched button is down, or the right trigger is past kRtActive.
    // Idle polls do not claim or refresh ownership, so a quiet second pad cannot
    // become the player just because the runner reads it first.
    // `from_trigger`: only the trigger may steal an existing owner, and only
    // after that owner has been quiet. A Y press on the other pad must not steal.
    bool observe(std::uintptr_t pad, bool active, std::uint64_t now_ms, bool from_trigger = false);

    std::uintptr_t owner() const { return owner_; }

    void reset() {
        owner_ = 0;
        owner_active_ms_ = 0;
    }

private:
    std::uintptr_t owner_ = 0;
    std::uint64_t owner_active_ms_ = 0;
};

// A concurrent reader that lost the busy flag. While shifts are captured, hide
// Y/X unless the last completed filter already passed that button (a hold).
inline std::uint32_t busy_reader_buttons(std::uint32_t last_out, std::uint32_t passed, std::uint32_t up,
                                         std::uint32_t down, bool hide_shifts) {
    if (!hide_shifts) return last_out;
    const std::uint32_t shifts = up | down;
    return (last_out & ~shifts) | (passed & shifts);
}

// The pad the player is not using: while seated, Y and X still must not reach
// the game, or that pad's Exit Vehicle press would get the player out.
inline bool hide_other_pad_shift(bool seated, bool hands_off, std::uint32_t bit, std::uint32_t up, std::uint32_t down) {
    return seated && !hands_off && bit != 0 && (bit == up || bit == down);
}

}  // namespace mt
