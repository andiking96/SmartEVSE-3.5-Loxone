// Exhaustive Modbus command-domain and well-formed frame boundary tests.
// Host only: no power electronics or target timing is measured.
#include "loxone_lease_protocol.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <array>
using namespace loxone_limiter;
using namespace loxone_tcp;
static constexpr uint32_t now=1234;
static Lease armed() {
    Lease l; uint16_t p=3; uint16_t v[]={100,0x1234,0xabcd,1,7};
    assert(l.write(110,&p,1,now)==Result::OK);
    assert(l.write(100,v,5,now)==Result::OK);
    return l;
}
static void be(uint8_t* p,uint16_t v) {p[0]=uint8_t(v>>8);p[1]=uint8_t(v);}
static void unchanged(const Lease& l,const Lease& orig) {
    assert(l.stagedCurrent==orig.stagedCurrent&&l.activeCurrent==orig.activeCurrent);
    assert(l.stagedTag==orig.stagedTag&&l.activeTag==orig.activeTag);
    assert(l.stagedPhase==orig.stagedPhase&&l.activePhase==orig.activePhase);
    assert(l.stagedPowerW==orig.stagedPowerW&&l.activePowerW==orig.activePowerW&&l.activePowerMode==orig.activePowerMode);
    assert(l.stagedRun==orig.stagedRun&&l.activeRun==orig.activeRun);
    assert(l.sequence==orig.sequence&&l.haveSeq==orig.haveSeq&&l.armed==orig.armed);
    assert(l.stagedMask==orig.stagedMask&&l.committedAt==orig.committedAt);
}
static void exhaustive() {
    const Lease orig=armed(); Registers reg; uint8_t out[MAX_ADU];
    for (uint32_t val=0;val<=65535;val++) for (uint16_t address : {uint16_t(100),uint16_t(103),uint16_t(110)}) {
        Lease l=orig; uint8_t request[]={0x12,0x34,0,0,0,6,1,6,0,0,0,0};
        be(request+8,address);be(request+10,uint16_t(val));
        const bool ok=address==100 ? (val==0||(val>=60&&val<=160)) : address==103 ? val<=1 : (val==1||val==3);
        size_t n=leaseReply(request,sizeof(request),l,now,reg,out,sizeof(out));
        assert(n==(ok?12:9)); assert(out[0]==0x12&&out[1]==0x34);
        if (!ok) { assert(out[7]==0x86&&out[8]==3);unchanged(l,orig); }
        else { assert(!memcmp(request,out,12));
            // No rising current or restart until a new explicit commit. A phase change stops the old request.
            uint16_t expected=address==100 ? uint16_t(val<100?val:100) : address==103 ? uint16_t(val?100:0) : uint16_t(val==3?100:0);
            assert(l.cap(now)==expected && l.committedAt==orig.committedAt && l.phase(now)==3);
        }
    }
}
static void shapes() {
    const Lease orig=armed(); Registers reg; reg.put(0,0x5678); reg.put(1,0x1234);
    std::mt19937 rng(20261227); std::array<uint8_t,MAX_ADU> in{};
    for(unsigned i=0;i<200000;++i){
        Lease l=orig; size_t n=8+(rng()%(MAX_ADU-7));
        for(size_t j=0;j<n;++j) in[j]=uint8_t(rng());
        in[2]=in[3]=0;be(in.data()+4,uint16_t(n-6));in[6]=1;
        in[7]=std::array<uint8_t,8>{{3,4,6,16,1,5,15,23}}[rng()%8];
        if(n>=12){be(in.data()+8,uint16_t(rng()%116));be(in.data()+10,uint16_t(rng()%128));}
        if(in[7]==16 && n>=13 && (rng()&1)) in[12]=uint8_t(n-13);
        const size_t capacity=rng()%(MAX_ADU+1);std::array<uint8_t,MAX_ADU+2> sentinels;sentinels.fill(0xa5);
        size_t result=leaseReply(in.data(),n,l,now,reg,sentinels.data()+1,capacity);
        assert(result<=capacity&&sentinels[0]==0xa5&&sentinels[capacity+1]==0xa5);
        if (result) {
            uint8_t* out=sentinels.data()+1;
            assert(result>=9&&result==size_t(6+((unsigned(out[4])<<8)|out[5])));
            assert(out[0]==in[0]&&out[1]==in[1]&&out[2]==0&&out[3]==0&&out[6]==1);
            assert(out[7]==in[7]||out[7]==uint8_t(in[7]|0x80));
            if(out[7]&0x80) unchanged(l,orig);
        } else unchanged(l,orig);
        assert(!l.cap(now)||(l.cap(now)>=60&&l.cap(now)<=160));
        assert(l.phase(now)==0||l.phase(now)==1||l.phase(now)==3);
        assert(l.cap(now+WATCHDOG_MS)==0);
    }
}
int main(){exhaustive();shapes();std::puts("PASS: 196608 exhaustive FC06 values and 200000 valid-MBAP shaped frames, response bounds, transactional rejection, timeout. HOST ONLY.");}
