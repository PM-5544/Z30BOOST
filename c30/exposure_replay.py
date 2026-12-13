"""Run Nikon still setup through its native arithmetic, command-5 formatter
and the two TG packet stores. Private Unicorn, no peripheral or card access."""
from pathlib import Path
import math,json,struct
import verify as v
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R1
R=Path(__file__).resolve().parent
V=R/'v10.2'
Q=0xc18e4ebc
T=0x58000000
BASE=0xd0010000

def table():
    # WB015 observed timing table, row 1, sub 0.
    return dict(cycles=490,field_186=3964,field_18a=406)
def request(tv,seed,flag=0):
    data=bytearray(240)
    data[0]=5;data[0x5f]=4;data[0x3c]=flag
    struct.pack_into('<II',data,0x10,192,tv)
    struct.pack_into('<H',data,0xb8,seed)
    struct.pack_into('<I',data,0xbc,0x1000)
    return bytes(data)
def setup(e,t):
    e.ctx.map(0xc2a0c000,0x2000)
    e.put(0xc18e5000,t)
    for off,key in [(2,'cycles'),(6,'field_186'),(10,'field_18a')]:
        e.u.mem_write(t+0xe01c0+off,struct.pack('<H',table()[key]))
    e.u.mem_write(t+0xe18c0+5*0x200+7,b'\x76')
def still(e):
    # Native still task: leave f0e2 and its post-call continuation intact,
    # stop at gain preparation; do not execute any stock hardware driver.
    return e.run_at(0x10114dc8,0x1013f94a,{},0)
def fields(e):
    return dict(lines=e.word(Q+0xa0),cycles=e.word(Q+0xa8)&65535,overhead_ns=e.word(Q+0xac),
                shutter=e.word(Q+0xb8)&65535,fine=e.word(Q+0xbc))
def camera(version):
    stock,resident=v.b.inputs()
    if version:
        c=R/version/'candidate';pkg=v.b.card.parse((c/'WL.PATCH').read_bytes())
        info=json.loads((c/'build-report.json').read_text())['features']['burst_observer']
    else:pkg=None
    e=v.fixture.Engine(stock,resident.image,pkg,BASE)
    v.seed_engines(e,e,v.M+216)
    e.u.mem_map(T,0x168000)
    setup(e,T)
    e.data=[];e.calls=[]
    if pkg:
        e.state=v.M+info['state_offset']
        e.slot=BASE+int(info['active_slot'],16)-pkg.link_base
    def send():
        e.data.append(e.read(e.reg(0),e.reg(1)).hex())
        return 0
    e.intercept(0x1019d868,send)
    for addr in (0x1013efc8,0x1013f37c,0x1013f198):
        e.u.hook_add(UC_HOOK_CODE,lambda uc,pc,sz,data:e.calls.append(hex(pc)),begin=addr,end=addr)
    return e
def run(e,tv,seed=0,armed=True,flag=0,override=None):
    e.data.clear();e.calls.clear()
    if hasattr(e,'slot'):
        e.u.mem_write(e.state,bytes(v.b.STATE));e.put(e.slot,e.state if armed else 0)
        e.put(e.state,int(armed));e.put(e.state+86312,int(armed),2)
    e.u.mem_write(Q,request(tv,seed,flag))
    if override:override(e)
    ns=e.ctx.call(0x1013aa8a,(Q+0x10,))+(e.u.reg_read(UC_ARM_REG_R1)<<32)
    regs=still(e)[0]
    assert regs[0]==Q
    f=fields(e)
    f['native_delta_lines']=f['lines']-2*f['shutter']
    f['apex_ns']=ns
    f['derived_ns']=round(f['native_delta_lines']*f['cycles']*1000/72+f['overhead_ns'])
    f['calls']=list(e.calls)
    assert e.ctx.call(0x10139f44,(5,Q),limit=20000)==0
    f['packets']=list(e.data)
    assert len(e.data)==2 and e.data[1].startswith('810007')
    assert int.from_bytes(bytes.fromhex(e.data[1])[3:],'little')==f['shutter']
    assert e.ctx.call(0x1013b83c,(3,Q),limit=40000)==0
    f['tg_lines']=[e.word(0x20063004+i*64)+1 for i in range(2)]
    if hasattr(e,'slot'):
        f['events']=[list(struct.unpack('<18I',e.read(e.state+260+i*72,72))) for i in range(e.word(e.state+212))]
        f['events']=[([r[1]&65535]+r[6:17]) for r in f['events'] if (r[1]&65535) in (228,229)]
    return f
