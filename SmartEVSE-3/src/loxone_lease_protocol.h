#pragma once
#include "loxone_lease.h"
#include "loxone_modbus_protocol.h"
namespace loxone_limiter {
size_t leaseReply(const uint8_t* in,size_t size,Lease& lease,uint32_t now,
                  const loxone_tcp::Registers& telemetry,uint8_t* out,size_t capacity);
}
