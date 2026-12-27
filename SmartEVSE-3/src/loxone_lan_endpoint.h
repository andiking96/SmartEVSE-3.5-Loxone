#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The address uses the network byte order supplied by esp_netif.
// A link/address event invalidates an existing binding, even on the same IP.
struct LoxoneLanEndpoint {
    uint32_t ip;
    uint32_t generation;
    bool ready() const { return ip != 0; }
    bool same(const LoxoneLanEndpoint& other) const {
        return ip == other.ip && generation == other.generation;
    }
    bool format(char* dst, size_t size, const char* scheme, unsigned port) const {
        if (!ready() || !dst || !size) return false;
        uint8_t bytes[4];
        memcpy(bytes, &ip, sizeof(bytes));
        int n = snprintf(dst, size, "%s://%u.%u.%u.%u:%u", scheme,
                         unsigned(bytes[0]), unsigned(bytes[1]),
                         unsigned(bytes[2]), unsigned(bytes[3]), port);
        return n > 0 && size_t(n) < size;
    }
};
