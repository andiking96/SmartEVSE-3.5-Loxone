#if !defined(ESP32) || defined(LOXONE_TCP_READONLY)
#include "loxone_modbus_protocol.h"
namespace loxone_tcp {
static uint16_t get16(const uint8_t* p) {
    return static_cast<uint16_t>((uint16_t(p[0]) << 8) | p[1]);
}
static void put16(uint8_t* p, uint16_t value) {
    p[0] = static_cast<uint8_t>(value >> 8);
    p[1] = static_cast<uint8_t>(value);
}
FrameStatus frameSize(const uint8_t* in, size_t size, size_t& frame) {
    frame = 0;
    if (size < 6) return FrameStatus::NeedMore;
    const uint16_t length = get16(in + 4);
    if (get16(in + 2) != 0 || length < 2 || length > MAX_ADU - 6)
        return FrameStatus::Invalid;
    frame = 6 + length;
    return size < frame ? FrameStatus::NeedMore : FrameStatus::Ready;
}
size_t reply(const uint8_t* in, size_t size, const Registers& snapshot,
             uint8_t* out, size_t capacity) {
    size_t expected;
    if (frameSize(in, size, expected) != FrameStatus::Ready || expected != size ||
        in[6] != UNIT_ID || capacity < 9) return 0;
    const uint8_t fc = in[7];
    uint8_t exception = 0;
    uint16_t start = 0, count = 0;
    if (fc != 3 && fc != 4) exception = 1; // illegal function
    else if (size != 12) exception = 3;
    else {
        start = get16(in + 8);
        count = get16(in + 10);
        if (!count || count > 125) exception = 3;
        else if (size_t(start) + count > REGISTER_COUNT) exception = 2;
        else {
            for (size_t i = start; i < size_t(start) + count; ++i) {
                if (!snapshot.available[i]) { exception = 2; break; }
            }
        }
    }
    const size_t resultSize = exception ? 9 : 9 + size_t(count) * 2;
    if (resultSize > capacity) return 0;
    out[0] = in[0]; out[1] = in[1]; // transaction ID
    out[2] = 0; out[3] = 0;
    put16(out + 4, static_cast<uint16_t>(resultSize - 6));
    out[6] = UNIT_ID;
    out[7] = exception ? uint8_t(fc | 0x80) : fc;
    out[8] = exception ? exception : uint8_t(count * 2);
    if (!exception)
        for (size_t i = 0; i < count; ++i) put16(out + 9 + 2 * i, snapshot.values[start + i]);
    return resultSize;
}
}

#endif
