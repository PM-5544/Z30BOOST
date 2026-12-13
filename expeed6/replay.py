"""Offline EG instruction replay. No device I/O. Synthetic RAM, scheduler, MMIO & IRQ."""
from eg import BASE,b,u
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import (UC_ARM_REG_R0 as R0, UC_ARM_REG_R1 as R1,
    UC_ARM_REG_R2 as R2, UC_ARM_REG_SP as SP,UC_ARM_REG_LR as LR,UC_ARM_REG_PC as PC)
import struct, json
from pathlib import Path
ROOT=Path(__file__).resolve().parent/"out"
ROOT.mkdir(exist_ok=True)
W,H=5600,3728
RAM=0xc8000000
JOB,I,M,CFG,RAW,OUT=[RAM+i*0x10000 for i in range(6)]
END=RAM+0x80000
HW=0x20204000
STATE=0xc18090d4
DRIVER=0xc1801d20
def run(name,mode=1,fmt=2,src=0xb0000000,dst=0xb4000000,convert=None,
        flags=(0x100,),lock=True,stale=0):
    cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM)
    for base,size in [(BASE,0x240000),(0x11570000,0x40000),(0xc1800000,0x100000),
                      (0xc2330000,0x20000),(RAM,0x100000),(HW,0x1000)]:
        cpu.mem_map(base,size)
        if base<HW:cpu.mem_write(base,b[base-BASE:base-BASE+size])
    cpu.mem_write(0xc1800000,b[0x11f81c94-BASE:0x11f81c94-BASE+0xf8258])
    def put(a,x):cpu.mem_write(a,struct.pack('<I',x))
    def get(a):return int.from_bytes(cpu.mem_read(a,4),'little')
    rr=cpu.reg_read; rw=cpu.reg_write
    def descriptor(addr,f,backing):
        cpu.mem_write(addr,struct.pack('<Bx7HI',f,{2:8400,3:11200,4:9808}[f],W,H,
                                     0,0,0,0,backing))
    put(JOB+12,I);put(I+0x1ec,RAW);put(I+0x320,CFG);put(I+0x3a4,M)
    put(M+0x228,1)
    put(M+0x22c,mode+((fmt==4)<<8))
    put(0xc233f14c+0x64,stale)
    descriptor(RAW+0x24,fmt,src)
    if convert:descriptor(OUT,convert,dst)
    put(STATE+4,DRIVER)
    put(DRIVER+4,0x101f440f)
    rw(SP,RAM+0xff000);rw(LR,END|1)
    rw(R0,RAW+0x24 if convert else JOB);rw(R1,OUT)
    log=dict(case=name,input_format=fmt,initial_mode=mode,convert_to=convert,
             synthetic_status=list(map(hex,flags)),stale_length=stale,lock_granted=lock,
             commands=[],events=[],cache_calls=[],writes=[])
    event=0
    fired=0
    paused=False
    def wr(c,t,a,n,v,user):
        log["writes"].append([hex(rr(PC)),hex(a),hex(v)])
    def hook(c,a,size,user):
        nonlocal event,paused
        def ret(value=0):
            rw(R0,value);rw(PC,rr(LR))
        if a==0x10141c94:ret(1)
        elif a==0x100cc512:
            log["pool"]=rr(R1)
            log["allocation"]=rr(R2)
            put(CFG+4,CFG+0x800);put(CFG+0x800,dst);put(CFG+0x804,rr(R2))
            ret(CFG)
        elif a==0x101f44ee: # Deliver immediately instead of OS send
            log["commands"].append(hex(get(rr(R0)+0x10)))
            rw(PC,0x101f4315)
        elif a==0x10199bc6:ret(int(lock))
        elif a==0x10204b7c:
            log['cache_calls'].append([hex(rr(R0)),rr(R1)])
            ret()
        elif a in (0x10199baa,0x1011ec8a,0x1011ece6,0x1011b04c):ret()
        elif a==0x1011b01c:
            event |= rr(R1);log['events'].append(hex(rr(R1)));ret()
        elif a==0x1011b024:
            event &= ~rr(R1);ret()
        elif a in (0x1011b034,0x1011b02c):
            if not (rr(R1)&event):
                paused=True;c.emu_stop();return
            put(rr(R2),rr(R1)&event);ret(1)
        elif a==0x101f454e:log.setdefault('callbacks',[]).append(hex(rr(R0)))
        elif a==0x10097486:log['submit_rc']=rr(R0)
        elif a==0x100a4380:log['codec_boolean']=rr(R0)
    cpu.hook_add(UC_HOOK_MEM_WRITE,wr,begin=HW,end=HW+4095)
    cpu.hook_add(UC_HOOK_CODE,hook)
    def execute(pc):
        cpu.emu_start(pc|1,END,count=30000)
        assert rr(PC)==END or paused,hex(rr(PC))
    if not convert:
        rw(R0,1);rw(R1,M)
        execute(0x101436c2)
        assert rr(R0)==CFG and get(CFG+0x5c)==dst
        assert tuple(struct.unpack('<BBHH',cpu.mem_read(CFG+0x54,6)))==(mode,fmt,W,H)
        log["reserved_strip"]=get(CFG+0x50)
        log["next_offset"]=get(CFG+0xc0)-dst
        rw(R0,JOB);rw(LR,END|1)
    execute(0x101ecb6e if convert else 0x100a42f4)
    while paused and fired<len(flags):
        saved=cpu.context_save()
        paused=False
        put(HW+0x2c,flags[fired])
        for j,v in enumerate((0x345,0x1234567,0x89abc)):
            put(HW+0x194+4*j,v)
        fired+=1
        rw(SP,RAM+0x90000);rw(LR,END|1)
        execute(0x1011eb58)
        assert not paused
        cpu.context_restore(saved)
        execute(rr(PC))
    log.update(irq_injections=fired,blocked=paused,final_mode=get(CFG+0x54)&255,
               snapshot_mode=get(M+0x22c)&255,length=get(CFG+0x60),done_word=get(CFG+12),
               raw_flags=[get(0xc233f14c+i) for i in (0x58,0x5c)],
               result_words=[get(0xc233f14c+i) for i in (0x60,0x64,0x68)])
    return log

def main():
    cases=[run("lossless"),run("relocate",src=0xb8000000,dst=0xbc000000),
           run("bit0_then_done",flags=(1,0x100,0x100)),run("bit3_plus_done",flags=(0x108,)),
           run("missing_done",flags=()),run("lock_denied",lock=False,stale=0x6789ab),
           run("packed",mode=0),run("lossless14",fmt=4),run("lossy_control",mode=2),
           run("12_to_12",convert=2),
           run("12_to_16",convert=3),run("16_to_12",fmt=3,convert=2)]
    for c in cases:
        print(c['case'],c['commands'],c.get('callbacks'),c['events'],c['blocked'],
              c['final_mode'],c['length'],c['raw_flags'],c.get('submit_rc'),c.get('codec_boolean'))
    verify({c['case']:c for c in cases})
    (ROOT/"replay.json").write_text(json.dumps(cases,indent=2)+'\n')

def verify(cases):
    def values(name,offset):
        return [int(v,16) for pc,a,v in cases[name]['writes'] if int(a,16)==HW+offset]
    enc,transfer='0x42182c42','0x42182c44'
    loss=cases['lossless']
    assert loss['commands']==[enc] and loss['callbacks']==['0x42182c02']
    assert loss['length']==0x1234567 and loss['result_words']==[0x345,0x1234567,0x89abc]
    assert loss['pool']==16 and loss['allocation']==36046336
    assert loss['reserved_strip']==loss['next_offset']==cases['packed']['reserved_strip']==31315456
    assert cases['packed']['commands']==[transfer] and cases['packed']['length']==31315200
    for name,base in [('lossless',0xb0000000),('relocate',0xb8000000)]:
        for off,val in [(0x400,base),(0x420,base+0x4000000),(0x404,8400),(0x424,8400),
                        (0x4c,W),(0x50,H),(0x58,512),(0xd4,31315200),(8,1)]:
            assert values(name,off)==[val]
        for j in range(15):
            assert values(name,0x5c+4*j)==[u(0x115a5518+4*j)]
            assert values(name,0x98+4*j)==[u(0x115a5608+4*j)]
    assert values('lossless14',0x404)==[9808]
    assert values('lossy_control',0xd4)==[21920640]
    assert cases['lossy_control']['reserved_strip']==21920768
    f=cases['bit0_then_done']
    assert f['commands']==[enc,transfer] and f['raw_flags']==[0,1]
    assert f['final_mode']==f['snapshot_mode']==0 and f['length']==31315200
    assert values('bit0_then_done',0x420)==[0xb4000000]*2
    assert cases['bit3_plus_done']['raw_flags']==[1,0] and cases['bit3_plus_done']['commands']==[enc]
    assert cases['missing_done']['blocked'] and not cases['missing_done']['done_word']
    denied=cases['lock_denied']
    assert not denied['writes'] and not denied['commands'] and denied['submit_rc']==3
    assert denied['length']==denied['stale_length'] and denied['codec_boolean']==denied['done_word']==1
    for name,x,y,fmt in [('12_to_12',8400,8400,18),('12_to_16',8400,11200,2),('16_to_12',11200,8400,16)]:
        assert cases[name]['commands']==[transfer]
        assert values(name,0x404)==[x] and values(name,0x424)==[y] and values(name,0x40)==[fmt]
        assert values(name,0x44)[0]==2 and not values(name,0x5c)
        assert [length for _,length in cases[name]['cache_calls']]==[x*H,y*H]
if __name__=='__main__':main()
