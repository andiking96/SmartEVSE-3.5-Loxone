#!/usr/bin/env python3
"""Exercise the actual new LCD functions with stubs; no display, no EVSE hardware."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
src=(root/"SmartEVSE-3/src/glcd.cpp").read_text()
start=src.index("void GLCDHelp(void) {}")
end=src.index("\n#else\n",start)
actual=src[start:end]
stub=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include "loxone_lcd_status.h"
uint8_t State=STATE_A, ErrorFlags=0, OldButtonState=7, LCDTimer=0;
uint16_t BacklightTimer=0;
constexpr uint16_t BACKLIGHT=120;
enum Access { OFF, ON };
unsigned offCalls=0, initCalls=0;
uint32_t now=0;
uint32_t millis(){return now;}
void setAccess(Access a){assert(a==OFF);offCalls++;}
void GLCD_init(){initCalls++;}
std::string screen[8];
void glcd_clrln(unsigned row,unsigned data){assert(row<8&&data==0);screen[row].clear();}
void GLCD_print_buf2(unsigned row,const char* text){assert(row<7);screen[row]=text;screen[row+1]="#";}
'''
test=r'''
void checkDisplay(uint8_t state,uint8_t flags,const char* first,const char* second) {
    for(auto& row:screen)row="old menu";
    State=state; ErrorFlags=flags; GLCD();
    for(unsigned r=0;r<8;++r){
        std::string expected;
        if(second){
            if(r==2)expected=first;
            if(r==4)expected=second;
            if(r==3||r==5)expected="#";
        }else{
            if(r==3)expected=first;
            if(r==4)expected="#";
        }
        assert(screen[r]==expected);
    }
}
int main(){
    checkDisplay(STATE_A,0,"READY FOR","CHARGING");
    checkDisplay(STATE_B1,LESS_6A,"READY FOR","CHARGING");
    checkDisplay(STATE_C,0,"CHARGING",nullptr);
    checkDisplay(STATE_C1,0,"CHARGING",nullptr);
    checkDisplay(STATE_C,RCM_TRIPPED,"ERROR",nullptr);
    checkDisplay(STATE_A,EV_NOCOMM,"ERROR",nullptr);
    GLCDHelp();
    for (uint8_t b: {5,3}) {
        GLCDMenu(b); now+=3000; GLCDMenu(b); GLCDMenu(7);
    }
    assert(offCalls==0&&initCalls==0);
    GLCDMenu(6);now+=1999;GLCDMenu(6);assert(offCalls==0);
    now++;GLCDMenu(6);assert(offCalls==1);
    now+=3000;GLCDMenu(6);assert(offCalls==1);
    GLCDMenu(7);GLCDMenu(2);GLCDMenu(2);assert(initCalls==1);
    assert(offCalls==1);
}
'''
with tempfile.TemporaryDirectory(dir=root/"loxone_dev/tests",prefix=".lcd-integration.") as d:
    p=Path(d)/"test.cpp"
    p.write_text(stub+actual+test)
    exe=Path(d)/"test"
    subprocess.run(["g++","-std=c++11","-Wall","-Wextra","-Werror","-pedantic","-I",str(root/"SmartEVSE-3/src"),str(p),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("PASS: extracted LCD presentation / virtual renderer and retained local stop; menu does not open. HOST ONLY.")
