#include "plugin/vehicle_probe.hpp"

#include <bit>
#include <cstdint>
#include <string_view>

#include "core/config.hpp"
#include "core/game_facts.hpp"
#include "core/shared_state.hpp"
#include "plugin/host_log.hpp"
#include "plugin/plugin_state.hpp"
#include "plugin/vise_util.hpp"

namespace mt::plugin {
namespace {

using namespace mt::game;

const vise_host_api_v1* g_host = nullptr;
vise_handle_t g_tick{};
bool g_natives_live = false;
InVehicle g_last = InVehicle::Unknown;
bool g_last_hidden = false;
std::uint64_t g_last_yes_ms = 0;

bool call(std::uint64_t hash, vise_native_ctx_v1& c) { return call_native(g_host, hash, c); }

// A ped is two 64-bit cells (lo, hi). False when the call failed.
bool ask_about_ped(std::uint64_t hash, std::uint64_t lo, std::uint64_t hi, bool& out) {
    vise_native_ctx_v1 c{};
    c.arg_count = 2;
    c.args[0] = lo;
    c.args[1] = hi;
    if (!call(hash, c) || c.return_count < 1) return false;
    out = static_cast<std::uint32_t>(c.returns[0]) != 0;
    return true;
}

// The ped's speed in m/s (it follows the car it sits in, S4); 0 when the call fails.
float ped_speed(std::uint64_t lo, std::uint64_t hi) {
    vise_native_ctx_v1 c{};
    c.arg_count = 2;
    c.args[0] = lo;
    c.args[1] = hi;
    if (!call(native::kGetEntitySpeed, c) || c.return_count < 1) return 0.0f;
    const float v = std::bit_cast<float>(static_cast<std::uint32_t>(c.returns[0]));
    return v >= 0.0f && v < 1000.0f ? v : 0.0f;
}

// A native with no arguments that returns a bool; false when the call fails.
bool ask_flag(std::uint64_t hash, bool& out) {
    vise_native_ctx_v1 c{};
    if (!call(hash, c) || c.return_count < 1) return false;
    out = static_cast<std::uint32_t>(c.returns[0]) != 0;
    return true;
}

// Whether the game shows a loading screen or has faded the screen out. A call
// that fails counts as not hidden.
bool screen_hidden() {
    bool loading = false, faded = false;
    const bool l = ask_flag(native::kGetIsLoadingScreenActive, loading);
    const bool f = ask_flag(native::kIsScreenFadedOut, faded);
    static bool said = false;
    if ((!l || !f) && !said) {
        said = true;
        MT_WARN("vehicle probe: %s failed; the gauge may show over it",
                !l ? "GET_IS_LOADING_SCREEN_ACTIVE" : "IS_SCREEN_FADED_OUT");
    }
    return (l && loading) || (f && faded);
}

// Disable one control for this frame. False when the call failed.
bool disable_control(std::uint32_t control) {
    vise_native_ctx_v1 c{};
    c.arg_count = 3;
    c.args[0] = 0;  // pad
    c.args[1] = control;
    c.args[2] = 0;  // named control only
    return call(native::kDisableControlAction, c);
}

// While the pad shifts, Y is also Exit Vehicle. Lock only that action, so a
// hold can still answer an in-car prompt. Hands-off leaves exit alone: DOWN
// then Y is the deliberate way out. The lock lasts one frame.
void lock_vehicle_exit(bool seated) {
    const bool want = config().enabled && config().input == InputMode::Gamepad && seated &&
                      !shared().hands_off.load(std::memory_order_relaxed);
    if (!want) {
        shared().exit_locked.store(false, std::memory_order_relaxed);
        return;
    }
    const bool locked = disable_control(native::kInputVehExit);
    disable_control(native::kInputVehPassengerExit);
    shared().exit_locked.store(locked, std::memory_order_relaxed);
    static bool said_ok = false;
    static bool said_fail = false;
    if (locked && !said_ok) {
        said_ok = true;
        MT_INFO("vehicle exit locked while seated; a Y or X hold still reaches the game");
    } else if (!locked && !said_fail) {
        said_fail = true;
        MT_WARN("vehicle exit lock failed; Y and X holds stay hidden so a hold cannot leave the car");
    }
}

InVehicle probe() {
    vise_native_ctx_v1 c{};
    if (!call(native::kPlayerPedId, c) || c.return_count < 2) return InVehicle::Unknown;
    const std::uint64_t lo = c.returns[0], hi = c.returns[1];
    if (lo == 0 && hi == 0) return InVehicle::Unknown;
    shared().road_speed.store(ped_speed(lo, hi));
    bool sitting = false, on_foot = false;
    if (!ask_about_ped(native::kIsPedSittingInAnyVehicle, lo, hi, sitting) ||
        !ask_about_ped(native::kIsPedOnFoot, lo, hi, on_foot))
        return InVehicle::Unknown;
    return in_vehicle_from(sitting, on_foot);
}

void VISE_CALL tick(void* /*user*/, double /*dt*/) {
    if (!g_natives_live) {
        // The script thread hook may come up after init: wait for it.
        int32_t live = 0;
        if (g_host->query_capability(g_host->ctx, sv("natives"), &live) != VISE_OK || !live)
            return;
        g_natives_live = true;
        MT_INFO("vehicle probe: natives live");
    }
    const bool hidden = screen_hidden();
    shared().screen_hidden.store(hidden, std::memory_order_relaxed);
    if (hidden != g_last_hidden) {
        if (config().log) MT_INFO("screen hidden (loading or faded out): %s", hidden ? "yes" : "no");
        g_last_hidden = hidden;
    }
    const InVehicle raw = probe();
    const std::uint64_t now_ms_tick = now_ms();
    if (raw == InVehicle::Yes) g_last_yes_ms = now_ms_tick;
    const InVehicle now = sticky_vehicle(raw, g_last_yes_ms, now_ms_tick);
    shared().in_vehicle.store(static_cast<std::int8_t>(now), std::memory_order_relaxed);
    const bool driving = shared().driving(now_ms_tick);
    lock_vehicle_exit(is_in_car(now, driving));
    if (now != g_last) {
        if (config().log)
            MT_INFO("in a vehicle: %s", now == InVehicle::Yes ? "yes" : now == InVehicle::No ? "no" : "unknown");
        g_last = now;
    }
}

}  // namespace

void vehicle_probe_install(const vise_host_api_v1* host) {
    if (vise_handle_valid(g_tick)) return;
    if (host->invoke_native == nullptr) {
        MT_WARN("vehicle probe: host can't call natives; finding the car from the throttle alone");
        return;
    }
    g_host = host;
    g_natives_live = false;
    g_last = InVehicle::Unknown;
    g_last_yes_ms = 0;
    if (const vise_status_t st = host->register_tick(host->ctx, &tick, nullptr, &g_tick); st != VISE_OK) {
        MT_WARN("vehicle probe: register_tick failed (%s); finding the car from the throttle alone",
                vise_status_name(st));
        g_host = nullptr;
        return;
    }
    // Hidden until the probe can ask the game (the game loads before its scripts run).
    shared().screen_hidden.store(true, std::memory_order_relaxed);
    g_last_hidden = true;
}

void vehicle_probe_shutdown(const vise_host_api_v1* host) {
    if (vise_handle_valid(g_tick)) host->unregister_tick(host->ctx, g_tick);
    g_tick = {};
    g_host = nullptr;
    shared().in_vehicle.store(static_cast<std::int8_t>(InVehicle::Unknown), std::memory_order_relaxed);
    shared().screen_hidden.store(false, std::memory_order_relaxed);
    shared().exit_locked.store(false, std::memory_order_relaxed);
}

}  // namespace mt::plugin
