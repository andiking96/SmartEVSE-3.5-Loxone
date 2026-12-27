#include "loxone_lease_protocol.h"
#include "loxone_lan_endpoint.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace loxone_limiter;
using namespace loxone_tcp;

static size_t send6(Lease& l, uint16_t a, uint16_t v, uint32_t t, uint8_t* out) {
    uint8_t req[]={1,2,0,0,0,6,1,6,uint8_t(a>>8),uint8_t(a),uint8_t(v>>8),uint8_t(v)};
    return leaseReply(req,sizeof req,l,t,Registers{},out,MAX_ADU);
}
static size_t send16(Lease& l,uint16_t current,uint16_t auth,uint16_t ph,uint16_t run,uint16_t seq,uint32_t t,uint8_t* out){
    uint8_t req[]={1,2,0,0,0,17,1,16,0,100,0,5,10,
        uint8_t(current>>8),uint8_t(current),uint8_t(auth>>8),uint8_t(auth),uint8_t(ph>>8),uint8_t(ph),uint8_t(run>>8),uint8_t(run),uint8_t(seq>>8),uint8_t(seq)};
    return leaseReply(req,sizeof req,l,t,Registers{},out,MAX_ADU);
}
int main() {
    Lease l; uint8_t out[MAX_ADU]={};
    assert(!l.cap(0));
    assert(send6(l,104,1,0,out)==9 && out[8]==3);
    assert(send6(l,100,160,1,out)==12);
    assert(send6(l,103,1,2,out)==12);
    assert(!l.cap(2));
    assert(send6(l,104,1,3,out)==12 && l.cap(3)==160);
    assert(send6(l,104,1,1000,out)==9 && out[8]==3);
    assert(send6(l,100,100,1001,out)==12 && l.cap(1001)==100);
    assert(send6(l,100,160,1002,out)==12 && l.cap(1002)==100);
    assert(send6(l,104,2,1003,out)==12 && l.cap(1003)==160);
    assert(send6(l,100,161,1004,out)==9 && out[8]==3 && l.cap(1004)==160);
    assert(send6(l,100,59,1004,out)==9 && out[8]==3);
    assert(send6(l,101,1,1004,out)==9 && out[8]==2);
    assert(send6(l,102,3,1004,out)==9 && out[8]==2);
    assert(send6(l,103,0,1005,out)==12 && !l.cap(1005));
    assert(send6(l,103,1,1006,out)==12 && !l.cap(1006));
    assert(send6(l,104,3,1007,out)==12 && l.cap(1007)==160);
    assert(send16(l,60,1,3,1,4,1008,out)==9 && l.cap(1008)==160);
    assert(send16(l,60,0,0,1,4,1009,out)==12 && l.cap(1009)==60);
    assert(l.cap(11008)==60 && !l.cap(11009));
    l.tick(11009);
    assert(send6(l,104,5,11010,out)==9);
    assert(send16(l,120,0,0,1,5,11011,out)==12 && l.cap(11011)==120);
    l.invalidate(); // LAN generation changes
    assert(!l.cap(11012) && !l.stagedMask);
    assert(send16(l,160,0,0,1,5,11013,out)==9 && !l.cap(11013));
    assert(send16(l,160,0,0,1,65535,0xfffffff0,out)==12);
    assert(send6(l,104,0,10,out)==12 && l.cap(10)==160);
    assert(!l.cap(10010));
    l.tick(10010);
    assert(send16(l,100,0,0,1,1,10011,out)==12);
    assert(send6(l,100,0,10012,out)==12 && !l.cap(10012));
    uint8_t rd[]={0,9,0,0,0,6,1,3,0,100,0,8};
    assert(leaseReply(rd,sizeof rd,l,10012,Registers{},out,sizeof out)==25 && out[8]==16);
    // Fuzz valid buffers of random lengths, including malformed MBAP.
    uint32_t x=17; auto rnd=[&](){x=x*1664525u+1013904223u;return x;};
    for(unsigned i=0;i<100000;++i) {
        uint8_t bytes[280]; size_t n=rnd()%sizeof bytes;
        for(size_t j=0;j<n;++j) bytes[j]=uint8_t(rnd()>>16);
        if(n>=8 && i%4==0){bytes[2]=bytes[3]=0;bytes[4]=uint8_t((n-6)>>8);bytes[5]=uint8_t(n-6);bytes[6]=1;bytes[7]=uint8_t(i%17);}
        const size_t cap=rnd()%sizeof out;
        const auto result=leaseReply(bytes,n,l,10013+i,Registers{},out,cap);
        assert(result<=cap && l.cap(10013+i)<=160);
    }
    LoxoneLanEndpoint ep{0,0}; char address[48];
    assert(!ep.ready());
    uint8_t raw[4]={192,0,2,23};memcpy(&ep.ip,raw,4);
    assert(ep.format(address,sizeof address,"tcp",502) && !strcmp(address,"tcp://192.0.2.23:502"));
    LoxoneLanEndpoint bounce=ep;++bounce.generation;assert(!bounce.same(ep));
    std::cout<<"PASS: lease FC06/FC16, rejected auth/phase writes, transactional validation, stop, rearm, timeout, sequence/millis wrap, endpoint format, 100000 synthetic frames. HOST ONLY.\n";
}
