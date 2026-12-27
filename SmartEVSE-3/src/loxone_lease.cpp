#if !defined(ESP32) || defined(LOXONE_LIMITER_TEST)
#include "loxone_lease.h"
#if defined(LOXONE_COMPLETE)
#include "loxone_phase_policy.h"
#endif
namespace loxone_limiter {
Result Lease::write(uint16_t base, const uint16_t* values, size_t count, uint32_t now) {
    tick(now);
    if (!values || count == 0) return Result::Value;
#if defined(LOXONE_COMPLETE)
    // Separate watt command; staging a different command domain cannot retain a live manual grant.
    if (base == 112 && count == 1) {
        const uint16_t v=values[0];
        if (v>loxone_phase::MAX_W) return Result::Value;
        stagedPowerW=v; stagedMask=(stagedMask & ~uint8_t(17)) | 32;
        stagedCurrent=0; stagedPhase=0;
        if (!activePowerMode) activeRun=false;
        if (v<activePowerW) activePowerW=v;
        return Result::OK;
    }
    // Separate phase staging register preserves the existing 100-104 command block.
    if (base == 110 && count == 1) {
        const uint16_t v = values[0];
        if (v != 1 && v != 3) return Result::Value;
        stagedPhase = uint8_t(v);
        stagedMask = (stagedMask & ~uint8_t(32)) | 16;
        stagedPowerW=0;
        if(activePowerMode) activeRun=false;
        // A changed phase request must never keep charging on the previous selection.
        if (stagedPhase != activePhase) activeRun = false;
        return Result::OK;
    }
#endif
    if (base < 100 || base > 104 || count > size_t(105-base)) return Result::Address;
    Lease p = *this;
    // Full profile uses 101/102 as tag challenge words; old test profile reserves them.
    for (size_t i = 0; i < count; ++i) {
        const auto v = values[i];
        switch (base+i) {
        case 100:
            if (v && (v < MIN_DA || v > MAX_DA)) return Result::Value;
            p.stagedCurrent = v; p.stagedMask |= 1;
#if defined(LOXONE_COMPLETE)
            p.stagedMask &= ~uint8_t(32); p.stagedPowerW=0;
            if(p.activePowerMode) p.activeRun=false;
#endif
            if (v < p.activeCurrent) p.activeCurrent = v;
            break;
        case 101:
#if defined(LOXONE_COMPLETE)
            p.stagedTag = (p.stagedTag & 0xFFFFu) | (uint32_t(v)<<16);
            p.stagedMask |= 4;
            if (p.stagedTag != p.activeTag) p.activeRun = false;
            break;
        case 102:
            p.stagedTag = (p.stagedTag & 0xFFFF0000u) | v;
            p.stagedMask |= 8;
            if (p.stagedTag != p.activeTag) p.activeRun = false;
            break;
#else
        case 102:
            if (base != 100 || count != 5) return Result::Address;
            if (v != 0) return Result::Value;
            break;
#endif
        case 103:
            if (v > 1) return Result::Value;
            p.stagedRun = v; p.stagedMask |= 2;
            if (!v) p.activeRun = false;
            break;
        case 104:
            #if defined(LOXONE_COMPLETE)
            if (p.stagedMask != 31 && p.stagedMask != 46) return Result::Value;
#else
            if (p.stagedMask != 3) return Result::Value;
#endif
            if (p.haveSeq) {
                uint16_t delta = uint16_t(v-p.sequence);
                if (!delta || (p.armed && delta >= 0x8000)) return Result::Value;
            }
            p.sequence = v; p.haveSeq = true; p.armed = true;
            p.committedAt = now; p.activeCurrent = p.stagedCurrent; p.activeRun = p.stagedRun;
#if defined(LOXONE_COMPLETE)
            p.activeTag = p.stagedTag;
            p.activePowerMode = (p.stagedMask == 46);
            p.activePhase = p.activePowerMode ? 0 : p.stagedPhase;
            p.activePowerW = p.activePowerMode ? p.stagedPowerW : 0;
            if(p.activePowerMode) p.activeCurrent=0;
#endif
            break;
        default: return Result::Address;
        }
    }
    *this = p;
    return Result::OK;
}
bool Lease::read(uint16_t address, uint32_t now, uint16_t& value) const {
    switch (address) {
    case 100: value=stagedCurrent; break;
    case 101:
#if defined(LOXONE_COMPLETE)
        value=uint16_t(stagedTag>>16); break;
    case 102: value=uint16_t(stagedTag); break;
#else
    case 102: value=0; break;
#endif
    case 103: value=stagedRun; break;
    case 104: value=sequence; break;
    #if defined(LOXONE_COMPLETE)
    case 105: value=(fresh(now)?1:0)|(haveSeq?2:0)|((cap(now)||power(now))?4:0); break;
    case 106: value=!fresh(now)?1:!activeRun?2:!(activePowerMode?activePowerW:activeCurrent)?4:0; break;
    #else
    case 105: value=(fresh(now)?1:0)|(haveSeq?2:0)|(cap(now)?4:0); break;
    case 106: value=!fresh(now)?1:!activeRun?2:!activeCurrent?4:0; break;
    #endif
    #if defined(LOXONE_COMPLETE)
    case 108: value=fresh(now)?uint16_t(activeTag>>16):0; break;
    case 109: value=fresh(now)?uint16_t(activeTag):0; break;
    case 110: value=stagedPhase; break;
    case 111: value=phase(now); break;
    case 112: value=stagedPowerW; break;
    case 113: value=power(now); break;
    case 114: value=fresh(now)?(activePowerMode?1:0):2; break;
#endif
    case 107: value=cap(now); break; // remote cap only, not physically available/allowed current
    default: return false;
    }
    return true;
}
}

#endif
