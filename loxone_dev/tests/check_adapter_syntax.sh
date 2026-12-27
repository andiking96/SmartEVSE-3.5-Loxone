#!/usr/bin/env bash
# Host syntax check only; actual vendored Mongoose header, hardware/Arduino declarations stubbed.
set -euo pipefail
cd "$(dirname "$0")/../.."
d="$(mktemp -d "$PWD/loxone_dev/tests/.syntax.XXXXXXXX")"
trap 'rm -rf "$d"' EXIT
cp SmartEVSE-3/src/loxone_modbus_tcp.cpp "$d/"
cat > "$d/Arduino.h" <<'STUB'
#pragma once
#include <stdint.h>
#include <stdio.h>
unsigned long millis();
STUB
cat > "$d/WiFi.h" <<'STUB'
#pragma once
#include <stdint.h>
class IPAddress {
public:
    operator uint32_t() const;
    uint8_t operator[](int) const;
};
class WifiMock {
public:
    IPAddress localIP();
    bool isConnected();
};
extern WifiMock WiFi;
STUB
cat > "$d/network_common.h" <<'STUB'
#pragma once
#include "mongoose.h"
extern uint8_t WIFImode;
class webServerRequest;
extern webServerRequest* request;
STUB
cat > "$d/esp32.h" <<'STUB'
#pragma once
#include <stdint.h>
#include "main_c.h"
#define NR_EVSES 8
#define COMM_EVTIMEOUT 64
#define PILOT_12V 12
enum AccessStatus_t { OFF, ON, PAUSE };
STUB
cat > "$d/ch390.h" <<'STUB'
#pragma once
#include "loxone_lan_endpoint.h"
LoxoneLanEndpoint ch390_lan_endpoint();
STUB
cat > "$d/meter.h" <<'STUB'
#pragma once
#include <stdint.h>
#define EM_EASTRON3P 4
#define EM_EASTRON3P_INV 5
struct Meter {
    uint8_t Type, Timeout;
    int16_t Irms[3], Power[3], PowerMeasured;
    int32_t EnergyCharged, Import_active_energy;
};
extern Meter EVMeter;
STUB
g++ -std=c++11 -Wall -Wextra -Werror -fsyntax-only -DLOXONE_TCP_READONLY=1 \
    -I "$d" -I SmartEVSE-3/src "$d/loxone_modbus_tcp.cpp"
g++ -std=c++11 -Wall -Wextra -Werror -fsyntax-only -DLOXONE_TCP_READONLY=1 -DLOXONE_TCP_ETHERNET=1 \
    -I "$d" -I SmartEVSE-3/src "$d/loxone_modbus_tcp.cpp"
mkdir -p "$d/freertos"
cat > "$d/freertos/FreeRTOS.h" <<'STUB'
#pragma once
struct portMUX_TYPE {};
#define portMUX_INITIALIZER_UNLOCKED {}
void portENTER_CRITICAL(portMUX_TYPE*);
void portEXIT_CRITICAL(portMUX_TYPE*);
STUB
g++ -std=c++11 -Wall -Wextra -Werror -fsyntax-only -DLOXONE_TCP_READONLY=1 -DLOXONE_TCP_ETHERNET=1 -DLOXONE_LIMITER_TEST=1 \
    -I "$d" -I SmartEVSE-3/src "$d/loxone_modbus_tcp.cpp"
echo 'PASS (Ethernet read-only and limiter branches): syntax of adapter against real vendored Mongoose header and mocked ESP32 declarations (NOT ESP32 compilation).'

g++ -std=c++11 -Wall -Wextra -Werror -fsyntax-only -DLOXONE_TCP_READONLY=1 -DLOXONE_TCP_ETHERNET=1 -DLOXONE_LIMITER_TEST=1 -DLOXONE_COMPLETE=1 \
    -I "$d" -I SmartEVSE-3/src "$d/loxone_modbus_tcp.cpp"
echo 'PASS: full candidate adapter host syntax (ESP32 stubs).'
