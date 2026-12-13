"""Exercise compiled C30 menu and worker on a completed Unicorn acquisition.
No camera/RTOS/filesystem operations: the boundary providers are models.
"""
from pathlib import Path
import struct,json
import verify as v
from verify_plain_failures import IO,SOURCE,LOG

R=Path(__file__).resolve().parent
import sys
V=R/('v10.2' if '--exposure-fix' in sys.argv else 'v10.1')
C=V/'candidate'
def main():
    stock,resident=v.b.inputs()
    package=v.b.card.parse((C/'WL.PATCH').read_bytes())
    info=json.loads((C/'build-report.json').read_text())['features']['burst_observer']
    assert info['c30_auto']
    base=0xd0010000
    engine=IO(stock,resident.image,package,base)
    state=v.M+info['state_offset'];f=state+86312
    v.seed_engines(engine,engine,state)
    engine.u.mem_map(0xc4000000,0x480000)
    engine.u.mem_map(0xba000000,(v.RAW_ALLOC_BYTES+4095)&~4095)
    rel=lambda k:base+int(info[k],16)-package.link_base
    syms={w[2]:int(w[0],16) for line in (C/'build/symbols.txt').read_text().splitlines() if len(w:=line.split())==3}
    worker=rel('record')-syms['observer_record']+syms['c30_worker']
    task=state+88380
    ready=(V/'acquisition/five-ready-state.bin').read_bytes()
    assert struct.unpack_from('<I',ready,88476)[0]==1
    import os
    source=Path(os.environ['Z30_TEST_A']).read_bytes()
    results=[]
    def menu(i):engine.ctx.call(rel('action'),(state,i,rel('active_slot')),limit=2000000)
    def event():
        if mode!='event_error':engine.put(engine.reg(0),71)
        return 0
    def create():
        assert engine.reg(0)==task and engine.word(engine.reg(2)+8)==16384
        if mode=='create_error':return 1
        engine.put(task,52);return 0
    engine.intercept(0x10199d78,event)
    engine.intercept(0x10219876,create)
    engine.intercept(0x10199cd6,lambda:int(mode=='start_error'))
    engine.intercept(0x10141d7a,lambda: (_ for _ in ()).throw(AssertionError('premature RAW release')))
    def copy():
        a,b,n=[engine.reg(i) for i in range(3)];engine.u.mem_write(a,engine.read(b,n));return a
    engine.intercept(0x10199bdc,copy)
    for mode in ['event_error','create_error','start_error','no_entry','cancel','busy_arm']:
        engine.u.mem_write(state,bytes(len(ready)));engine.put(state+4,0xffffffff)
        engine.put(rel('active_slot'),0);engine.mode=int(mode=='busy_arm')
        menu(0)
        if mode=='cancel':
            assert engine.word(state)==1
            menu(1);menu(1);assert engine.word(state+12)==0 and not engine.word(state+88468)
        elif mode=='no_entry':
            engine.ctx.call(rel('alloc_cb'),(state,0,0),limit=200000)
            assert engine.word(state+12)==31
        else:assert engine.word(state+12)==(4 if mode=='busy_arm' else 31)
        assert not engine.word(state) and not engine.word(rel('active_slot'))
        results.append(dict(case=mode,status=engine.word(state+12)))
    def alloc():
        if mode=='oom' or (mode=='page_oom' and len(allocs)==3):return 0
        if not allocs:a=0xc4000000
        else:a=allocs[-1]+0xa0000 if len(allocs)==1 else allocs[-1]+0x21000
        assert a+engine.reg(0)<0xc4480000
        allocs.append(a);return a
    engine.intercept(0x10211f4c,alloc)
    engine.intercept(0x10211f5e,lambda:freed.append(engine.reg(0)) or 0)
    tests={'no_A_receipt':33,'bad_key':21,'writer_error':21,'duplicate_A':21,'busy':4,
           'unreadable_A':21,'bad_file_id':22,'bad_preview_offset':22,'truncated_A':5,'wrong_model':22,
           'oom':23,'page_oom':23,'zero_log':5,'corrupt_log':5,'missed_E':24,'retargeted_B':24,
           'wrong_time':24,'orphan':23,'zero_header':5,'cut_A_jpeg':22,'missing_ack':24,
           'lost_irq':24,'duplicate_address':24}
    for name,wanted in tests.items():
        print(name,flush=True);mode=name;allocs=[];freed=[]
        engine.mode10=name;engine.mode=int(name=='busy')
        engine.files={SOURCE:bytearray(source)}
        engine.u.mem_write(state,ready);engine.put(v.fixture.KEY,0,0);engine.put(rel('active_slot'),state)
        for i in range(6):
            h=v.M+0x25000+i*0x300
            engine.put(h,1,h+0x80);engine.put(h+0x34,0xb0000000+i*0x2000000)
            engine.u.mem_write(h+0x24,bytes([2,0])+struct.pack('<3H',8400,5600,3728))
        # Drive the actual writer tap (including metadata and pair identity).
        if name!='no_A_receipt':
            regs=[0]*18;w=v.M+0x42000;entry=w+0x100;rr=entry+0x200
            image=engine.word(f+32);engine.put(image+0x3a4,engine.word(f+36))
            engine.put(w+0x7c,1);engine.put(w+12,image)
            engine.put(entry+0x30,0x3223d01 if name!='bad_key' else 1)
            regs[0]=int(name=='writer_error');regs[4:7]=[w,entry,image]
            engine.put(rr,*regs)
            for _ in range(2 if name=='duplicate_A' else 1):
                engine.ctx.call(rel('record'),(state,8,rr),limit=200000)
            assert engine.word(state+88472)==1
        if name=='unreadable_A':engine.files={}
        if name=='bad_file_id':engine.files[SOURCE][94756]^=1
        if name=='bad_preview_offset':struct.pack_into('<I',engine.files[SOURCE],94994,0xfffffff0)
        if name=='wrong_model':engine.files[SOURCE][380]=0
        if name=='cut_A_jpeg':engine.files[SOURCE][800768]=0
        if name=='truncated_A':engine.files[SOURCE]=source[:96000]
        if name=='missed_E':engine.put(f+956,15)
        if name=='retargeted_B':engine.put(v.M+0x25334,0x82600000)
        if name=='wrong_time':engine.put(f+576+72+24,1)
        if name=='missing_ack':engine.put(state+37128,0)
        if name=='lost_irq':engine.put(state+37136,1)
        if name=='duplicate_address':
            engine.put(f+576+72+4,0xba000000);engine.put(v.M+0x25334,0xba000000)
        if name=='orphan':
            engine.files[r'A:\Z30\F5E000.NEF']=b'previous';mode='oom'
        engine.ctx.call(worker,(state,1),limit=50000000)
        status=engine.word(state+12)
        assert status==wanted and engine.word(state)==2 and engine.word(f+4)!=3,(name,status,engine.word(state))
        assert not engine.active and sorted(freed)==sorted(allocs) and not engine.word(state+88368)
        assert not engine.word(rel('active_slot')) and engine.word(state+88376)==0
        if name=='orphan':
            assert engine.files[r'A:\Z30\F5E000.NEF']==b'previous' and LOG not in engine.files and LOG.replace('000','001') in engine.files
        elif name=='zero_header':assert LOG in engine.files and engine.files[r'A:\Z30\F5A000.NEF']==b''
        else:assert not any('F5' in p for p in engine.files)
        before=dict(engine.files)
        menu(0);menu(1);engine.ctx.call(worker,(state,1),limit=200000)
        assert engine.files==before and engine.word(state)==2 and engine.word(state+12)==wanted
        results.append(dict(case=name,status=status,freed=len(freed)))
    (V/'faults.json').write_text(json.dumps(dict(passed=True,scope='Unicorn, modeled RTOS and IO',cases=results),indent=2))
    print(len(results),'C30 guard cases passed')
if __name__=='__main__':main()
