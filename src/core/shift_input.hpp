// Pad readings → shift events, and the buttons the game may still see.
// Ported from Manual-6's mod.rs (step, filter_pad) by jackonick, GPL-3.0-or-later.
//
// While the player sits in a car: Y and X (the shift buttons) never reach the
// game. A tap or a hold shifts on release in manual; both shift buttons pressed
// together switch manual/auto and stay hidden. A hold is not given to the game,
// because on the Xbox land-vehicle layout Y is Exit Vehicle (hold and
// double-tap). To exit, hold the hands-off button (DPAD DOWN) and then press Y.
// The clutch button belongs to the clutch in manual while in a car. On foot, and
// while the hands-off button is held (the game's hold-DPAD-DOWN map and camera
// view, where X and B have jobs of their own), everything passes untouched; a
// button still held when hands-off is let go stays the game's until released.
// The exception there: in a car, once hands-off has been held long enough for
// the game's view to open (its blur, kViewOpenMs), the gauge button's prompt
// shows and pressing that button shows/hides the gauge; the game doesn't get
// that press.
// One instance, one thread (the input thread).
#pragma once

#include <array>
#include <cstdint>

namespace mt {

namespace shift_timing {
inline constexpr std::uint64_t kTapMs = 250;       // unused for passthrough: a hold stays the plugin's until release
inline constexpr std::uint64_t kTogetherMs = 150;  // both shift buttons this close: the switch
inline constexpr std::uint64_t kPulseMs = 60;      // unused while seated: a tap is never given back to the game
inline constexpr std::uint64_t kViewOpenMs = 300;  // hands-off held this long: the game's blur is full and its
                                                   // buttons show (timed in game), so ours does too
}  // namespace shift_timing

struct ShiftKeys {
    std::uint32_t up = 0;
    std::uint32_t down = 0;
    std::uint32_t clutch = 0;  // 0 = no clutch button
    std::uint32_t hands_off = 0;  // while held, every button is the game's (0 = none)
    std::uint32_t gauge = 0;      // with hands-off held, in a car: show/hide the gauge (0 = none)
    bool gauge_elsewhere = false; // a key shows/hides the gauge (input = keyboard): the view still shows
                                  // the prompt, but no pad button is taken for it
};

struct ShiftContext {
    bool driving = false;  // the player drives a car with a gearbox (found and recent)
    bool in_car = false;   // the player sits in a vehicle (the game's word if known, else `driving`)
    bool manual = false;   // manual mode on, before this reading's switch is applied
    bool gauge = false;    // there is a gauge to show/hide
};

struct ShiftOutput {
    std::uint32_t buttons = 0;  // what the game gets
    std::int32_t shift = 0;     // shifts asked for: + up, - down
    bool toggled = false;       // the switch was pressed: flip manual
    bool clutch = false;        // the clutch is held
    bool gauge_prompt = false;  // hands-off is held in a car with a gauge: show the gauge button's prompt
    bool gauge_toggled = false; // the gauge button was pressed there: show/hide the gauge
};

class ShiftInput {
public:
    explicit ShiftInput(ShiftKeys keys) : keys_(keys) {}

    // One pad reading. `now_ms` is any monotonic millisecond clock.
    ShiftOutput update(std::uint32_t buttons, std::uint64_t now_ms, const ShiftContext& ctx);

private:
    enum class Key : std::uint8_t {
        Up,
        Deciding,  // just pressed: held back while it may still become the switch
        Shift,     // held back until release; a hold is not given to the game
        Passed,    // the game has it
        Switch,    // part of the switch: held back until let go
    };
    struct KeyState {
        Key key = Key::Up;
        std::uint64_t since = 0;        // press time, for Deciding and Shift
        std::uint64_t pulse_until = 0;  // unused while seated
    };

    ShiftKeys keys_;
    std::array<KeyState, 2> state_{};  // [0] up, [1] down
    std::uint64_t hands_off_since_ = 0;  // when hands-off was pressed
    bool hands_off_was_down_ = false;
    bool gauge_was_down_ = false;  // the gauge button, last reading
    bool gauge_ours_ = false;      // its press showed/hid the gauge: hidden from the game until let go
};

// Hide shift-up and shift-down from a stale or concurrent answer while seated.
inline std::uint32_t hide_shift_buttons(std::uint32_t buttons, std::uint32_t up, std::uint32_t down, bool hide) {
    return hide ? (buttons & ~(up | down)) : buttons;
}

}  // namespace mt
