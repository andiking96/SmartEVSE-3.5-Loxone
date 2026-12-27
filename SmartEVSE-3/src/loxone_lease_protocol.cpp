#if !defined(ESP32) || defined(LOXONE_LIMITER_TEST)
#include "loxone_lease_protocol.h"
#include <string.h>
namespace loxone_limiter {
static uint16_t u16(const uint8_t* p) { return uint16_t((uint16_t(p[0])<<8)|p[1]); }
static void be16(uint8_t* p,uint16_t v){p[0]=uint8_t(v>>8);p[1]=uint8_t(v);}
static size_t err(const uint8_t* in,uint8_t* out,uint8_t reason){
    memcpy(out,in,4);be16(out+4,3);out[6]=in[6];out[7]=uint8_t(in[7]|0x80);
    out[8]=reason;return 9;
}
size_t leaseReply(const uint8_t* in,size_t size,Lease& lease,uint32_t now,
                  const loxone_tcp::Registers& telemetry,uint8_t* out,size_t capacity){
    using namespace loxone_tcp;
    lease.tick(now);
    size_t frame=0;
    if(!out || frameSize(in,size,frame)!=FrameStatus::Ready || frame!=size || in[6]!=UNIT_ID || capacity<9) return 0;
    const uint8_t fc=in[7];
    if(fc==3 || fc==4){
        if(size!=12) return err(in,out,3);
        uint16_t base=u16(in+8),count=u16(in+10);
        if(!count || count>125) return err(in,out,3);
        if(base<100) return reply(in,size,telemetry,out,capacity);
        #if defined(LOXONE_COMPLETE)
        if(base>114 || count>115u-base) return err(in,out,2);
#else
        if(base>107 || count>108u-base) return err(in,out,2);
#endif
        size_t n=9+2*size_t(count);
        if(n>capacity) return 0;
        memcpy(out,in,4);be16(out+4,uint16_t(n-6));out[6]=in[6];out[7]=fc;out[8]=uint8_t(2*count);
        for(unsigned i=0;i<count;++i){
            uint16_t v=0;if(!lease.read(uint16_t(base+i),now,v))return err(in,out,2);
            be16(out+9+2*i,v);
        }
        return n;
    }
    if(fc!=6 && fc!=16)return err(in,out,1);
    if(capacity<12)return 0;
    uint16_t base=0,count=0,values[5]={};
    if(fc==6){if(size!=12)return err(in,out,3);base=u16(in+8);count=1;values[0]=u16(in+10);}
    else{
        if(size<13)return err(in,out,3);
        base=u16(in+8);count=u16(in+10);
        if(!count||count>123||in[12]!=2u*count||size!=13u+2u*count)return err(in,out,3);
#if defined(LOXONE_COMPLETE)
        if (!((base==110 || base==112) && count==1) &&
            (count>5||base<100||base>104||count>105u-base)) return err(in,out,2);
#else
        if(count>5||base<100||base>104||count>105u-base)return err(in,out,2);
#endif
        for(unsigned i=0;i<count;++i)values[i]=u16(in+13+2*i);
    }
    Result r=lease.write(base,values,count,now);
    if(r!=Result::OK)return err(in,out,uint8_t(r));
    memcpy(out,in,12);be16(out+4,6);return 12;
}
}

#endif
