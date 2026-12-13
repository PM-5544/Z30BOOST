"""Reconstruct a C1.20 photo from stock pool constructors to JPEG quantization feedback.
Synthetic allocations, sensor descriptors, scheduler and IRQ lengths. No pixel hardware."""
from body import b,Fixture,RAM,ROOT,struct,json,dump
from unicorn import UC_HOOK_MEM_INVALID
from unicorn.arm_const import (UC_ARM_REG_PC as PC,UC_ARM_REG_R0 as R0,
    UC_ARM_REG_SP as SP, UC_ARM_REG_LR as LR)
from native_runtime import STOP
from body import word
WORK,POST,PHOTO_POLICY=0xc236bb98+0x8f0,0xc2351734,0xc1885fa8
P,I,M,A,B,C,RAW,OUT,J,CTX=[RAM+n*0x10000 for n in range(10)]
JPG=0x24072000
VPU=0x203c0000
E=0xc2351ad4
def probe(lengths, *, policy=1, vpu_rc=0, bridge_wait=1, old420=False, quality=1, drop=False, slot=0, second=False):
    f=Fixture(b,b); cpu=f.u
    mem=cpu.mem_write; rd=cpu.mem_read
    def U(a):return word(f,a)
    def ptr(a):return hex(U(a))
    def byte(a):return rd(a,1)[0]
    def bad(c,k,a,n,v,d):
        print('unmapped',hex(a),'at',hex(c.reg_read(PC)))
        return False
    cpu.hook_add(UC_HOOK_MEM_INVALID,bad)
    jbase=JPG+int(second)*0x1000
    for a,n in [(0xc2350000,0x20000),(JPG,0x2000),(VPU,0x3000),(0x20380000,0x3000)]:
        f.ctx.map(a,n)
    rows=json.loads((ROOT/'jpeg-body.json').read_text())['rows']
    sample=rows[slot]
    y8,y9,jdst=[int(sample[k],16) for k in ('pool8','pool9','dest')]
    out=dict(assumptions=dict(lengths=lengths,policy=policy,vpu_rc=vpu_rc,wait=bridge_wait,
             fmt_override=old420,quality=quality,drop=drop,WB011_owner=sample['owner'],second=second),
             alloc=[],commands=[],bridge=[],waits=[],replies=[],starts=[],decisions=[],free=[])
    for a,v in [(P+12,I),(P+16,policy),(I+0x3a4,M),(I+0x1ec,RAW),(I+0x31c,C),
                (M+0x228,3),(I+0x320,OUT),
                (RAW+0x34,0xbb429e00-slot*31343616)]:
        f.word(a,v)
    mem(M+0x227,bytes([quality]));mem(PHOTO_POLICY,bytes([policy]))
    f.word(OUT+4,OUT+0x800);f.word(OUT+0x800,jdst,0x1000000)
    f.ctx.call(0x1014319e,(OUT,M))
    out['config']={hex(k):U(OUT+k) for k in (0x3c,0x48,0x84,0x98,0xac)}
    assert U(OUT+0x48)==jdst
    mem(RAW+0x24,struct.pack('<BBHHH',2,0,8400,5600,3728))
    mem(C+0x14,struct.pack('<BB9HII',1,0,640,640,640,424,640,424,0,0,0,0xcea00000,0xcea42400))
    def alloc():
        pool=f.reg(1)
        obj,y={8:(A,y8),9:(B,y9)}[pool]
        f.word(obj+4,obj+0x200);f.word(obj+0x200,y,0x276c000)
        return obj
    f.stub(0x10141c94,lambda:1);f.stub(0x100cc512,alloc)
    f.stub(0x10204b7c,lambda:0)
    for off,fn,obj,y in [(0x30c,0x10142a78,A,y8),(0x310,0x10142aca,B,y9)]:
        assert f.ctx.call(fn,(1,M))==obj
        f.word(I+off,obj)
        desc=list(struct.unpack('<BB9HII',rd(obj+24,28)))
        assert desc==[1,0,5568,5568,5568,3712,5568,3712,16,8,0,y,y+5568*3712],desc
        out['alloc'].append(desc)
        if old420:mem(obj+24,b'\x02')
    # Only photo RAW + main Y/C packers enabled, as in vpu_photo_descriptor.py.
    for a in (0x100aaac2,0x100a94fc,0x100aae44,0x100a8d4a,0x100a8cd0,
              0x100aab96,0x100a8ca4,0x100a8950,0x100a88cc,0x100aaaf0):
        f.stub(a,lambda:0)
    def photo():
        header=f.reg(0)
        cmd=U(header+20)
        assert cmd==WORK+0x34
        out['commands'].append(dict(pointer=hex(cmd),pair=U(cmd+0xcc),command=ptr(header+16),raw=ptr(U(cmd+12)+12),
            y=ptr(U(cmd+36)+0x58),c=ptr(U(cmd+36)+0x78)))
        # Explicitly deliver a selected reply instead of running a hardware engine.
        cpu.reg_write(R0,0x42180809 if vpu_rc else 0x42180801)
        cpu.reg_write(PC,U(header+12))
    f.see(0x100c9ace,photo)
    f.see(0x100aa22a,lambda:out.update(vpu_transport_rc=f.reg(0)))
    f.see(0x100a30e2,lambda:out.update(vpu_ok=f.reg(0)))
    f.stub(0x10199bc6,lambda:1)
    f.stub(0x10199baa,lambda:0)
    event=0; paused=False; n=0
    def post():
        nonlocal event
        event|=f.reg(1);return 0
    def clear():
        nonlocal event
        event&=~f.reg(1);return 0
    def wait():
        nonlocal paused
        if event&f.reg(1):
            f.word(f.reg(2),event&f.reg(1))
            return 1
        if drop:return 0
        paused=True;cpu.emu_stop()
    f.stub(0x1011b01c,post);f.stub(0x1011b024,clear)
    def suspend():
        rc=wait()
        if rc is not None:
            cpu.reg_write(R0,rc);cpu.reg_write(PC,cpu.reg_read(LR))
    f.see(0x1011b034,suspend)
    out['photo_outer']=f.ctx.call(0x100a3210,(P,),limit=30000)
    out['raw_field_after']=ptr(I+0x1ec)
    cmd=WORK+0x34
    # Isolate the two packers; no other command pointers are fixture inputs.
    snapshot=bytes(rd(cmd,0xd4))
    cmd=CTX+0x800
    for k in (12,36,0xcc,0xd0):mem(cmd+k,snapshot[k:k+4])
    mem(CTX+4,b'\x01')
    assert f.ctx.call(0x100c93b6,(CTX,cmd,0,0),limit=20000)==0
    out['vpu']={hex(k):hex(U(VPU+k)) for k in (0x30c,0x310,0x400,0x40c,0x488,0x498,0x4c8)}
    # Replay the optional Y/C routing stage; the actual downstream task is not executed.
    def queue():
        header=f.reg(0)
        out['bridge'].append(dict(cmd=ptr(header+16),callback=ptr(header+12),context=ptr(header+24),
             input_y=ptr(U(E+0x758)+20),output_y=ptr(U(E+0x760)+20),
             subpacket=bytes(rd(U(header+20),0x5c)).hex(),
             nodes=struct.unpack('<28I',rd(0xc18f52f0,112)),
             io=[ptr(a) for a in (0xc18f4ed8,0xc18f4edc,0xc18f52c0,0xc18f52c4)],
             descriptors=bytes(rd(0xc18f4ec8,0x428)).hex()))
        return 0
    f.stub(0x102185c2,lambda:0)
    f.stub(0x1020182c,queue)
    f.stub(0x10199eca,lambda:out['waits'].append([hex(f.reg(0)),f.reg(1)]) or bridge_wait)
    f.stub(0x10199e0a,lambda:0)
    f.stub(0x10142b50,lambda:out['free'].append(hex(f.reg(0))) or 0)
    out['bridge_rc']=f.ctx.call(0x100a3954,(P,),limit=60000)
    out['after_bridge']=[ptr(I+off) for off in (0x30c,0x310,0x314)]
    out['current_mark']=U(U(I+0x30c)+20)
    # Native sync JPEG worker inline; leave job arguments, provider and driver intact.
    f.word(0xc1809044,0xc1801cd8)
    f.word(0xc1809060,0xc1801ccc)
    f.word(0xc1885db0,0xc18a2ffc)
    f.ctx.call(0x10096e7a)
    assert U(0xc1809048)==U(0xc1809064)==0xc18a2ffc
    def selector():
        addr=f.reg(0)+12
        out['original_selector']=byte(addr)
        if second:mem(addr,b'\x01') # synthetic argument in the fixture only
    f.see(0x10096ee6,selector)
    f.stub(0x10211f4c,lambda:J)
    f.stub(0x10211f5e,lambda:out['free'].append(hex(f.reg(0))) or 0)
    for at in (0x101a00fe,0x101a016e,0x1019fddc,0x101a0658,0x1019fa4e,0x1019fab4,0x1019f7e8):
        f.stub(at,lambda:0)
    def dispatch():
        out['jpeg_command']=ptr(f.reg(0)+16)
        rw=cpu.reg_write
        rw(PC,0x10125bfd if second else 0x1021934d)
    f.see(0x10125c7e if second else 0x102193d2,dispatch)
    f.see(0x10125c8c if second else 0x10219442,lambda:out['replies'].append(hex(f.reg(0))))
    f.see(0x10096e96,lambda:out.update(job_rc=byte(J+0x40),scale=U(J+0x44),
        length=U(J+0x48),attempts=U(J+0x4c),history=[(U(J+0x50+i*8),U(J+0x54+i*8)) for i in range(min(10,U(J+0x4c)))]))
    f.see(0x100a619c,lambda:out.update(gateway=f.reg(0)))
    def decision():
        p=f.reg(0)
        out['decisions'].append(dict(inputs=[U(p+i) for i in (8,12,16,24,28,32)],mode=byte(U(p+20))))
    f.see(0x1012dd9c,decision)
    def start():
        drv=U(0xc1801cd0 if second else 0xc1801cdc)
        tab=drv+(0x1c if second else 0x20)
        out['starts'].append(dict(regs={hex(k):hex(U(jbase+k)) for k in (0,0x400,0x404,0x410,0x414,0x418,0x41c,0x430,0x434,0x440,0x458)},
            hw_callback=ptr(drv+(0xa8 if second else 0xb0)),Y=ptr(J+20),C=ptr(J+24),target=ptr(J+28),cap=U(J+32),
            dqt_y=list(rd(U(tab),64)),dqt_c=list(rd(U(tab+8),64))))
    f.see(0x1019fdaa if second else 0x101a04b6,start)
    def run(a):
        cpu.emu_start(a|1,STOP,count=200000)
        assert paused or cpu.reg_read(PC)==STOP,hex(cpu.reg_read(PC))
    cpu.reg_write(SP,0x600f0000);cpu.reg_write(LR,STOP|1);cpu.reg_write(R0,P)
    run(0x100a60f2)
    while paused:
        assert n<len(lengths),(out['decisions'],out['starts'][-1] if out['starts'] else None,n)
        saved=cpu.context_save();paused=False
        for cause in [1<<27,1<<15,1<<14]:
            f.word(jbase+0x480,cause,0xc000)
            if second:
                low,mid,high,top=struct.pack('<I',lengths[n])
                mem(jbase+11,bytes((high,mid,low,128,top)))
            else:
                f.word(JPG+0x2c,0x80000000);f.word(JPG+0x20,lengths[n])
            cpu.reg_write(SP,0x60090000);cpu.reg_write(LR,STOP|1)
            run(0x1019f812 if second else 0x1019febe)
            assert not paused
        cpu.context_restore(saved);n+=1
        run(cpu.reg_read(PC))
    out.update(main_rc=f.reg(0),outer_mark=U(OUT+8),copied=U(OUT+0x4c))
    return out
