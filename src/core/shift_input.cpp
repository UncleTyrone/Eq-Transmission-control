#include "core/shift_input.hpp"

namespace mt {

using namespace shift_timing;

ShiftOutput ShiftInput::update(std::uint32_t buttons, std::uint64_t now, const ShiftContext& ctx) {
    ShiftOutput out;
    out.buttons = buttons;
    const std::array<std::uint32_t, 2> masks = {keys_.up, keys_.down};

    const bool hands_off = keys_.hands_off != 0 && (buttons & keys_.hands_off) != 0;
    // Seated is enough: a probe miss or a lost gearbox must not give Y/X back,
    // because Y is Exit Vehicle on the Xbox land layout.
    const bool capture = ctx.in_car && !hands_off;

    if (!capture) {
        for (std::size_t i = 0; i < 2; ++i) {
            state_[i] = {(buttons & masks[i]) ? Key::Passed : Key::Up, 0, 0};
        }
    } else {
        // Newly pressed: deciding.
        for (std::size_t i = 0; i < 2; ++i) {
            if ((buttons & masks[i]) && state_[i].key == Key::Up) state_[i] = {Key::Deciding, now, state_[i].pulse_until};
        }
        // Both deciding, close together: the switch.
        if (state_[0].key == Key::Deciding && state_[1].key == Key::Deciding) {
            const auto a = state_[0].since, b = state_[1].since;
            if ((a > b ? a - b : b - a) <= kTogetherMs) {
                state_[0].key = state_[1].key = Key::Switch;
                out.toggled = true;
            }
        }
        for (std::size_t i = 0; i < 2; ++i) {
            const std::int32_t dir = i == 0 ? 1 : -1;
            const bool down = (buttons & masks[i]) != 0;
            auto& s = state_[i];
            if (down) {
                if (s.key == Key::Deciding && now - s.since >= kTogetherMs) {
                    s.key = Key::Shift;
                }
                // A hold stays Shift: never Passed while seated.
            } else {
                if (s.key == Key::Deciding || s.key == Key::Shift) {
                    if (ctx.manual) out.shift += dir;
                }
                s.key = Key::Up;
            }
            if (down && s.key != Key::Passed) out.buttons &= ~masks[i];
        }
    }

    // In manual, in a car, the clutch button is the clutch's alone, held or not.
    const bool ours = keys_.clutch != 0 && ctx.manual && ctx.in_car && !hands_off;
    out.clutch = ours && (buttons & keys_.clutch) != 0;
    if (ours) out.buttons &= ~keys_.clutch;

    // Hands-off in a car, once the game's view has opened: the gauge button
    // shows/hides the gauge (pressed there, not one already held), and that
    // press is never the game's.
    if (hands_off && !hands_off_was_down_) hands_off_since_ = now;
    hands_off_was_down_ = hands_off;
    const bool view_open = hands_off && now - hands_off_since_ >= kViewOpenMs;
    const bool gauge_down = keys_.gauge != 0 && (buttons & keys_.gauge) != 0;
    out.gauge_prompt = (keys_.gauge != 0 || keys_.gauge_elsewhere) && view_open && ctx.in_car && ctx.gauge;
    if (gauge_ours_) {
        gauge_ours_ = gauge_down;
    } else if (gauge_down && !gauge_was_down_ && out.gauge_prompt) {
        gauge_ours_ = true;
        out.gauge_toggled = true;
    }
    gauge_was_down_ = gauge_down;
    if (gauge_ours_) out.buttons &= ~keys_.gauge;
    return out;
}

}  // namespace mt
