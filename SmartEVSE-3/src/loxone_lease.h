#pragma once
#include <stdint.h>
#include <stddef.h>

namespace loxone_limiter {
constexpr uint32_t WATCHDOG_MS = 10000;
constexpr uint16_t MIN_DA = 60, MAX_DA = 160;
enum class Result : uint8_t { OK = 0, Address = 2, Value = 3 };
struct Lease {
    uint16_t stagedCurrent = 0, activeCurrent = 0, sequence = 0;
#if defined(LOXONE_COMPLETE)
    // Registers 100/107 carry deciamperes, as in the original limiter profile.
    uint32_t stagedTag = 0, activeTag = 0;
    uint8_t stagedPhase = 0, activePhase = 0;
    uint16_t stagedPowerW = 0, activePowerW = 0;
    bool activePowerMode = false;
#endif
    bool stagedRun = false, activeRun = false, haveSeq = false, armed = false;
    uint8_t stagedMask = 0;
    uint32_t committedAt = 0;
    bool fresh(uint32_t now) const { return armed && uint32_t(now - committedAt) < WATCHDOG_MS; }
    void invalidate() {
        stagedCurrent = activeCurrent = 0;
        stagedRun = activeRun = armed = false;
        stagedMask = 0;
#if defined(LOXONE_COMPLETE)
        stagedTag = activeTag = 0;
        stagedPhase = activePhase = 0;
        stagedPowerW = activePowerW = 0; activePowerMode = false;
#endif
    }
    void tick(uint32_t now) { if (armed && !fresh(now)) invalidate(); }
    uint16_t cap(uint32_t now) const { return fresh(now) && activeRun ? activeCurrent : 0; }
#if defined(LOXONE_COMPLETE)
    uint8_t phase(uint32_t now) const { return fresh(now) && !activePowerMode ? activePhase : 0; }
    uint16_t power(uint32_t now) const { return fresh(now) && activeRun && activePowerMode ? activePowerW : 0; }
#endif
    Result write(uint16_t base, const uint16_t* values, size_t count, uint32_t now);
    bool read(uint16_t addr, uint32_t now, uint16_t& value) const;
};
}
