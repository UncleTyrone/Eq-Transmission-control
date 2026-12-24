#include "core/pad_select.hpp"

namespace mt {

bool PadSelect::observe(std::uintptr_t pad, bool active, std::uint64_t now_ms, bool from_trigger) {
    if (pad == 0) return false;
    if (owner_ == pad) {
        if (active) owner_active_ms_ = now_ms;
        return true;
    }
    if (owner_ == 0) {
        if (!active) return false;
        owner_ = pad;
        owner_active_ms_ = now_ms;
        return true;
    }
    const bool owner_quiet = now_ms >= owner_active_ms_ && now_ms - owner_active_ms_ >= kQuietMs;
    if (from_trigger && active && owner_quiet) {
        owner_ = pad;
        owner_active_ms_ = now_ms;
        return true;
    }
    return false;
}

}  // namespace mt
