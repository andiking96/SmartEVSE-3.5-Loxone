#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The address uses the network byte order supplied by esp_netif.
// A link/address event invalidates an existing binding, even on the same IP.
struct LoxoneLanEndpoint {
    uint32_t ip;
    uint32_t generation;
    uint32_t netmask;
    LoxoneLanEndpoint(uint32_t addr=0, uint32_t gen=0, uint32_t mask=0)
        : ip(addr), generation(gen), netmask(mask) {}
    // Only usable IPv4 hosts on the directly connected subnet. Fail closed if
    // DHCP supplied no usable contiguous netmask. Values are network-byte-order.
    bool localPeer(const uint8_t peer[4]) const {
        if (!ready() || !peer || peer[0] == 0 || peer[0] == 127 || peer[0] >= 224) return false;
        uint8_t maskBytes[4]; memcpy(maskBytes, &netmask, 4);
        const uint32_t mask = (uint32_t(maskBytes[0])<<24)|(uint32_t(maskBytes[1])<<16)|
                              (uint32_t(maskBytes[2])<<8)|maskBytes[3];
        const uint32_t host = ~mask;
        if (!mask || host < 3 || (host & (host+1u))) return false;
        uint32_t candidate; memcpy(&candidate, peer, 4);
        return (candidate & netmask) == (ip & netmask) &&
               candidate != ip && (candidate & ~netmask) != 0 &&
               (candidate & ~netmask) != ~netmask;
    }
    bool ready() const { return ip != 0; }
    bool same(const LoxoneLanEndpoint& other) const {
        return ip == other.ip && generation == other.generation && netmask == other.netmask;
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
