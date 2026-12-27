#include "loxone_lan_endpoint.h"
#include "loxone_writer.h"
#include <cassert>
#include <cstring>
#include <cstdio>
static uint32_t raw(const uint8_t bytes[4]) { uint32_t v; memcpy(&v, bytes, 4); return v; }
int main() {
    // RFC 5737 documentation addresses only; no real installation data.
    const uint8_t own[]={192,0,2,23}, a[]={192,0,2,31}, b[]={192,0,2,80};
    const uint8_t other[]={198,51,100,2}, mask24[]={255,255,255,0};
    const uint8_t network[]={192,0,2,0}, broadcast[]={192,0,2,255};
    const uint8_t noncontiguous[]={255,0,255,0}, mask32[]={255,255,255,255};
    const uint8_t zero[]={0,0,0,0}, multicast[]={224,0,0,1};
    LoxoneLanEndpoint lan(raw(own),5,raw(mask24));
    assert(lan.localPeer(a) && lan.localPeer(b));
    assert(!lan.localPeer(other) && !lan.localPeer(own) && !lan.localPeer(network) && !lan.localPeer(broadcast));
    assert(!lan.localPeer(zero) && !lan.localPeer(multicast));
    auto changed=lan; changed.netmask=raw(noncontiguous);
    assert(!lan.same(changed) && !changed.localPeer(a));
    changed.netmask=raw(mask32);assert(!changed.localPeer(a));
    changed.netmask=0;assert(!changed.localPeer(a));
    changed=lan;changed.ip=0;assert(!changed.localPeer(a));
    using namespace loxone_limiter;
    WriterClaim claim;
    assert(claim.allows(raw(a)) && claim.allows(raw(b)) && !claim.allows(0));
    claim.accepted(raw(a),false,100);
    assert(claim.allows(raw(a)) && !claim.allows(raw(b)));
    claim.accepted(raw(b),true,1000);assert(claim.owner==raw(a) && claim.since==100);
    claim.accepted(raw(a),false,9000);assert(claim.since==100);
    assert(!claim.expire(10099) && claim.expire(10100) && claim.allows(raw(b)));
    claim.accepted(raw(b),false,10101);claim.accepted(raw(b),true,10500);
    assert(claim.since==10500 && !claim.expire(20499) && claim.expire(20500));
    claim.accepted(raw(a),true,0xfffffff0u);
    assert(!claim.expire(9983u) && claim.expire(9984u));
    puts("PASS: LAN peer filtering, mask/net/broadcast rejection, writer ownership, expiry and wrap (host only).");
}
