#include "loxone_phase_policy.h"
#include "loxone_lease_protocol.h"
#include <cassert>
#include <cstdio>
using namespace loxone_phase;
using namespace loxone_limiter;
using namespace loxone_tcp;
static void budget(){
    for(unsigned w=0;w<=65535;w++)for(unsigned ph=1;ph<=3;ph+=2){
        uint16_t da=limitDA(w,ph,60,160);
        assert(!da||(da>=60&&da<=160&&uint32_t(da)*ph*NOMINAL_V<=w*10u));
        if(w>11000)assert(!da);
    }
    assert(limitDA(1380,1,60,160)==60);
    assert(limitDA(1379,1,60,160)==0);
    assert(limitDA(4140,3,60,160)==60);
    assert(limitDA(4139,3,60,160)==0);
    assert(limitDA(11000,3,60,160)==159);
    assert(limitDA(11000,2,60,160)==0);
    assert(limitDA(7000,3,80,100)==100);
    assert(limitDA(7000,3,170,160)==0);
    for(uint8_t p=0;p<8;p++){
        assert(valid(p));assert(wattsMode(p)==bool(p&1));
        assert(c2Setting(p)==(p<2?4:p<4?1:p<6?0:3));
        assert(fixedPhase(p)==(p<2?0:p<4?1:3));
        assert(legacyProfile(c2Setting(p))==(p&~1));
    }
    assert(!valid(255)&&legacyProfile(2)==255);
}
static void planning(){
    Planner p;assert(p.update(2000,60,160,1)==1);
    assert(p.update(4600,60,160,100)==1);
    assert(p.update(4500,60,160,200)==1); // breaks upward dwell
    assert(p.update(4600,60,160,300)==1);
    assert(p.update(4600,60,160,30299)==1);
    assert(p.update(4600,60,160,30300)==3);
    assert(p.update(4139,60,160,31000)==3); // power gate gives zero while waiting
    assert(limitDA(4139,3,60,160)==0);
    assert(p.update(4139,60,160,40999)==3);
    assert(p.update(4139,60,160,41000)==1);
    assert(p.update(0,60,160,42000)==1);
    p.reset();assert(p.update(9000,60,160,1)==3);
    p.reset();assert(p.update(2000,60,160,0xfffffff0u)==1);
    assert(p.update(4600,60,160,0xfffffff1u)==1);
    assert(p.update(4600,60,160,0xfffffff1u+UP_DWELL_MS)==3);
    assert(!p.update(9000,170,160,42000));
}
static void lease(){
    Lease l; Registers reg; uint8_t out[MAX_ADU]; uint16_t w=2000;
    uint16_t auth[]={0xcafe,0xace1,1,1};
    assert(l.write(112,&w,1,1)==Result::OK);
    assert(l.write(101,auth,4,1)==Result::OK);
    assert(l.activePowerMode&&l.power(1)==2000&&l.cap(1)==0&&l.phase(1)==0);
    w=8000;assert(l.write(112,&w,1,2)==Result::OK&&l.power(2)==2000);
    uint16_t seq=2;assert(l.write(104,&seq,1,3)==Result::OK&&l.power(3)==8000);
    w=1000;assert(l.write(112,&w,1,4)==Result::OK&&l.power(4)==1000);
    w=11001;assert(l.write(112,&w,1,4)==Result::Value&&l.power(4)==1000);
    uint16_t v=0;assert(l.read(112,4,v)&&v==1000);assert(l.read(113,4,v)&&v==1000);assert(l.read(114,4,v)&&v==1);
    assert(l.write(104,&seq,1,5)==Result::Value);
    uint16_t phase=1;assert(l.write(110,&phase,1,6)==Result::OK&&!l.power(6));
    seq=3;assert(l.write(104,&seq,1,6)==Result::Value); // manual incomplete
    uint16_t current=120;assert(l.write(100,&current,1,7)==Result::OK);
    assert(l.write(104,&seq,1,8)==Result::OK&&!l.activePowerMode&&l.cap(8)==120);
    // FC16 with one power register; FC06 and FC16 share stage/commit logic.
    uint8_t req[]={0,1,0,0,0,9,1,16,0,112,0,1,2,0x23,0x28};
    assert(leaseReply(req,sizeof(req),l,9,reg,out,sizeof(out))==12&&!l.cap(9));
    seq=4;assert(l.write(104,&seq,1,10)==Result::OK&&l.power(10)==9000);
    assert(!l.power(10010));l.tick(10010);
    seq=5;assert(l.write(104,&seq,1,10011)==Result::Value);
    w=0;assert(l.write(112,&w,1,10011)==Result::OK);
    auth[3]=5;assert(l.write(101,auth,4,10011)==Result::OK&&!l.power(10011));
    for(uint32_t n=0;n<=65535;n++){
        Lease t=l;uint16_t value=uint16_t(n);
        assert(t.write(112,&value,1,10012)==(n<=11000?Result::OK:Result::Value));
        assert(t.power(10012)==0);
    }
}
int main(){budget();planning();lease();std::puts("PASS: power budget domain, profiles, 1/3P hysteresis/dwell, time wrap, new and legacy lease, timeout. HOST ONLY.");}
