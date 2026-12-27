/*
 * SmartEVSE Loxone Edition - experimental, read-only Modbus TCP protocol core.
 * MIT; see accompanying upstream LICENSE.
 * No EVSE actuation or RTU forwarding. No dynamic allocation.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace loxone_tcp {
constexpr size_t MAX_ADU = 260;
constexpr uint8_t UNIT_ID = 1;
#if defined(LOXONE_COMPLETE)
constexpr size_t REGISTER_COUNT = 42;
#else
constexpr size_t REGISTER_COUNT = 28;
#endif
struct Registers {
    uint16_t values[REGISTER_COUNT] = {};
    bool available[REGISTER_COUNT] = {};
    void put(size_t index, uint16_t value) {
        if (index < REGISTER_COUNT) { values[index] = value; available[index] = true; }
    }
    void put32(size_t index, int32_t value) {
        if (index < REGISTER_COUNT - 1) {
            uint32_t bits = static_cast<uint32_t>(value);
            put(index, static_cast<uint16_t>(bits >> 16));
            put(index + 1, static_cast<uint16_t>(bits));
        }
    }
};
enum class FrameStatus { NeedMore, Ready, Invalid };
FrameStatus frameSize(const uint8_t* in, size_t size, size_t& frame);
// One complete TCP frame; returns 0 if malformed or unexpected unit (no broadcast).
// Valid FC03/FC04 only. Every write and unsupported function is rejected.
size_t reply(const uint8_t* in, size_t size, const Registers& snapshot,
             uint8_t* out, size_t capacity);
}
