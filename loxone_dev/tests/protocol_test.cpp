#include "loxone_modbus_protocol.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <array>
using namespace loxone_tcp;

std::vector<uint8_t> req(uint8_t fc, uint16_t address, uint16_t count, uint8_t unit=1) {
    return {0xab, 0xcd, 0, 0, 0, 6, unit, fc, uint8_t(address >> 8), uint8_t(address),
            uint8_t(count >> 8), uint8_t(count)};
}
bool exception(const std::vector<uint8_t>& in, const Registers& r, uint8_t code) {
    std::array<uint8_t, MAX_ADU> out{};
    auto n = reply(in.data(), in.size(), r, out.data(), out.size());
    return n == 9 && out[0]==0xab && out[1]==0xcd && out[4]==0 && out[5]==3 &&
           out[6]==1 && out[7] == (in[7] | 0x80) && out[8]==code;
}
int main() {
    Registers r;
    r.put(0, 2); r.put(1, 0); r.put(2, 1); r.put(3, 1); r.put(4, 160);
    r.put(7, 3); r.put(9, uint16_t(int16_t(-7))); r.put(10, 157);
    r.put(11, 158); r.put(12, 156); r.put(13, 10800);
    r.put32(14, 8420); r.put32(16, 1234567); r.put(20, 1);
    r.put(21, 60); r.put(22, 3550); r.put(23, 3600); r.put(24, 3650);
    r.put(25, 4); r.put(26, 16); r.put(27, 1);
    std::array<uint8_t, MAX_ADU> out{};
    auto check=[&](std::vector<uint8_t> query, const std::vector<uint8_t>& expected) {
        size_t n = reply(query.data(), query.size(), r, out.data(), out.size());
        assert(n == expected.size());
        for (size_t i=0; i<n; ++i) assert(out[i] == expected[i]);
    };
    check(req(3, 0, 5), {0xab,0xcd,0,0,0,13,1,3,10,0,2,0,0,0,1,0,1,0,160});
    check(req(4, 9, 2), {0xab,0xcd,0,0,0,7,1,4,4,0xff,0xf9,0,157});
    check(req(3, 16, 2), {0xab,0xcd,0,0,0,7,1,3,4,0x00,0x12,0xd6,0x87});
    check(req(3, 27, 1), {0xab,0xcd,0,0,0,5,1,3,2,0,1});
    for (uint8_t fc : {uint8_t(5),uint8_t(6),uint8_t(15),uint8_t(16),uint8_t(22),uint8_t(23),uint8_t(43)}) {
        assert(exception(req(fc,4,160),r,1));
    }
    for (uint16_t address : {5,6,8,18,19,28,65535}) assert(exception(req(3,address,1),r,2));
    assert(exception(req(3,4,2),r,2)); // crossing reserved address
    assert(exception(req(3,27,2),r,2));
    assert(exception(req(3,0,0),r,3)); assert(exception(req(3,0,126),r,3));
    auto badSize = req(3,0,1); badSize.resize(8); badSize[5]=2;
    assert(exception(badSize,r,3));
    size_t frame=0;
    auto q=req(3,0,1);
    for(size_t n=0;n<q.size();++n) assert(frameSize(q.data(),n,frame)==FrameStatus::NeedMore);
    assert(frameSize(q.data(),q.size(),frame)==FrameStatus::Ready && frame==12);
    auto concat=q; concat.insert(concat.end(),q.begin(),q.end());
    assert(frameSize(concat.data(),concat.size(),frame)==FrameStatus::Ready && frame==12);
    assert(reply(concat.data(),concat.size(),r,out.data(),out.size())==0);
    assert(reply(concat.data(),frame,r,out.data(),out.size())==11);
    assert(reply(concat.data()+frame,concat.size()-frame,r,out.data(),out.size())==11);
    for (uint8_t unit : {0,2,255}) {
        auto wrong=req(3,0,1,unit);
        assert(reply(wrong.data(),wrong.size(),r,out.data(),out.size())==0);
    }
    auto invalid=q; invalid[3]=1;
    assert(frameSize(invalid.data(),invalid.size(),frame)==FrameStatus::Invalid);
    invalid=q; invalid[4]=1; invalid[5]=0;
    assert(frameSize(invalid.data(),invalid.size(),frame)==FrameStatus::Invalid);
    invalid=q; invalid[5]=1;
    assert(frameSize(invalid.data(),invalid.size(),frame)==FrameStatus::Invalid);
    assert(reply(q.data(),q.size(),r,out.data(),8)==0);
    assert(reply(q.data(),q.size(),r,out.data(),10)==0);
    // Fuzz all possible address values, counts and FCs deterministically.
    for(unsigned a=0;a<65536;a++) {
        auto fuzz=req(3,uint16_t(a),uint16_t((a%130)+1));
        auto n=reply(fuzz.data(),fuzz.size(),r,out.data(),out.size());
        assert(n>=9 && n<=MAX_ADU);
    }
    for(unsigned f=0;f<=255;f++) {
        auto fuzz=req(uint8_t(f),0,1);
        auto n=reply(fuzz.data(),fuzz.size(),r,out.data(),out.size());
        assert(n==(f==3||f==4?11:9));
    }
    for(unsigned i=0;i<100000;++i) {
        std::array<uint8_t,MAX_ADU> bytes{};
        uint32_t v=i+7;
        for(auto& b:bytes) { v = v*1664525u+1013904223u; b=uint8_t(v>>24); }
        size_t n=i%bytes.size();
        if (n>=6 && (i%2)==0) { bytes[2]=0;bytes[3]=0;bytes[4]=0;bytes[5]=uint8_t(n>7?n-6:2); }
        if (n>=7 && (i%3)==0) bytes[6]=UNIT_ID;
        if (frameSize(bytes.data(),n,frame)==FrameStatus::Ready) {
            assert(frame>=8 && frame<=MAX_ADU && frame<=n);
            const auto sent=reply(bytes.data(),frame,r,out.data(),out.size());
            assert(sent<=MAX_ADU);
        }
    }
    puts("PASS: FC03/04, read mapping, signed/32-bit encoding, rejected writes, reserved/range checks, malformed MBAP, fragmentation/coalescing, unit ID, output bounds; deterministic address/FC sweep and 100000 frame fuzz cases.");
}
