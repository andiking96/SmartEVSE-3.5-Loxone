#pragma once
#include <stdint.h>
namespace loxone_phase {
// Three hardware choices, with fixed-three distinguished by C2 absent vs always on.
// Bit 0: 0 = deciamperes/phase, 1 = watt budget. 0/1 switchable (C2 AUTO);
// 2/3 fixed 1P (C2 ALWAYS_OFF); 4/5 fixed 3P C2 absent; 6/7 fixed 3P C2 on.
constexpr uint8_t INVALID_PROFILE=255;
constexpr uint16_t MAX_W=11000, NOMINAL_V=230;
constexpr uint32_t UP_DWELL_MS=30000, DOWN_DWELL_MS=10000;
inline bool valid(uint8_t p){return p<8;}
inline bool wattsMode(uint8_t p){return valid(p)&&(p&1);}
inline uint8_t fixedPhase(uint8_t p){return !valid(p)||p<2?0:p<4?1:3;}
inline uint8_t c2Setting(uint8_t p){return !valid(p)?255:p<2?4:p<4?1:p<6?0:3;}
inline uint8_t legacyProfile(uint8_t c2){return c2==4?0:c2==1?2:c2==0?4:c2==3?6:INVALID_PROFILE;}
inline uint16_t limitDA(uint16_t watts,uint8_t phases,uint16_t minimum,uint16_t maximum){
    if(watts>MAX_W||(phases!=1&&phases!=3))return 0;
    if(minimum<60)minimum=60;
    if(maximum>160)maximum=160;
    if(maximum<minimum)return 0;
    uint32_t da=uint32_t(watts)*10/(NOMINAL_V*phases);
    if(da>maximum)da=maximum;
    return da>=minimum?uint16_t(da):0;
}
struct Planner {
    uint8_t selected=0, pending=0;
    uint32_t since=0;
    void reset(){selected=pending=0;since=0;}
    uint8_t update(uint16_t watts,uint16_t minDA,uint16_t maxDA,uint32_t now){
        if(minDA<60)minDA=60;
        if(maxDA>160)maxDA=160;
        if(maxDA<minDA||watts>MAX_W){reset();return 0;}
        const uint32_t minimum1=uint32_t(minDA)*NOMINAL_V/10;
        const uint32_t minimum3=minimum1*3;
        const uint32_t up=minimum3+460;
        if(!selected){selected=watts>=up?3:1;pending=0;return selected;}
        uint8_t target=0;
        if(selected==1&&watts>=up)target=3;
        if(selected==3&&watts>=minimum1&&watts<minimum3)target=1;
        if(!target){pending=0;return selected;}
        if(pending!=target){pending=target;since=now;return selected;}
        if(uint32_t(now-since)>=(target==3?UP_DWELL_MS:DOWN_DWELL_MS)){
            selected=target;pending=0;
        }
        return selected;
    }
};
}
