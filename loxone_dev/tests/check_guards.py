from pathlib import Path
import re, subprocess, sys
root=Path(__file__).resolve().parents[2]
current=root/'SmartEVSE-3'/'src'
baseline=Path(sys.argv[1])/'SmartEVSE-3'/'src'
flags=['-DESP32=1','-DSMARTEVSE_VERSION=30','-DMQTT=1','-DMQTT_ESP=1']
def pp(p, extra=()):
    s=re.sub(r'^\s*#\s*include[^\n]*','',p.read_text(),flags=re.M).replace('__LINE__','0')
    return subprocess.run(['g++','-x','c++','-E','-P',*flags,*extra,'-'],input=s,text=True,capture_output=True,check=True).stdout
def tokens(s):
    return re.findall(r'"(?:\\.|[^"\\])*"|[A-Za-z_][A-Za-z_0-9]*|\d+|[^\s]',s)
for name in ['main.cpp','meter.cpp','network_common.cpp','ch390.cpp','ch390.h']:
    assert tokens(pp(current/name))==tokens(pp(baseline/name)),name
for name in ['main.cpp','meter.cpp','network_common.cpp','ch390.cpp','ch390.h']:
    readonly=pp(current/name,['-DLOXONE_TCP_READONLY=1','-DLOXONE_TCP_ETHERNET=1'])
    limiter=pp(current/name,['-DLOXONE_TCP_READONLY=1','-DLOXONE_TCP_ETHERNET=1','-DLOXONE_LIMITER_TEST=1'])
    if name in ['main.cpp','meter.cpp']:
        assert tokens(readonly)==tokens(pp(baseline/name)),name
    if name=='main.cpp':
        assert 'loxoneLocalLimit()' in limiter and 'setStatePowerUnavailable();' in limiter
    if name=='meter.cpp':
        assert 'loxoneMeterSeen(Type, Address)' in limiter
    if name=='network_common.cpp':
        assert 'loxoneModbusPoll(mgr);' in readonly and 'loxoneModbusPoll(mgr);' in limiter
print('PASS: unchanged baseline preprocessed tokens, read-only keeps main and meter unchanged, limiter guards present. NOT an ESP32 build.')
