/*
 * Experimental additive Modbus TCP adapter. Only test profiles enable it.
 * Limiter profile can update a bounded, time-limited RAM request; no actuation here.
 * No hardware validation, never calls setState, setAccess, SetCurrent or MBclient.
 */
#if defined(LOXONE_TCP_READONLY)
#include <Arduino.h>
#if defined(LOXONE_TCP_ETHERNET)
#include "ch390.h"
#else
#include <WiFi.h>
#endif
#include <string.h>
#include "network_common.h"
#include "esp32.h"
#include "meter.h"
#include "loxone_modbus_protocol.h"
#include "loxone_modbus_tcp.h"
#if defined(LOXONE_LIMITER_TEST)
#include "loxone_lease_protocol.h"
#include "loxone_limiter_esp.h"
#if defined(LOXONE_COMPLETE)
#include "loxone_writer.h"
#endif
#include "freertos/FreeRTOS.h"
#endif

extern uint8_t State, ErrorFlags, pilot, Nr_Of_Phases_Charging, RCmon;
extern uint16_t Balanced[NR_EVSES], MaxCurrent;
extern int8_t TempEVSE;
extern AccessStatus_t AccessStatus;
#if defined(LOXONE_COMPLETE)
extern uint8_t OcppMode;
#endif

namespace {
using namespace loxone_tcp;
constexpr size_t MAX_BUFFER = 4 * MAX_ADU;
constexpr unsigned MAX_CLIENTS = 2;
constexpr uint64_t IDLE_MS = 30000;
static mg_connection* listener = nullptr;
#if defined(LOXONE_TCP_ETHERNET)
static LoxoneLanEndpoint bound = {0, 0};
#else
static uint32_t boundIp = 0;
#endif
static uint32_t lastTry = 0;

#if defined(LOXONE_LIMITER_TEST)
static portMUX_TYPE requestMux = portMUX_INITIALIZER_UNLOCKED;
static loxone_limiter::Lease loxoneLeaseRequest;
static LoxoneLanEndpoint requestEndpoint = {0, 0};
#if defined(LOXONE_COMPLETE)
static loxone_limiter::WriterClaim writerClaim;
static uint32_t tagEvent = 0;
static uint8_t tagBytes[7] = {}, tagLength = 0;
static bool tagValid = false;
static bool writerAllowed(const mg_connection* c, const LoxoneLanEndpoint& endpoint) {
    return !c->rem.is_ip6 && endpoint.localPeer(c->rem.ip);
}
static uint32_t writerAddress(const mg_connection* c) {
    uint32_t ip; memcpy(&ip, c->rem.ip, sizeof(ip)); return ip;
}
// Called only with a validated complete ADU. 6 = server device busy.
static size_t busyReply(const uint8_t* in, uint8_t* out) {
    if (in[6] != UNIT_ID) return 0;
    memcpy(out, in, 4);
    out[4]=0; out[5]=3; out[6]=in[6]; out[7]=in[7]|0x80; out[8]=6;
    return 9;
}
#endif
static bool meterSeen = false;
static uint8_t meterType = 0, meterAddress = 0;
static uint32_t meterAt = 0;

static void syncRequest(LoxoneLanEndpoint endpoint, uint32_t now) {
    if (!endpoint.ready() || !requestEndpoint.same(endpoint)) {
        loxoneLeaseRequest.invalidate();
#if defined(LOXONE_COMPLETE)
        writerClaim.clear();
#endif
        requestEndpoint = endpoint;
    }
#if defined(LOXONE_COMPLETE)
    if (writerClaim.expire(now)) loxoneLeaseRequest.invalidate();
#endif
    loxoneLeaseRequest.tick(now);
}
#endif

// Diagnostic snapshot only: upstream telemetry is shared across multiple tasks.
// It is not a synchronized safety input. No actuation is allowed in this adapter.
Registers sample() {
    Registers r;
    r.put(0, State);
    r.put(1, ErrorFlags);
    r.put(2, pilot != PILOT_12V);
    r.put(3, State == STATE_C);
    r.put(4, Balanced[0]); // upstream current command; not a new writable Loxone setpoint
    r.put(7, Nr_Of_Phases_Charging); // selected phases, not measured phases
    r.put(9, static_cast<uint16_t>(static_cast<int16_t>(TempEVSE)));
    if (EVMeter.Type == EM_EASTRON3P || EVMeter.Type == EM_EASTRON3P_INV) {
        r.put(10, static_cast<uint16_t>(EVMeter.Irms[0]));
        r.put(11, static_cast<uint16_t>(EVMeter.Irms[1]));
        r.put(12, static_cast<uint16_t>(EVMeter.Irms[2]));
        r.put(13, static_cast<uint16_t>(EVMeter.PowerMeasured));
        r.put32(14, EVMeter.EnergyCharged);
        r.put32(16, EVMeter.Import_active_energy);
        r.put(22, static_cast<uint16_t>(EVMeter.Power[0]));
        r.put(23, static_cast<uint16_t>(EVMeter.Power[1]));
        r.put(24, static_cast<uint16_t>(EVMeter.Power[2]));
    }
    r.put(20, static_cast<uint16_t>(AccessStatus)); // existing access enum, not RFID-specific auth
    r.put(21, EVMeter.Timeout); // raw countdown only (also initialized on boot)
    r.put(25, EVMeter.Type);
    r.put(26, MaxCurrent);
    r.put(27, RCmon);
#if defined(LOXONE_COMPLETE)
    r.put(28, OcppMode);
    r.put(29, loxonePlannedPhases());
    portENTER_CRITICAL(&requestMux);
    r.put(30, uint16_t(tagEvent>>16));
    r.put(31, uint16_t(tagEvent));
    r.put(32, tagLength);
    for (unsigned i=0; i<4; i++) {
        const unsigned k=2*i;
        const uint16_t hi = k<tagLength ? tagBytes[k] : 0;
        const uint16_t lo = k+1<tagLength ? tagBytes[k+1] : 0;
        r.put(33+i, (hi<<8)|lo);
    }
    r.put(37, tagValid);
    r.put(38, loxonePhaseProfile);
    r.put(39, loxonePendingProfile());
    r.put(40, loxoneProfileReady());
    r.put(41, loxoneVehiclePresent());
    portEXIT_CRITICAL(&requestMux);
#endif
    return r;
}
void touch(mg_connection* c) {
    static_assert(MG_DATA_SIZE >= sizeof(uint64_t), "Mongoose conn data too small");
    const uint64_t now = mg_millis();
    memcpy(c->data, &now, sizeof(now));
}
void handle(mg_connection* c, int ev, void*) {
    if (ev == MG_EV_CLOSE && c == listener) {
        listener = nullptr;
#if !defined(LOXONE_TCP_ETHERNET)
        boundIp = 0;
#endif
    }
    if (ev == MG_EV_ACCEPT) {
#if defined(LOXONE_COMPLETE)
        if (!writerAllowed(c, bound)) { c->is_closing = 1; return; }
#endif
        unsigned clients = 0;
        for (auto* p = c->mgr->conns; p; p = p->next)
            if (p->fn == handle && p->is_accepted && !p->is_closing) ++clients;
        if (clients > MAX_CLIENTS) c->is_closing = 1;
        else touch(c);
    }
    if (!c->is_accepted || c->is_closing) return;
#if defined(LOXONE_TCP_ETHERNET)
    if (!bound.same(ch390_lan_endpoint())) {
        c->is_closing = 1;
        return;
    }
#endif
    if (ev == MG_EV_POLL) {
        uint64_t last = 0;
        memcpy(&last, c->data, sizeof(last));
        if (mg_millis() - last >= IDLE_MS) c->is_closing = 1;
    }
    if (ev != MG_EV_READ || c->is_closing) return;
    if (c->recv.len > MAX_BUFFER || c->send.len > MAX_BUFFER) {
        c->is_closing = 1; return;
    }
    // Handles fragmented and coalesced TCP ADUs, with strict bounds.
    for (unsigned i = 0; i < 32 && c->recv.len; ++i) {
        size_t frame = 0;
        auto status = frameSize(c->recv.buf, c->recv.len, frame);
        if (status == FrameStatus::NeedMore) break;
        if (status == FrameStatus::Invalid) { c->is_closing = 1; break; }
        uint8_t out[MAX_ADU];
#if defined(LOXONE_LIMITER_TEST)
        auto snapshot = sample();
        const auto endpoint = ch390_lan_endpoint();
#if defined(LOXONE_COMPLETE)
        // RFID and write access are confined to the directly attached subnet.
        const bool localWriter = writerAllowed(c, endpoint);
        if (!localWriter) {
            for (unsigned i=30;i<=37;i++) snapshot.available[i] = false;
        }
#endif
        portENTER_CRITICAL(&requestMux);
        const uint32_t now = millis();
        syncRequest(endpoint, now);
        size_t len = 0;
        if (endpoint.ready() && bound.same(endpoint)) {
#if defined(LOXONE_COMPLETE)
            const uint8_t fc = c->recv.buf[7];
            const bool writing = fc == 6 || fc == 16;
            if (writing && !localWriter) {
                // Modbus exception; read-only parser rejects every write, no mutation.
                len = reply(c->recv.buf, frame, snapshot, out, sizeof(out));
            } else if (writing && !writerClaim.allows(writerAddress(c))) {
                len = busyReply(c->recv.buf, out);
            } else {
                len = loxone_limiter::leaseReply(c->recv.buf, frame, loxoneLeaseRequest, now, snapshot, out, sizeof(out));
                if (writing && len == 12 && out[7] == fc) {
                    const uint16_t base = (uint16_t(c->recv.buf[8])<<8) | c->recv.buf[9];
                    const uint16_t count = fc == 6 ? 1 :
                        (uint16_t(c->recv.buf[10])<<8) | c->recv.buf[11];
                    const bool committed = base <= 104 && uint32_t(base)+count > 104;
                    writerClaim.accepted(writerAddress(c), committed, now);
                }
            }
#else
            len = loxone_limiter::leaseReply(c->recv.buf, frame, loxoneLeaseRequest, now, snapshot, out, sizeof(out));
#endif
        }
        portEXIT_CRITICAL(&requestMux);
#else
        const size_t len = reply(c->recv.buf, frame, sample(), out, sizeof(out));
#endif
        if (!len || c->send.len + len > MAX_BUFFER || !mg_send(c, out, len)) {
            c->is_closing = 1; break;
        }
        mg_iobuf_del(&c->recv, 0, frame);
        touch(c);
    }
    // Never leave an arbitrary backlog unprocessed; complete ADUs beyond batch limit close.
    size_t extra = 0;
    if (!c->is_closing && frameSize(c->recv.buf, c->recv.len, extra) != FrameStatus::NeedMore)
        c->is_closing = 1;
}
}
#if defined(LOXONE_LIMITER_TEST)
#if defined(LOXONE_COMPLETE)
LoxoneRequest loxoneRequestSnapshot() {
    const auto endpoint = ch390_lan_endpoint();
    portENTER_CRITICAL(&requestMux);
    const uint32_t now = millis();
    syncRequest(endpoint, now);
    const LoxoneRequest v = {loxoneLeaseRequest.cap(now), tagEvent, tagValid && loxoneLeaseRequest.fresh(now) && loxoneLeaseRequest.activeTag == tagEvent && loxoneLeaseRequest.activeRun, loxoneLeaseRequest.fresh(now), loxoneLeaseRequest.phase(now), loxoneLeaseRequest.power(now), loxoneLeaseRequest.activePowerMode};
    portEXIT_CRITICAL(&requestMux);
    return v;
}
void loxoneTagSeen(const uint8_t uid[8], bool revokeLease) {
    uint32_t event = 0;
    const bool generated = mg_random(&event, sizeof(event));
    portENTER_CRITICAL(&requestMux);
    if (!generated || !event || event == tagEvent) {
        tagValid = false;
        loxoneLeaseRequest.invalidate();
        portEXIT_CRITICAL(&requestMux);
        return;
    }
    tagEvent = event;
    memset(tagBytes, 0, sizeof(tagBytes));
    if (uid[0] == 1) {
        tagLength = (uid[5] == 0 && uid[6] == 0) ? 4 : 6;
        memcpy(tagBytes, uid+1, tagLength);
    } else {
        tagLength = (uid[4] == 0 && uid[5] == 0 && uid[6] == 0) ? 4 : 7;
        memcpy(tagBytes, uid, tagLength);
    }
    tagValid = true;
    if (revokeLease) loxoneLeaseRequest.invalidate();
    portEXIT_CRITICAL(&requestMux);
}
void loxoneTagClear() {
    portENTER_CRITICAL(&requestMux);
    tagValid = false;
    loxoneLeaseRequest.invalidate();
    tagLength = 0;
    memset(tagBytes, 0, sizeof(tagBytes));
    portEXIT_CRITICAL(&requestMux);
}
#endif
uint16_t loxoneLeaseLimit() {
    const auto endpoint = ch390_lan_endpoint();
    portENTER_CRITICAL(&requestMux);
    const uint32_t now = millis();
    syncRequest(endpoint, now);
    const uint16_t limit = loxoneLeaseRequest.cap(now);
    portEXIT_CRITICAL(&requestMux);
    return limit;
}
void loxoneMeterSeen(uint8_t type, uint8_t address) {
    portENTER_CRITICAL(&requestMux);
    meterSeen = true; meterType = type; meterAddress = address; meterAt = millis();
    portEXIT_CRITICAL(&requestMux);
}
bool loxoneMeterFresh(uint8_t type, uint8_t address) {
    portENTER_CRITICAL(&requestMux);
    const bool fresh = meterSeen && meterType == type && meterAddress == address &&
        uint32_t(millis()-meterAt) < uint32_t(COMM_EVTIMEOUT)*1000u;
    if (meterSeen && uint32_t(millis()-meterAt) >= uint32_t(COMM_EVTIMEOUT)*1000u) meterSeen = false;
    portEXIT_CRITICAL(&requestMux);
    return fresh;
}
#endif

void loxoneModbusPoll(mg_mgr& manager) {
#if defined(LOXONE_TCP_ETHERNET)
    const auto now = ch390_lan_endpoint();
    if (!now.ready() || !bound.same(now)) {
        bool closing = false;
        for (auto* p = manager.conns; p; p = p->next) {
            if (p->fn == handle) { p->is_closing = 1; closing = true; }
        }
        if (closing) return;  // Let Mongoose finish closing before rebinding.
        bound = now;
    }
    if (!now.ready() || listener || uint32_t(millis() - lastTry) < 2000) return;
    lastTry = millis();
    char url[48];
    if (now.format(url, sizeof(url), "tcp", 502))
        listener = mg_listen(&manager, url, handle, nullptr);
#else
    // Serve only the connected station interface (not the WiFi setup AP).
    const IPAddress addr = WiFi.localIP();
    const uint32_t ip = static_cast<uint32_t>(addr);
    const bool ready = WIFImode == 1 && WiFi.isConnected() && ip != 0;
    if (listener && (!ready || boundIp != ip)) {
        for (auto* p = manager.conns; p; p = p->next)
            if (p->fn == handle) p->is_closing = 1;
        // Wait for MG_EV_CLOSE to clear listener before reopening.
        return;
    }
    if (!ready || listener || uint32_t(millis() - lastTry) < 2000) return;
    lastTry = millis();
    char url[48];
    snprintf(url, sizeof(url), "tcp://%u.%u.%u.%u:502",
             unsigned(addr[0]), unsigned(addr[1]), unsigned(addr[2]), unsigned(addr[3]));
    listener = mg_listen(&manager, url, handle, nullptr);
    if (listener) boundIp = ip;
#endif
}
#endif
