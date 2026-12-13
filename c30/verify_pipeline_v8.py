"""Finite five-frame controller tests with explicit sensor/latch models.

Original TG/DMA programming executes. Pixel arrival and IRQ timing are test
inputs, not proof of physical exposure or silicon DMA-latch semantics.
"""
import json,struct
import verify as v
from verify_pipeline_v74 import synthetic_raw
from unicorn import UC_HOOK_CODE,UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_PC

PERIOD=1600013
ACTIVE=1217814
END=1285000
LEDGER=576
STRIDE=72


def run_pipeline(e,state,slot,o,regs,cfg,rows,base,out,*,bulk):
    print('running v8 five-frame finite pipeline...',flush=True)
    M=v.M;f=state+v.b.TWOF_OFF;rel=lambda a:base+int(a,16)-0x20000000
    backings=[v.RAW_A_BACKING+i*0x2000000 for i in range(6)]
    e.raw_backings=tuple(backings)
    # Fixture objects must not overlap the observer's 88 KB trace/state area.
    image,meta,leaf=M+0x20000,M+0x21000,M+0x28000
    handles=[M+0x25000+i*0x300 for i in range(6)]
    for p in backings:e.u.mem_map(p,(v.RAW_ALLOC_BYTES+4095)&~4095)
    e.ctx.map(M+0x80000,v.b.STATE);e.u.mem_map(0x58000000,0x168000)
    payload=[synthetic_raw(i) for i in range(5)]
    e.allow_large_cache=True;e.u.hook_del(e.start_stub)
    for pc in (0x10199bb0,0x10199baa):e.intercept(pc,lambda:0)
    tick=[10_000_000];pending={};model={};freed=[];tg=[];global_writes=[];forbidden=[];stores=[]
    def clock(u,pc,n,_):
        if pc in pending:
            lo,hi,t=pending.pop(pc);u.reg_write(v.UC_REGS[lo],t&0xffffffff);u.reg_write(v.UC_REGS[hi],t>>32)
        if n==4:
            a,b=struct.unpack('<HH',u.mem_read(pc,4))
            if a&0xfff0==0xec50 and b&0xf0f==0xf0e:
                tick[0]+=48;pending[pc+4]=((b>>12)&15,a&15,tick[0])
    clock_h=e.u.hook_add(UC_HOOK_CODE,clock,begin=base,end=base+0x10000)
    symbols={w[-1]:int(w[0],16) for l in (out.parent/'candidate/build/symbols.txt').read_text().splitlines() if len(w:=l.split())==3}
    c_begin=rel(o['record'])-symbols['observer_record'];c_end=c_begin+len((out.parent/'candidate/build/observer.code').read_bytes())
    def peripheral_read(u,a,p,n,value,_):
        pc=u.reg_read(UC_ARM_REG_PC)
        assert not c_begin<=pc<c_end,('new C MMIO read',hex(pc),hex(p))
    e.u.hook_add(UC_HOOK_MEM_READ,peripheral_read,begin=0x20060000,end=0x2006bfff)
    e.u.hook_add(UC_HOOK_MEM_WRITE,lambda u,a,p,n,x,d:tg.append((p,x)),begin=0x20063000,end=0x200632ff)
    e.u.hook_add(UC_HOOK_MEM_WRITE,lambda u,a,p,n,x,d:stores.append(x),begin=0x20069850,end=0x20069850)
    for p in (0xc26636bc,0xc18e4f55,0xc18e4ef8):
        e.u.hook_add(UC_HOOK_MEM_WRITE,lambda u,a,p,n,x,d:global_writes.append((p,x)),begin=p,end=p)
    for pc in (0x10114dc8,0x10116f40,0x10199eca,0x10199e04,0x1019d868):
        e.u.hook_add(UC_HOOK_CODE,lambda u,p,n,d:forbidden.append(hex(p)),begin=pc,end=pc)
    def word(p):return e.word(p)
    def qword(p):return struct.unpack('<Q',e.read(p,8))[0]
    def putq(p,t):e.put(p,t&0xffffffff,t>>32)
    def record(k,raw,t):
        seq,ring=(v.b.TG_SEQ_OFF,v.b.TG_RING_OFF) if k in (86,87) else (v.b.G0_SEQ_OFF,v.b.G0_RING_OFF)
        n=word(state+seq);e.put(state+ring+n*24,k|(1<<24),n,t&0xffffffff,t>>32,raw,0);e.put(state+seq,n+1)
    def irq(k,raw):
        h=rows[k];r=regs|cfg.get(k,{})
        if k==87:e.put(0x20060044,raw)
        elif k==86:r[6]=raw
        elif k==94:r[1]=raw
        else:e.put(0x20068270,raw)
        e.run_at(0x10121976 if k==96 else int(h['site'],16),int(h['resume'],16),r,0)
    def call(key,*args):
        if key=='burst_cb' and not args:args=(0,)
        return e.ctx.call(rel(o[key]),(state,*args),limit=200_000_000)
    def menu(row):
        start=e.u.emu_start
        if row==2:e.u.emu_start=lambda p,q,timeout=0,count=0:start(p,q,timeout=600_000_000,count=count)
        try:return e.ctx.call(rel(o['action']),(state,row,slot),limit=1_000_000_000 if row==2 else 3_000_000)
        finally:e.u.emu_start=start
    if o.get('c30_auto'):
        # Only the RTOS boundaries are modeled here. Real dispatcher and
        # worker scheduling are exercised by the separate QEMU guest.
        def new_event():e.put(e.reg(0),11);return 0
        def new_task():e.put(e.reg(0),12);return 0
        def start_task():e.put(state+88464,1);return 0
        e.intercept(0x10199d78,new_event)
        e.intercept(0x10219876,new_task)
        e.intercept(0x10199cd6,start_task)
        e.intercept(0x10199cdc,lambda:0)
    def alloc():
        i=model['alloc'];model['alloc']+=1
        return 0 if i==model.get('oom') else handles[i]
    e.intercept(0x10141cde,alloc);e.intercept(0x10141d7a,lambda:freed.append(e.reg(0)) or 0)
    def template(u,pc,n,_):
        p=e.reg(0)
        for off,data in ((0x20,b'\0'*6+b'\1\0\1\0\0\2\1'),(0x50,b'\0'*6+b'\1\0\1\0\1\2\1')):u.mem_write(p+off,data)
    e.u.hook_add(UC_HOOK_CODE,template,begin=0x1013b5ec,end=0x1013b5ec)
    expo=o.get('exposure_rebase')
    if expo:
        import exposure_replay as exp
        exp.setup(e,0x58000000)
        packets=[]
        def send_model():
            packets.append(e.read(e.reg(0),e.reg(1)).hex())
            return 0
        e.intercept(0x1019d868,send_model)
    def setup(*,pixels=False,oom=None,overlap=False,bad_dims=False,handoff=False,native_fatal=False):
        model.clear();model.update(mode='normal',alloc=1,oom=oom,pixels=pixels,started={0},ended=set(),policy=[],delivery=None)
        e.u.mem_write(state,bytes(v.b.STATE));e.put(state+4,0xffffffff);e.put(slot,0);freed.clear();tg.clear();stores.clear();global_writes.clear();forbidden.clear()
        e.files={r'A:\Z30\C3T000.BIN':bytearray(b'preserve prior')};e.put(v.fixture.KEY,0,0)
        e.put(image,1);e.put(image+0x1ec,handles[0]);e.put(image+0x3a4,meta)
        for i,(h,p) in enumerate(zip(handles,backings)):
            e.put(h,1,h+0x80);e.put(h+0x80,p,v.RAW_ALLOC_BYTES,h,0x68)
            e.put(h+0x34,backings[0] if overlap and i==2 else p)
            e.u.mem_write(h+0x24,b'\2');e.u.mem_write(h+0x26,struct.pack('<3H',8400,5600,3727 if bad_dims and i==3 else 3728))
        e.u.mem_write(0xc26636bc,b'\x81');req=bytearray(0xf0);req[0]=5;req[0x5f]=4
        struct.pack_into('<I',req,0xa0,4896);struct.pack_into('<H',req,0xa8,490)
        if expo:req=exp.request(1856,0)
        e.u.mem_write(0xc18e4ebc,bytes(req));e.put(0xc18e5000,0x58000000)
        menu(0);e.put(v.fixture.KEY,0xc0000000,0);call('alloc_cb',image,handles[0])
        if word(f+4)==2:
            if expo:
                packets.clear()
                exp.still(e)
                assert exp.fields(e)==dict(lines=4898,cycles=490,overhead_ns=5640,shutter=2360,fine=4140)
                assert not e.ctx.call(0x10139f44,(5,exp.Q),limit=30000)
                assert packets[-1]=='8100073809' and e.word(state+88492)==2360
                forbidden.clear() # exposure setup intentionally precedes the no-SPI burst window
            if handoff:
                # Exact physical v8-01 masked classifications before A. They
                # do not select the original fatal STOP branch.
                for flags,ports in ((0x1d,[0x80002200,0,0,0,0,0,0,0]),(0x1000020c,[0x8040,0x80,0,0,0,0,0,0])):
                    e.u.mem_write(M+0x48000,struct.pack('<8I',*ports))
                    r=regs|cfg[222]|{0:flags,7:0x41072800}
                    e.run_at(0x101214c8,0x101214d0 if flags&1 else 0x101214d8,r,0)
                assert word(f+180)==0
            if native_fatal:
                e.u.mem_write(M+0x48000,bytes(32));e.put(M+0x48000+0x18,8)
                e.ctx.call(0x10121e57,(0x41072800,M+0x48000),limit=100000)
                assert word(f+180)==5 and word(0x2006800c)==0xc
            e.put(leaf,0,0,1,handles[0]);e.ctx.call(0x100b4333,(leaf,0),limit=1_000_000)
            e.ctx.call(0x1013b83d,(3,0xc18e4ebc),limit=1_000_000)
            assert word(0x20063004)==word(0x20063044)==4897
            assert word(0x2006301c)==0x11022 and word(0x2006305c)==0x11122
        global_writes.clear()
    def prime(delayed=False):
        tick[0]+=4800;irq(87,0x220);tick[0]+=9000;irq(87,0x40010)
        e.run_at(0x1011707e,0x10117084,regs,0)
        tick[0]+=480000;irq(86,0x403);tick[0]+=4000;irq(87,0x80)
        if model['pixels']:
            for p in backings:e.u.mem_write(p,b'\xdd'*v.RAW_EXTENT)
            e.u.mem_write(backings[0],payload[0][:938*8400])
        if delayed:model['delivery']=tick[0]+61689
        else:tick[0]+=68000;irq(96,0xc0001040)
    def end_frame(i,t):
        record(94,6,t);model['ended'].add(i)
        if model['pixels']:e.u.mem_write(backings[i]+938*8400,payload[i][938*8400:])
        model['policy'].append((e.read(state,v.b.STATE),t))
        n=word(f+12);queued=word(f+936);deferred=word(f+216)
        allowed=word(f+208) and word(f+160) and not word(f+180) and n<5 and n==deferred+1 and queued==n+1 and t<qword(f+200)
        if allowed:e.put(f+216,deferred+1)
        elif i<4:record(94,8,t+96)
    def sleep():
        tick[0]+=48000;at=qword(f+80)
        if model.get('delivery') and tick[0]>=model['delivery']:
            t=model.pop('delivery');record(96,0xc0001040,t);putq(f+24,t);e.put(f+12,1)
        if not word(f+156):return 0
        mode=model['mode'];i=word(f+944)
        if mode=='fatal_c' and i==2:e.put(f+180,5);e.put(f+208,0);return 0
        if mode=='mode_c' and i==2:e.u.mem_write(0xc26636bc,b'\x80');return 0
        if mode=='bank_d' and i==3:e.put(f+460,0x82600000,0,0,0);return 0
        for j in sorted(model['started']):
            t=at+j*PERIOD+END
            if j not in model['ended'] and tick[0]>=t and not (mode=='missing_end_b' and j==1):end_frame(j,t)
        if i>=1 and i not in model['started'] and tick[0]>=at+i*PERIOD+68000:
            edge=at+i*PERIOD+(16000 if mode=='late_edge_c' and i==2 else 0)
            record(86,0x403,edge-4000);record(87,0x80,edge);model['started'].add(i)
            if model['pixels']:e.u.mem_write(backings[i],payload[i][:938*8400])
            if mode=='missing_notification_c' and i==2:return 0
            t=edge+68000+(10_000_000 if mode=='future_c' and i==2 else 0)
            record(96,0xef001040,t);putq(f+24,t);e.put(f+12,i+2 if mode=='duplicate_c' and i==2 else i+1)
            assert word(0x20069850)==backings[i]
        return 0
    e.intercept(0x1021994a,sleep)
    def late_program(u,pc,n,_):
        if model.get('mode')=='late_program_e' and word(f+944)==4 and not model.get('late_done'):
            tick[0]+=32*48000;model['late_done']=True
    e.u.hook_add(UC_HOOK_CODE,late_program,begin=0x100b4332,end=0x100b4332)
    def drain(*,early=False):
        e.ctx.call(0x1013b19b,(0x103,),limit=1_000_000)
        if early:tick[0]=qword(f+112)+1000;irq(94,8);return
        tick[0]=max(tick[0],qword(f+112)+END)+48000
        if 4 not in model['ended']:end_frame(4,tick[0])
        e.ctx.call(0x100cb7a5,(0,),limit=1_000_000);tick[0]+=48000;irq(94,8)
    cases={}
    try:
        setup(pixels=True,handoff=True);prime(delayed=True);tg_before=list(tg);call('burst_cb')
        assert word(f+4)==7 and word(f+936)==word(f+940)==5 and word(f+956)==15
        assert word(f+212)==1 and word(f+192)==0 and tg==tg_before and not forbidden and not global_writes
        assert stores==backings[:5],list(map(hex,stores))
        assert e.read(backings[4]+938*8400,256)==b'\xdd'*256,'Last start must not imply completed pixels'
        for i in range(5):assert qword(f+LEDGER+i*STRIDE+24)==qword(f+80)+i*PERIOD
        # Execute the compiled guard on exact EOF snapshots; no recursive emulation.
        saved_tick=tick[0]
        for snapshot,t in model['policy']:
            test=M+0x80000;e.u.mem_write(test,snapshot);tick[0]=t
            assert e.ctx.call(rel(o['stop_cb']),(test,),limit=100000)==1
            e.u.mem_write(test,snapshot);e.put(test+v.b.TWOF_OFF+936,word(test+v.b.TWOF_OFF+12))
            assert e.ctx.call(rel(o['stop_cb']),(test,),limit=100000)==0
        tick[0]=saved_tick;drain();call('post_cb',image)
        if not (word(f+4)==6 and word(f+164)==1 and word(f+956)==31):
            (out/'failed-state.bin').write_bytes(e.read(state,v.b.STATE))
            n=word(state+196+16)
            recent=[list(struct.unpack('<18I',e.read(state+196+64+j*72,72))) for j in range(max(0,n-10),n)]
            raise AssertionError(dict(stage=word(f+4),copy=word(f+164),ends=word(f+956),queued=word(f+936),
                notified=word(f+940),reserved=word(f+180),failed=word(f+948),recent=recent,
                image_handle=word(image+0x1ec),expected_handle=word(f+40),
                actual_backing=word(handles[0]+0x34),expected_backing=word(f+44),
                layout=e.read(handles[0]+0x24,8).hex(),a_copy_handle=word(f+56)))
        for i in range(5):assert e.read(backings[i],v.RAW_EXTENT)==payload[i]
        assert e.read(backings[5],v.RAW_EXTENT)==payload[0]
        ready=e.read(state,v.b.STATE);(out/'five-ready-state.bin').write_bytes(ready)
        if bulk:
            e.put(v.fixture.KEY,0,0);menu(1);e.u.hook_del(clock_h);clock_h=None;menu(2)
            assert word(state)==3 and word(state+12)==11 and not freed
            for i in range(5):assert e.files[rf'A:\Z30\F5{chr(65+i)}001.RAW']==payload[i]
            (out/'unicorn-export.bin').write_bytes(e.files[v.OUT])
            clock_h=e.u.hook_add(UC_HOOK_CODE,clock,begin=base,end=base+0x10000)
        cases.update(five_independent_native_queue_stores=True,four_adjacent_intervals_ticks=[PERIOD]*4,
            total_first_to_last_ticks=4*PERIOD,all_five_end_candidates=True,
            final_start_not_treated_as_full_data=True,active_frame_latches_explicitly_modeled=True,
            no_mid_readout_tg_spi_mode_write=True,no_repeat_tg_enable_kick=True,
            stop_requires_committed_next_backing=True,full_five_raw_io=bulk,
            bytes_each=v.RAW_EXTENT,total_bytes=5*v.RAW_EXTENT,never_reports_capture_success=True)
        cases['observed_handoff_categories_do_not_abort_a']=True
        setup(native_fatal=True);prime();call('burst_cb')
        assert word(f+4)==12 and word(f+156)==0 and word(f+180)==5
        cases['true_native_fatal_before_a_not_reset_or_ignored']=True
        for mode,wanted in [('missing_end_b',14),('missing_notification_c',14),('fatal_c',14),('mode_c',16),
            ('bank_d',15),('late_edge_c',20),('future_c',20),('duplicate_c',20),('late_program_e',18)]:
            setup();prime();model['mode']=mode;call('burst_cb')
            assert word(f+4)==wanted and word(f+208)==0,(mode,word(f+4),word(f+948))
            assert word(f+4)!=3
            if mode=='missing_end_b':
                assert word(f+936)==3;e.put(v.fixture.KEY,0,0);menu(1)
                assert freed==handles[3:6] and handles[1] not in freed and handles[2] not in freed
            cases[mode+'_rejected']=True
        if expo:
            for name,addr,val in [('missing_packet',state+88492,0),('stale_shutter',exp.Q+0xb8,1980),
                                   ('stale_residual',exp.Q+0xbc,4096),('rejected_packet',state+88492,0xffffffff)]:
                setup();e.put(addr,val);prime();call('burst_cb')
                assert word(f+4)==20 and word(f+156)==0 and not forbidden,(name,word(f+4))
                cases[name+'_blocked_before_B']=True
        for index in range(1,6):
            setup(oom=index)
            assert word(f+4)==10 and word(f+156)==0 and freed==handles[1:index]
        cases['every_private_allocation_oom_unwinds_before_dma']=True
        setup(overlap=True);assert word(f+4)==10 and not freed
        setup(bad_dims=True);assert word(f+4)==10 and not freed
        cases['overlap_geometry_quarantined']=True
        setup();prime();call('burst_cb');drain(early=True);call('post_cb',image)
        assert word(f+4)==17 and word(f+164)==0
        cases['early_ack_or_post_does_not_snapshot']=True
        setup();prime();call('burst_cb');e.put(f+180,5);drain();call('post_cb',image)
        assert word(f+4)==14 and word(f+164)==1
        cases['late_native_fatal_preserved']=True
        setup();prime();call('burst_cb');tick[0]=qword(f+112)+PERIOD-4000;irq(86,0x403);tick[0]+=4000;irq(87,0x80)
        drain();call('post_cb',image)
        assert word(f+4)==20 and word(f+164)==1
        cases['sixth_static_boundary_before_off_rejected']=True
        setup();prime();call('burst_cb',0x80);assert word(f+4)==19 and word(f+156)==0
        cases['original_photo_error_preserved']=True
        (out/'pipeline-model-scope.json').write_text(json.dumps(dict(pixels='synthetic Bayer',
            native_programming='original Group0 and TG CPU stores execute',
            event_inputs='modeled frame boundaries, notifications and frame ends',
            latch='modeled TG latch; physical evidence is tracked separately',
            normal_eof_policy='model snapshots replayed through the actual compiled STOP guard',
            physical_exposure=False,cases=cases),indent=2),encoding='utf-8')
    finally:
        if clock_h is not None:e.u.hook_del(clock_h)
    return cases
