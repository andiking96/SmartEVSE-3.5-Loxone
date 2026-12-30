#include <cassert>
#include <cstring>
#include <cstdio>
#include <initializer_list>
#include "loxone_lcd_status.h"
#define GLCD_HIRES_FONT
#define GLCD_FULL_CHARSET
#include "font2.cpp"
using namespace loxone_lcd;
static unsigned textWidth(const char* s) {
    unsigned width=0;
    for (; *s; ++s) {
        const auto glyph=font2[static_cast<unsigned char>(*s)][0];
        assert(glyph>0 && glyph<=11);
        width += glyph+2;
    }
    return width ? width-2 : 0;
}
int main() {
    for (unsigned state=0;state<256;++state) {
        for (unsigned flags=0;flags<256;++flags) {
            auto result=classify(state,flags);
            const bool error=(flags & 254)!=0 || state==STATE_D ||
                             state==STATE_MODEM_DENIED || state>STATE_MODEM_DENIED;
            const bool charge=state==STATE_C || state==STATE_C1;
            assert(result==(error?Status::Error:charge?Status::Charging:Status::Ready));
        }
    }
    assert(std::strcmp(firstLine(Status::Ready),"READY FOR")==0);
    assert(std::strcmp(secondLine(Status::Ready),"CHARGING")==0);
    assert(std::strcmp(firstLine(Status::Charging),"CHARGING")==0);
    assert(std::strcmp(firstLine(Status::Error),"ERROR")==0);
    for(auto status : {Status::Ready,Status::Charging,Status::Error}) {
        assert(textWidth(firstLine(status))<=128);
        if (secondLine(status)) assert(textWidth(secondLine(status))<=128);
        else assert(status!=Status::Ready);
    }
    StopButton stop;
    for(uint8_t b=0;b<8;++b) {
        if(b==0x06) continue;
        assert(!stop.update(b,0)); assert(!stop.update(b,3000));
    }
    assert(!stop.update(6,50)); assert(!stop.update(6,2049));
    assert(stop.update(6,2050)); assert(!stop.update(6,6000));
    assert(!stop.update(7,6001)); assert(!stop.update(6,6010));
    assert(!stop.update(5,7000)); assert(!stop.update(6,8000));
    assert(!stop.update(6,9999)); assert(stop.update(6,10000));
    assert(!stop.update(7,0xfffffff0u));
    assert(!stop.update(6,0xfffffff5u));
    assert(!stop.update(6,0xfffffff5u+1999u));
    assert(stop.update(6,0xfffffff5u+2000u));
    assert(!stop.update(6,0xfffffff5u+2100u));
    std::puts("PASS: 65536 state/flag combinations, LCD strings/font widths, local stop key incl. timer wrap. HOST ONLY.");
}
