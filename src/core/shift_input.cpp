#include "core/shift_input.hpp"

namespace mt {

using namespace shift_timing;

ShiftOutput ShiftInput::update(std::uint32_t buttons, std::uint64_t now, const ShiftContext& ctx) {
    ShiftOutput out;
    out.buttons = buttons;
    const std::array<std::uint32_t, 2> masks = {keys_.up, keys_.down};

    const bool hands_off = keys_.hands_off != 0 && (buttons & keys_.hands_off) != 0;
    // Original Manual Transmission: capture only while driving. A pause or menu
    // stops the gearbox, driving goes false, and Y/X reach the game at once.
    // Exit stays locked by the plugin while seated, so a passed Y cannot leave.
    const bool capture = ctx.driving && !hands_off;

    if (!capture) {
        for (std::size_t i = 0; i < 2; ++i) {
            state_[i] = {(buttons & masks[i]) ? Key::Passed : Key::Up, 0, 0};
        }
        capture_was_ = false;
    } else {
        // Taking the buttons back (started driving, or hands-off let go): a button
        // already held stays hidden until release, and does not shift.
        if (!capture_was_) {
            for (std::size_t i = 0; i < 2; ++i) {
                const bool down = (buttons & masks[i]) != 0;
                if (down && state_[i].key == Key::Passed) state_[i] = {Key::HeldOver, now, 0};
                else if (!down) state_[i] = {Key::Up, 0, 0};
            }
        }
        capture_was_ = true;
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
            if (s.key == Key::HeldOver) {
                if (!down) s.key = Key::Up;
            } else if (down) {
                if (s.key == Key::Deciding && now - s.since >= kTogetherMs) {
                    s.key = ctx.manual ? Key::Shift : Key::Passed;
                } else if (s.key == Key::Shift && now - s.since >= kTapMs) {
                    s.key = Key::Passed;
                }
            } else {
                if (s.key == Key::Deciding) {
                    if (ctx.manual) out.shift += dir;
                    else s.pulse_until = now + kPulseMs;
                } else if (s.key == Key::Shift) {
                    if (ctx.manual) out.shift += dir;
                }
                s.key = Key::Up;
            }
            if (down && s.key != Key::Passed) out.buttons &= ~masks[i];
            if (s.pulse_until != 0) {
                if (now < s.pulse_until) out.buttons |= masks[i];
                else s.pulse_until = 0;
            }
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
