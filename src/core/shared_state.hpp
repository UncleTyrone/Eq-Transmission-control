// State shared between the plugin's threads: the input thread (the runner's
// SDL thread), the physics thread(s) running the gearbox update, and the
// script tick. Atomics only: no locks anywhere, and nothing here blocks.
// What "driving" and "in a car" mean, as pure functions so they are tested.
#pragma once

#include <atomic>
#include <bit>
#include <cstdint>

namespace mt {

// The game's word on whether the player sits in a vehicle (spike S4), or
// unknown while the probe has no answer (natives not live, a call failed).
enum class InVehicle : std::int8_t { Unknown = -1, No = 0, Yes = 1 };

// The vehicle probe's answer from the two natives: seated and not on foot.
// Getting in or out, both read false: that counts as not in a vehicle.
inline InVehicle in_vehicle_from(bool sitting, bool on_foot) {
    return sitting && !on_foot ? InVehicle::Yes : InVehicle::No;
}

// A player gearbox not updated for this long no longer counts as driving
// when the probe has no seated answer.
inline constexpr std::uint64_t kPlayerFreshMs = 300;

// While the game says the player is seated, a longer gap still counts: a
// hitch or a missed gearbox step must not hide the gauge or pass Y through.
inline constexpr std::uint64_t kPlayerSeatedFreshMs = 2000;

// A probe "out" this soon after a seated answer is treated as a miss.
inline constexpr std::uint64_t kSeatHoldMs = 500;

// Hold a seated answer across a brief probe miss (natives failing, a single
// tick that reads getting-in/out).
inline InVehicle sticky_vehicle(InVehicle raw, std::uint64_t last_yes_ms, std::uint64_t now_ms) {
    if (raw == InVehicle::Yes) return InVehicle::Yes;
    if (last_yes_ms != 0 && now_ms >= last_yes_ms && now_ms - last_yes_ms < kSeatHoldMs) return InVehicle::Yes;
    return raw;
}

// Whether the player drives a car with a gearbox right now: the game does
// not say they're out of a vehicle, and their gearbox was found and updated
// recently. (Manual-6's driving().)
inline bool is_driving(InVehicle in, std::uint64_t player, std::uint64_t player_seen_ms, std::uint64_t now_ms) {
    const std::uint64_t fresh = in == InVehicle::Yes ? kPlayerSeatedFreshMs : kPlayerFreshMs;
    return in != InVehicle::No && player != 0 && now_ms >= player_seen_ms && now_ms - player_seen_ms < fresh;
}

// Whether the gauge shows: while driving, and not while the game shows a
// loading screen or has faded the screen out (spike S5: the player is seated
// and the car updating before the loading screen goes), and not when the
// player hid it (the gauge button in the hold-DOWN view).
inline bool gauge_shown(bool driving, bool screen_hidden, bool switched_on = true) {
    return driving && !screen_hidden && switched_on;
}

// Whether the player sits in a car, for the clutch button: the game's word
// when it has one, else whether they drive.
inline bool is_in_car(InVehicle in, bool driving) {
    return in == InVehicle::Unknown ? driving : in == InVehicle::Yes;
}

// The clutch replaces the gearbox's drive state only when it holds a state
// the game itself uses (0..4); anything else is left alone.
inline bool clutch_may_replace(std::int32_t drive_state) {
    return drive_state >= 0 && drive_state <= 4;
}

// A float in an atomic word (std::atomic<float> is fine too, but this keeps
// every field lock-free on every compiler).
class AtomicFloat {
public:
    void store(float v) { bits_.store(std::bit_cast<std::uint32_t>(v), std::memory_order_relaxed); }
    float load() const { return std::bit_cast<float>(bits_.load(std::memory_order_relaxed)); }

private:
    std::atomic<std::uint32_t> bits_{0};
};

struct SharedState {
    // Set once an input path hides buttons; without it the plugin never shifts.
    std::atomic<bool> input_ready{false};

    // Input thread → physics thread.
    std::atomic<bool> manual{false};
    std::atomic<std::int32_t> pending{0};  // shifts asked for and not yet applied: + up, - down
    std::atomic<bool> clutch{false};       // the clutch button is held (manual, in a car)
    AtomicFloat rt;                        // right trigger 0..1, for finding the player's car

    // Input thread → script tick and HUD.
    std::atomic<bool> gauge_on{true};       // the player hasn't hidden the gauge
    std::atomic<bool> gauge_prompt{false};  // hands-off is held in a car: show the gauge button's prompt
    std::atomic<bool> hands_off{false};     // the hands-off button is held: exit stays available

    // HUD → input thread.
    std::atomic<bool> gauge_ready{false};  // a gauge is registered, so the gauge button has a job

    // Physics thread → everyone.
    std::atomic<std::uint64_t> player{0};          // the player's gearbox (its address), 0 = none
    std::atomic<std::uint64_t> player_seen_ms{0};  // when it was last updated
    std::atomic<std::int32_t> held{-1};            // gear index held in manual, -1 = none yet
    std::atomic<bool> restart_in_first{false};     // left the car: next manual hold starts in first
    std::atomic<std::int32_t> gear{0};             // the player's driver gear (-1 R, 0 N, 1..), for the HUD
    AtomicFloat rpm;                               // the player's engine speed, rpm, for the HUD
    AtomicFloat top_rpm;                           // the player's limiter (top speed), rpm, for the HUD

    // Script tick → everyone.
    std::atomic<std::int8_t> in_vehicle{static_cast<std::int8_t>(InVehicle::Unknown)};
    AtomicFloat road_speed;  // the player's speed in m/s (GET_ENTITY_SPEED), 0 when unknown
    std::atomic<bool> screen_hidden{false};  // a loading screen is up or the screen is faded out
    std::atomic<bool> exit_locked{false};    // vehicle exit is disabled this seat: holds may reach the game

    // Event counters for the log (the script tick logs what changed).
    std::atomic<std::uint32_t> toggles{0};
    std::atomic<std::uint32_t> refused{0};
    std::atomic<std::uint32_t> players_found{0};

    InVehicle vehicle() const { return static_cast<InVehicle>(in_vehicle.load(std::memory_order_relaxed)); }

    bool driving(std::uint64_t now_ms) const {
        return is_driving(vehicle(), player.load(std::memory_order_relaxed),
                          player_seen_ms.load(std::memory_order_relaxed), now_ms);
    }

    // Shift buttons follow the short freshness window even while seated, so a
    // pause that stops the gearbox gives Y and X back within kPlayerFreshMs.
    // The gauge keeps the longer seated window.
    bool driving_for_input(std::uint64_t now_ms) const {
        const InVehicle in = vehicle();
        const std::uint64_t seen = player_seen_ms.load(std::memory_order_relaxed);
        const std::uint64_t player_key = player.load(std::memory_order_relaxed);
        return in != InVehicle::No && player_key != 0 && now_ms >= seen && now_ms - seen < kPlayerFreshMs;
    }

    // The switch was pressed: flip manual and start from the gear in.
    void toggle() {
        manual.store(!manual.load(std::memory_order_relaxed), std::memory_order_relaxed);
        held.store(-1, std::memory_order_relaxed);
        pending.store(0, std::memory_order_relaxed);
        restart_in_first.store(false, std::memory_order_relaxed);
        toggles.fetch_add(1, std::memory_order_relaxed);
    }

    // A different gearbox became the player's. Parked, the next hold starts
    // in first; a moving car keeps the gear it is already in.
    void new_player(std::uint64_t gearbox) {
        player.store(gearbox, std::memory_order_relaxed);
        held.store(-1, std::memory_order_relaxed);
        pending.store(0, std::memory_order_relaxed);
        restart_in_first.store(true, std::memory_order_relaxed);
        players_found.fetch_add(1, std::memory_order_relaxed);
    }

    // Confirmed out of the car: forget the held gear so the next entry is first.
    void left_vehicle() {
        player.store(0, std::memory_order_relaxed);
        held.store(-1, std::memory_order_relaxed);
        pending.store(0, std::memory_order_relaxed);
        restart_in_first.store(true, std::memory_order_relaxed);
    }
};

}  // namespace mt
