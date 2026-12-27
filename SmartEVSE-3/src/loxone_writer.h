#pragma once
#include <stdint.h>
#include "loxone_lease.h"

namespace loxone_limiter {
struct WriterClaim {
    uint32_t owner=0, since=0;
    bool expire(uint32_t now) {
        if (owner && uint32_t(now-since) >= WATCHDOG_MS) { clear(); return true; }
        return false;
    }
    void clear() { owner=0; since=0; }
    bool allows(uint32_t ip) const { return ip && (!owner || owner==ip); }
    void accepted(uint32_t ip, bool committed, uint32_t now) {
        if (!allows(ip)) return;
        if (!owner || committed) since=now;
        owner=ip;
    }
};
}
