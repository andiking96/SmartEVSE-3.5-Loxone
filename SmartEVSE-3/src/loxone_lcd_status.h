#pragma once
#include <stdint.h>
#include "main_c.h"

namespace loxone_lcd {
// Presentation only. Never use these values to grant charging or clear faults.
enum class Status : uint8_t { Ready, Charging, Error };
inline Status classify(uint8_t state, uint8_t errorFlags) {
    // LESS_6A represents waiting for available power rather than a hardware fault.
    // Unknown/unsupported states must not be presented as ready.
    if ((errorFlags & uint8_t(~LESS_6A)) != NO_ERROR ||
        state == STATE_D || state == STATE_MODEM_DENIED ||
        state > STATE_MODEM_DENIED) return Status::Error;
    // During C1 the vehicle may continue charging until the normal stop completes.
    if (state == STATE_C || state == STATE_C1) return Status::Charging;
    return Status::Ready;
}
inline const char* firstLine(Status s) {
    switch (s) {
        case Status::Ready: return "READY FOR";
        case Status::Charging: return "CHARGING";
        default: return "ERROR";
    }
}
inline const char* secondLine(Status s) {
    return s == Status::Ready ? "CHARGING" : nullptr;
}
// Original local stop: hold the left key alone for 2 seconds. No key authorizes
// charging or changes the hardware profile. Unsigned subtraction tolerates millis wrap.
struct StopButton {
    uint32_t started = 0;
    bool held = false, fired = false;
    bool update(uint8_t buttons, uint32_t now) {
        if (buttons != 0x06) { held = fired = false; return false; }
        if (!held) { held = true; started = now; return false; }
        if (!fired && uint32_t(now - started) >= 2000u) {
            fired = true;
            return true;
        }
        return false;
    }
};
}
