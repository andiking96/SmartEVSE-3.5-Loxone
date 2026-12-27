from pathlib import Path
import tempfile, subprocess, re
root=Path(__file__).resolve().parents[2]
src=(root/'SmartEVSE-3/src/main.cpp').read_text()
m=re.search(r'static uint16_t loxoneLocalLimit\(\) \{.*?\n\}',src,re.S)
assert m
stub=r'''
#include <stdint.h>
#include <cassert>
#include <iostream>
enum {OFF,ON,PAUSE};
constexpr int NO_ERROR=0, MODE_NORMAL=0, EM_EASTRON3P=4, EM_EASTRON3P_INV=5;
int AccessStatus=ON,ErrorFlags=0,RCmon=1,LoadBl=0,Mode=0,Config=1,OcppMode=0,CPDutyOverride=0;
bool GridRelayOpen=false,onePhase=false,meterFresh=true;
uint16_t MaxCurrent=16,MinCurrent=6,GridRelayMaxSumMains=18,leaseCap=160;
struct {int Type=4,Timeout=64,Address=1;} EVMeter;
uint16_t loxoneLeaseLimit(){return leaseCap;}
bool loxoneMeterFresh(int,int){return meterFresh;}
bool Force_Single_Phase_Charging(){return onePhase;}
'''
test=r'''
int main(){
    assert(loxoneLocalLimit()==160);
    leaseCap=100;assert(loxoneLocalLimit()==100);
    leaseCap=0;assert(loxoneLocalLimit()==0);leaseCap=160;
    MaxCurrent=10;assert(loxoneLocalLimit()==100);MaxCurrent=32;assert(loxoneLocalLimit()==160);MaxCurrent=16;
    MinCurrent=17;assert(!loxoneLocalLimit());MinCurrent=6;
    int* inhibit[]={&ErrorFlags,&LoadBl,&Mode,&OcppMode,&CPDutyOverride};
    for(auto p:inhibit){*p=1;assert(!loxoneLocalLimit());*p=0;}
    AccessStatus=OFF;assert(!loxoneLocalLimit());AccessStatus=PAUSE;assert(!loxoneLocalLimit());AccessStatus=ON;
    RCmon=0;assert(!loxoneLocalLimit());RCmon=1;Config=0;assert(!loxoneLocalLimit());Config=1;
    EVMeter.Timeout=0;assert(!loxoneLocalLimit());EVMeter.Timeout=64;
    EVMeter.Type=2;assert(!loxoneLocalLimit());EVMeter.Type=4;
    meterFresh=false;assert(!loxoneLocalLimit());meterFresh=true;
    GridRelayOpen=true;assert(loxoneLocalLimit()==60);
    GridRelayMaxSumMains=17;assert(!loxoneLocalLimit());onePhase=true;assert(loxoneLocalLimit()==160);
    std::cout<<"PASS: extracted local gate restrictions with simulated hardware/config inputs (NOT real EVSE state machine).\n";
}
'''
with tempfile.TemporaryDirectory(dir=root/'loxone_dev/tests') as d:
    p=Path(d)/'gate.cpp';p.write_text(stub+m.group()+test)
    subprocess.run(['g++','-std=c++11','-Wall','-Wextra','-Werror',str(p),'-o',str(Path(d)/'gate')],check=True)
    subprocess.run([str(Path(d)/'gate')],check=True)
