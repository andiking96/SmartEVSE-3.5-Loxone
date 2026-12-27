from pathlib import Path
import tempfile, subprocess, re
root=Path(__file__).resolve().parents[2]
src=(root/'SmartEVSE-3/src/main.cpp').read_text()
m=re.search(r'static uint16_t loxoneLocalLimit\(\) \{.*?\n\}',src,re.S)
assert m
stub=r'''
#include <stdint.h>
#include <cassert>
#include <atomic>
#include <iostream>
#include "loxone_phase_policy.h"
#define LOXONE_COMPLETE 1
enum {OFF,ON,PAUSE};
constexpr int NO_ERROR=0, MODE_NORMAL=0, EM_EASTRON3P=4, EM_EASTRON3P_INV=5, AUTO=4;
int AccessStatus=ON,ErrorFlags=0,RCmon=1,LoadBl=0,Mode=0,Config=1,OcppMode=0,CPDutyOverride=0, RFIDReader=6, EnableC2=AUTO;
bool GridRelayOpen=false,meterFresh=true,ocppPermission=false,profileReady=true;
uint8_t loxonePhaseProfile=0;
bool loxoneProfileReady(){return profileReady&&loxone_phase::valid(loxonePhaseProfile)&&EnableC2==loxone_phase::c2Setting(loxonePhaseProfile);}
uint16_t MaxCurrent=16,MinCurrent=6,GridRelayMaxSumMains=18;
struct {int Type=4,Timeout=64,Address=1;} EVMeter;
struct Request {uint16_t currentDA;uint32_t cardEvent;bool cardAllowed;bool leaseFresh;uint8_t phase;uint16_t powerW;bool powerMode;} request{160,42,true,true,3,0,false};
Request loxoneRequestSnapshot(){return request;}
bool loxoneOcppAllowed(){return ocppPermission;}
bool loxoneMeterFresh(int,int){return meterFresh;}
std::atomic<uint8_t> plannedPhases{3};
uint8_t Nr_Of_Phases_Charging=3;
bool Force_Single_Phase_Charging(){return Nr_Of_Phases_Charging==1;}
'''
test=r'''
int main(){
    assert(loxoneLocalLimit()==160);
    request.currentDA=59;assert(!loxoneLocalLimit());request.currentDA=160;
    request.cardAllowed=false;assert(!loxoneLocalLimit());request.cardAllowed=true;
    request.phase=1;assert(!loxoneLocalLimit());plannedPhases.store(1);assert(!loxoneLocalLimit());Nr_Of_Phases_Charging=1;
    assert(loxoneLocalLimit()==160);
    request.currentDA=86;assert(loxoneLocalLimit()==86);
    request.currentDA=0;assert(!loxoneLocalLimit());request.currentDA=160;
    request.leaseFresh=false;assert(!loxoneLocalLimit());request.leaseFresh=true;
    MaxCurrent=12;assert(loxoneLocalLimit()==120);MaxCurrent=16;
    OcppMode=1;assert(!loxoneLocalLimit());ocppPermission=true;request.cardAllowed=false;assert(loxoneLocalLimit()==160);
    AccessStatus=OFF;assert(!loxoneLocalLimit());AccessStatus=ON;
    ErrorFlags=1;assert(!loxoneLocalLimit());ErrorFlags=0;
    RCmon=0;assert(!loxoneLocalLimit());RCmon=1;
    meterFresh=false;assert(!loxoneLocalLimit());meterFresh=true;
    RFIDReader=0;assert(!loxoneLocalLimit());RFIDReader=6;
    EnableC2=0;assert(!loxoneLocalLimit());EnableC2=AUTO;
    LoadBl=1;assert(!loxoneLocalLimit());LoadBl=0;
    OcppMode=0;assert(!loxoneLocalLimit());request.cardAllowed=true;assert(loxoneLocalLimit()==160);
    loxonePhaseProfile=1;assert(!loxoneLocalLimit());
    request.powerMode=true;request.powerW=2300;assert(loxoneLocalLimit()==100);
    request.powerW=1379;assert(!loxoneLocalLimit());request.powerW=11000;
    assert(loxoneLocalLimit()==160);
    plannedPhases.store(3);assert(!loxoneLocalLimit());Nr_Of_Phases_Charging=3;
    assert(loxoneLocalLimit()==159);request.powerW=4139;assert(!loxoneLocalLimit());
    request.powerW=4600;assert(loxoneLocalLimit()==66);
    loxonePhaseProfile=3;EnableC2=1;assert(!loxoneLocalLimit());plannedPhases.store(1);Nr_Of_Phases_Charging=1;
    assert(loxoneLocalLimit()==160);profileReady=false;assert(!loxoneLocalLimit());profileReady=true;
    EnableC2=4;assert(!loxoneLocalLimit());
    std::cout<<"PASS: extracted full local gate, OCPP and Loxone authorization separation, phase mismatch, zero current, existing interlocks. HOST ONLY.\n";
}
'''
with tempfile.TemporaryDirectory(dir=root/'loxone_dev/tests') as d:
    p=Path(d)/'gate.cpp';p.write_text(stub+m.group()+test)
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-Werror','-I',str(root/'SmartEVSE-3/src'),str(p),'-o',str(Path(d)/'gate')],check=True)
    subprocess.run([str(Path(d)/'gate')],check=True)
