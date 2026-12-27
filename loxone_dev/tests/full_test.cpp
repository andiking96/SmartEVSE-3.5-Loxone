#include "loxone_lease_protocol.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
using loxone_limiter::Lease;
using loxone_limiter::Result;
using loxone_limiter::leaseReply;
static void testLease() {
    Lease l;
    uint16_t cmd[]={100,0x1234,0xabcd,1,1};
    assert(l.write(100,cmd,5,1000)==Result::Value); // phase is mandatory
    uint16_t phase=2;assert(l.write(110,&phase,1,1000)==Result::Value);
    phase=3;assert(l.write(110,&phase,1,1000)==Result::OK);
    assert(l.phase(1000)==0 && l.cap(1000)==0); // staging alone
    assert(l.write(100,cmd,5,1000)==Result::OK);
    assert(l.cap(1000)==100 && l.activeTag==0x1234abcdu && l.phase(1000)==3);
    uint16_t v=0;
    assert(l.read(108,1000,v)&&v==0x1234);
    assert(l.read(109,1000,v)&&v==0xabcd);
    assert(l.read(110,1000,v)&&v==3);
    assert(l.read(111,1000,v)&&v==3);
    phase=1;assert(l.write(110,&phase,1,1001)==Result::OK);
    assert(l.cap(1001)==0 && l.phase(1001)==3); // actual request only changes on commit
    uint16_t seq=2;
    assert(l.write(104,&seq,1,1002)==Result::OK);
    assert(l.cap(1002)==100 && l.phase(1002)==1);
    assert(l.write(104,&seq,1,2000)==Result::Value); // no duplicate heartbeat
    assert(l.cap(11001)==100);
    assert(l.cap(11002)==0 && l.phase(11002)==0);
    l.tick(11002);
    seq=3;assert(l.write(104,&seq,1,11003)==Result::Value);
    cmd[4]=3;
    assert(l.write(100,cmd,5,11003)==Result::Value); // no phase rearm
    phase=3;assert(l.write(110,&phase,1,11003)==Result::OK);
    assert(l.write(100,cmd,5,11003)==Result::OK);
    uint16_t current=60;assert(l.write(100,&current,1,11004)==Result::OK && l.cap(11004)==60);
    current=160;assert(l.write(100,&current,1,11005)==Result::OK && l.cap(11005)==60);
    uint16_t newTag=0x4567;assert(l.write(101,&newTag,1,11006)==Result::OK && l.cap(11006)==0);
    seq=4;assert(l.write(104,&seq,1,11007)==Result::OK && l.activeTag==0x4567abcdu && l.cap(11007)==160);
    for (uint16_t invalid: {uint16_t(59),uint16_t(161),uint16_t(65535)}) {
        assert(l.write(100,&invalid,1,11008)==Result::Value && l.cap(11008)==160);
    }
    uint16_t stop=0;assert(l.write(103,&stop,1,11009)==Result::OK && l.cap(11009)==0);
    l.invalidate(); assert(!l.cap(11010)&&l.activeTag==0&&l.stagedMask==0&&l.phase(11010)==0);
    seq=5;assert(l.write(104,&seq,1,11011)==Result::Value);
    cmd[1]=0;cmd[2]=0;cmd[3]=1;cmd[4]=5; // OCPP: no RFID token from Loxone
    phase=1;assert(l.write(110,&phase,1,11011)==Result::OK);
    assert(l.write(100,cmd,5,11011)==Result::OK&&l.activeTag==0&&l.phase(11011)==1);
}
static void testFC() {
    Lease l; loxone_tcp::Registers r; uint8_t out[260];
    uint8_t phase[]={0,1,0,0,0,6,1,6,0,110,0,3};
    assert(leaseReply(phase,sizeof(phase),l,0,r,out,sizeof(out))==12);
    uint8_t req[]={0,2,0,0,0,17,1,16,0,100,0,5,10,0,100,0x12,0x34,0xab,0xcd,0,1,0,1};
    assert(leaseReply(req,sizeof(req),l,0,r,out,sizeof(out))==12 && l.cap(0)==100);
    uint8_t read[]={0,3,0,0,0,6,1,3,0,108,0,4};
    assert(leaseReply(read,sizeof(read),l,1,r,out,sizeof(out))==17);
    assert(out[9]==0x12&&out[10]==0x34&&out[11]==0xab&&out[12]==0xcd&&out[14]==3&&out[16]==3);
    uint8_t phase16[]={0,4,0,0,0,9,1,16,0,110,0,1,2,0,1};
    assert(leaseReply(phase16,sizeof(phase16),l,2,r,out,sizeof(out))==12 && l.cap(2)==0);
    phase[11]=2;assert(leaseReply(phase,sizeof(phase),l,3,r,out,sizeof(out))==9 && out[8]==3);
    std::mt19937 rng(42);
    uint8_t fuzz[260];
    for (unsigned i=0;i<100000;++i) {
        size_t n=rng()%261;
        for (size_t j=0;j<n;++j) fuzz[j]=uint8_t(rng());
        size_t result=leaseReply(fuzz,n,l,i,r,out,sizeof(out));
        assert(result<=sizeof(out));
        assert(l.cap(i)==0 || (l.cap(i)>=60 && l.cap(i)<=160));
        assert(l.phase(i)==0 || l.phase(i)==1 || l.phase(i)==3);
    }
}
int main() {testLease(); testFC(); std::puts("PASS: direct 0.1 A current, mandatory 1/3P stage+commit, pause on changed phase, invalid inputs, 32-bit card event, heartbeat, timeout and 100000 synthetic frames. HOST ONLY.");}
