from pathlib import Path
import gzip, re, subprocess, tempfile, os

root=Path(__file__).resolve().parents[2]
fw=root/'SmartEVSE-3'
files=['main.cpp','esp32.cpp','network_common.cpp','network_common.h','glcd.cpp','meter.cpp','ch390.cpp','ch390.h']
pattern=re.compile(r'\b(?:MQTT\w*|Mqtt\w*|mqtt\w*|readMqttCaCert|writeMqttCaCert|getEcPrivateKeyHash(?:Raw)?|esp_mqtt_\w+|mg_mqtt_\w+)\b')
def pp(name, mqtt):
    source=(fw/'src'/name).read_text()
    source=re.sub(r'^\s*#\s*include[^\n]*','',source,flags=re.M)
    return subprocess.run(['g++','-x','c++','-E','-P','-DESP32=1','-DSMARTEVSE_VERSION=30',f'-DMQTT={mqtt}',f'-DMQTT_ESP={mqtt}','-DLOXONE_TCP_READONLY=1','-DLOXONE_TCP_ETHERNET=1','-DLOXONE_LIMITER_TEST=1','-'],input=source,text=True,capture_output=True,check=True).stdout
for name in files:
    off=pp(name,0)
    # Legacy setting requests explicitly rejected in this profile.
    hits=[l.strip() for l in off.splitlines() if pattern.search(l) and 'hasParam("mqtt_update")' not in l]
    assert not hits,(name,hits)
    pp(name,1)
    if name in ['network_common.h','network_common.cpp','ch390.cpp']:
        assert 'WIFImodeChanged' in off,name
assert 'loxoneModbusPoll(mgr);' in pp('network_common.cpp',0)
print('PASS: selected application source preprocesses with MQTT on/off; no active MQTT identifiers (except rejected legacy setting), Ethernet event and Modbus path remain. NOT target compilation.')

def pack(script):
    subprocess.run(['python',script],cwd=fw,check=True)
    s=(fw/'src/packed_fs.c').read_text()
    arrays={}
    for x in re.finditer(r'static const unsigned char (v\d+)\[\] = \{(.*?)\n\};',s,re.S):
        numbers=re.findall(r'\b\d+\b',re.sub(r'//[^\n]*','',x[2]))
        b=bytes(map(int,numbers))
        assert b[-1]==0
        arrays[x[1]]=b[:-1]
    return {name:arrays[key] for name,key in re.findall(r'\{"(/data/[^"]+)", (v\d+), sizeof\(v\d+\), \d+\}',s)}
generated=fw/'src/packed_fs.c'
assert not generated.exists(),'Run pack checks on clean source, not a generated file'
try:
    before=pack('packfs.py')
    after=pack('packfs_nomqtt.py')
finally:
    generated.unlink(missing_ok=True)
assert before.keys()==after.keys()
for key in before:
    if key=='/data/index.html.gz': continue
    a,b=before[key],after[key]
    if key.endswith('.gz'): a,b=gzip.decompress(a),gzip.decompress(b)
    assert a==b,key
a,b=before['/data/index.html.gz'],after['/data/index.html.gz']
html=gzip.decompress(b).decode()
assert not re.search('mqtt',html,re.I)
assert 'ocpp-enable' in html and 'lcd-unlock' in html
with tempfile.TemporaryDirectory(dir=root/'loxone_dev/tests') as temp:
    for i,script in enumerate(re.findall(r'<script\b[^>]*>(.*?)</script>',html,re.I|re.S)):
        path=Path(temp)/f'index{i}.js';path.write_text(script)
        subprocess.run(['node','--check',str(path)],check=True)
print(f'PASS: original index.html.gz {len(a):,} bytes; no-MQTT index.html.gz {len(b):,} bytes; saving {len(a)-len(b):,} bytes. Other packed assets identical after decompression; JS syntax OK.')
