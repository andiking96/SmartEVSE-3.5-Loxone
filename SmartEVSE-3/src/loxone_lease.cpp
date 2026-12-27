#if !defined(ESP32) || defined(LOXONE_LIMITER_TEST)
#include "loxone_lease.h"
namespace loxone_limiter {
Result Lease::write(uint16_t base, const uint16_t* values, size_t count, uint32_t now) {
    tick(now);
    if (!values || count == 0) return Result::Value;
#if defined(LOXONE_COMPLETE)
    // Separate phase staging register preserves the existing 100-104 command block.
    if (base == 110 && count == 1) {
        const uint16_t v = values[0];
        if (v != 1 && v != 3) return Result::Value;
        stagedPhase = uint8_t(v);
        stagedMask |= 16;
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
            if (p.stagedMask != 31) return Result::Value;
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
            p.activePhase = p.stagedPhase;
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
    case 105: value=(fresh(now)?1:0)|(haveSeq?2:0)|(cap(now)?4:0); break;
    case 106: value=!fresh(now)?1:!activeRun?2:!activeCurrent?4:0; break;
    #if defined(LOXONE_COMPLETE)
    case 108: value=fresh(now)?uint16_t(activeTag>>16):0; break;
    case 109: value=fresh(now)?uint16_t(activeTag):0; break;
    case 110: value=stagedPhase; break;
    case 111: value=phase(now); break;
#endif
    case 107: value=cap(now); break; // remote cap only, not physically available/allowed current
    default: return false;
    }
    return true;
}
}

#endif
