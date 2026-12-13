"""Isolate the RAW check failed condition. RAM-only v10.1 fixture, not a sensor replay."""
from pathlib import Path
import json,struct,sys
base=Path(__file__).resolve().parent
root=base
import verify as v
from verify_plain_failures import IO,LOG
from DECODER import decode
measured=json.loads((root.parent/'data/c30.json').read_text())['logs'][0]['trace_health']
c=root/'v10.1/candidate'
raw=(c/'WL.PATCH').read_bytes()
pkg=v.b.card.parse(raw)
info=json.loads((c/'build-report.json').read_text())['features']['burst_observer']
addr=0xd0010000
stock,resident=v.b.inputs()
e=IO(stock,resident.image,pkg,addr)
state=v.M+info['state_offset']
v.seed_engines(e,e,state)
rel=lambda key:addr+int(info[key],16)-pkg.link_base
symbols={w[2]:int(w[0],16) for l in (c/'build/symbols.txt').read_text().splitlines() if len(w:=l.split())==3}
worker=rel('record')-symbols['observer_record']+symbols['c30_worker']
ready=(root/'v10.1/acquisition/five-ready-state.bin').read_bytes()
alloc=[]
def stop_at_encoder():
    alloc.append(e.reg(0))
    return 0
e.intercept(0x10211f4c,stop_at_encoder)
results=[]
for lost in (measured['contention'],0):
    e.files={};e.mode=0;e.mode10='test';alloc.clear()
    e.u.mem_write(state,ready);e.put(v.fixture.KEY,0,0);e.put(rel('active_slot'),state)
    for i in range(6):
        h=v.M+0x25000+i*0x300
        e.put(h,1,h+0x80);e.put(h+0x34,0xb0000000+i*0x2000000)
        e.u.mem_write(h+0x24,bytes([2,0])+struct.pack('<3H',8400,5600,3728))
    image=v.M+0x20000;w=v.M+0x42000;ent=w+0x100;rr=w+0x200
    e.put(image+0x3a4,v.M+0x21000);e.put(w+0x7c,1);e.put(w+12,image)
    e.put(ent+0x30,(100<<19)|(4590<<5)|1)
    regs=[0]*18;regs[4:7]=[w,ent,image]
    e.put(rr,*regs);e.ctx.call(rel('record'),(state,8,rr))
    e.put(state+16,lost,0)
    e.ctx.call(worker,(state,1),limit=50000000)
    assert LOG in e.files and not e.active
    evidence=decode(bytes(e.files[LOG]))
    assert evidence['dropped']==lost and e.word(state+12)==(24 if lost else 23)
    assert bool(alloc)==(not lost)
    results.append(dict(task_contention=lost,exported_log_dropped=evidence['dropped'],menu_status=e.word(state+12),attempted_encoder_allocation=bool(alloc)))
out=dict(scope='Only contention count and DCF number from 001; other state modeled. The control stops deliberately at the encoder allocator (23). No body memory or SD writes.',cases=results)
(base/'v10.1/error-replay.json').write_text(json.dumps(out,indent=2))
print(out)
