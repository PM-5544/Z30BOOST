"""Execute resident, C3O5 native hooks and finite two/five-frame controller tests in Unicorn."""
import argparse
import json
from pathlib import Path
import struct
import sys

import build_observer as b
from DECODER import decode
from z30_extensions.features.card import loader
from z30_extensions.features.menu import layout

HERE = b.HERE
sys.path.extend((str(b.UP / 'tools'), str(b.UP / 'tests')))
import fixture
from test_card_loader import Camera
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.arm_const import (
    UC_ARM_REG_PC, UC_ARM_REG_SP, UC_ARM_REG_LR,
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8,
    UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11, UC_ARM_REG_R12,
)

UC_REGS = (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7,
    UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11,
    UC_ARM_REG_R12, UC_ARM_REG_SP, UC_ARM_REG_LR,
)

M = fixture.M
LOG = r'A:\Z30\WL.PATCH'
OUT = r'A:\Z30\C3T001.BIN'
TRACE_OFFSET = 196
RAW_A_BACKING = 0xb0000000
RAW_B_BACKING = 0xb2000000
RAW_C_BACKING = 0xb4000000
RAW_ALLOC_BYTES = 31343616
RAW_EXTENT = 31315200


def native_loader(blob, parsed, resident, info, name, expected):
    functions = {k: int(v, 16) for k, v in resident.report['features']['card_loader']['functions'].items()}
    cam = Camera(resident.image, functions, {LOG: blob} if blob else {})
    if name == 'init_failure':
        info_addr = int(resident.report['features']['card_loader']['info'], 16)
        cam.uc.mem_write(info_addr, struct.pack('<I', 2))
    ticks = loader.START if blob else loader.LIMIT + loader.EVERY
    for _ in range(ticks):
        assert cam.tick() is True
    cell = cam.cell()
    assert ((cell >> 8) & 15) == expected, (name, hex(cell))
    base = cell & 0xffff0000
    applied = expected in (1, 14)
    for edit in parsed.edits:
        addr = b.card.target_address(edit.address, len(edit.expected))
        replacement = b.card.relocate(edit.replacement, edit.relocs, base - parsed.link_base) if applied else edit.expected
        assert cam.read_mem(addr, len(replacement)) == replacement, (name, hex(edit.address))
    if applied:
        tail = bytearray(b.card.relocate(parsed.tail, parsed.relocs, base - parsed.link_base))
        offset = int(info['ready'], 16) - parsed.link_base
        assert tail[offset:offset + 4] == bytes(4)
        struct.pack_into('<I', tail, offset, int(expected == 1))
        assert cam.read_mem(base, len(tail)) == tail
        assert len(cam.syncs) == 1 + sum(edit.address < b.card.DRAM_END for edit in parsed.edits)
    else:
        assert not cam.syncs
    log = cam.files.get(r'A:\Z30\WL.LOG', b'')
    assert not blob or log.startswith(f'WL.PATCH S={expected:02X}'.encode()), (name, log)
    return dict(status=expected, cell=hex(cell), applied=applied, edits=len(parsed.edits) if applied else 0,
                input_sha256=b.sha(blob) if blob else None, log=log.decode().strip())


def seed_engines(a, e, state):
    for engine in (a, e):
        for start, size in ((0xc26636a4, 0x2000), (0xc266380c, 16), (0xc18e4e70, 0x200),
                           (0xc2a0d15c, 32), (0xc180663c, 16), (0xc25a0f0c, 16),
                           (0xc18c74b0, 0x100), (0x20069850, 32), (0xc1d8c1a0, 16),
                           (0x20060000, 0x4000), (0x20068000, 0x2000), (0x20068200, 0x100),
                           (0xc1806688, 0x100), (0xc1806bfc, 0x100)):
            engine.ctx.map(start, size)
        engine.start_stub = engine.intercept(0x100cb75e, lambda: 0x31)
        engine.wait_stub = engine.intercept(0x10199eca, lambda: 1)
        engine.intercept(0x10199e0a, lambda: 0)
        engine.intercept(0x1021994a, lambda: 0)
        engine.intercept(0x100b0966, lambda: 0)
        engine.put(M + 0x1000 + 0x1ec, M + 0x3000)
        engine.put(M + 0x1000 + 0x144, M + 0x1300)
        engine.put(M + 0x1000 + 0x3a4, M + 0x2c00)
        engine.put(M + 0x3000, 7, M + 0x3100)
        engine.put(M + 0x3000 + 0x34, 0xb00d0600)
        engine.u.mem_write(M + 0x3000 + 0x26, struct.pack('<3H', 8400, 5600, 3728))
        engine.put(M + 0x3200 + 0xc, M + 0x3000)
        engine.put(M + 0x2000, M + 0x3000)
        engine.put(M + 0x3000 + 0x30, 0x28780)
        engine.put(0x20060044, 0x00000080)
        engine.put(0x20068210, 0x00000000)
        engine.put(0x20068230, 0x00000010)
        engine.put(0x20068270, 0x40000000)
        engine.put(0x20068290, 0x00000000)
        engine.put(0xc1806688 + 0x3c, 0x00000018)
        engine.put(0xc1806688 + 0x44, 0x400000a1)
        engine.put(0xc1806bfc + 0x34, 0)

    e.put(layout.STATE_ANCHOR + 16, M)
    e.put(M + 56, layout.MAGIC)
    e.put(state + 4, 0xffffffff)


class A2Engine(fixture.Engine):
    allow_large_cache = False
    raw_backings = (RAW_A_BACKING, RAW_B_BACKING, RAW_C_BACKING)

    def __init__(self,*args,**kwargs):
        super().__init__(*args,**kwargs)
        self.ctx.map(M+0x60000,0x11000);self.io_heap_frees=[];self.fail_io_heap=False
        self.intercept(0x10211f4c,lambda:0 if self.fail_io_heap else M+0x60000)
        self.intercept(0x10211f5e,lambda:self.io_heap_frees.append(self.reg(0)) or 0)

    def read_fd(self):
        fd,buf,size,out=[self.reg(i) for i in range(4)]
        path,off=self.active[fd]
        if '.RAW' not in path:return super().read_fd()
        data=bytes(self.files[path][off:off+size])
        self.active[fd][1]+=len(data)
        if (self.force_readback or getattr(self,'force_raw_corrupt',False)) and data:data=bytes([data[0]^1])+data[1:]
        assert self.read_permission==(buf,size) and self.dma_rx is None
        self.read_permission=None;self.dma_rx=(buf,size,data)
        self.put(out,len(data));return 0

    def intercept(self, address, func):
        if address in (0x10204b0c, 0x10204b7c):
            def cache_op():
                ptr = self.u.reg_read(UC_ARM_REG_R0)
                n = self.u.reg_read(UC_ARM_REG_R1)
                if M+0x60000<=ptr<M+0x71000:
                    assert ptr%64==0 and 0<n<=65536
                    if address==0x10204b0c:self.dma_tx=(ptr,n,bytes(self.u.mem_read(ptr,n)))
                    elif self.dma_rx is None:
                        assert self.read_permission is None;self.read_permission=(ptr,n)
                    else:
                        assert self.dma_rx[:2]==(ptr,n)
                        if self.dma_rx[2]:self.u.mem_write(ptr,self.dma_rx[2])
                        self.dma_rx=None
                    self.sync_count+=1;return 0
                in_raw = any(p <= ptr and ptr+n <= p+RAW_ALLOC_BYTES for p in self.raw_backings)
                if not self.allow_large_cache or (not in_raw and n <= 1024):
                    return func()
                assert 0 < n <= RAW_ALLOC_BYTES, (hex(address), hex(ptr), n)
                if address == 0x10204b0c:
                    self.dma_tx = (ptr, n, bytes(self.u.mem_read(ptr, n)))
                else:
                    self.dma_rx = None
                return 0
            return super().intercept(address, cache_op)
        return super().intercept(address, func)


def checks(blob, parsed, report, stock, resident, base, out, *, bulk=True):
    o = report['features']['burst_observer']
    state = M + o['state_offset']
    trace = state + TRACE_OFFSET
    addr = lambda value: int(value, 16) - parsed.link_base + base
    active_slot = addr(o['active_slot'])

    a, e = (A2Engine(stock, resident.image, p, base) for p in (None, parsed))
    seed_engines(a, e, state)

    rows = {h['kind']: h for h in o['hooks']}
    alignments = []
    regs_base = {0: M + 0x1000, 1: 0x400, 2: 0, 3: M + 0x2000, 4: M + 0x1000, 5: M + 0x3200,
                 6: M + 0x1000, 8: M + 0x3000, 13: fixture.STOP | 1}
    cfg = {
        15: {0: fixture.KEY, 4: M + 0x6000, 5: M + 0x7000},
        16: {5: 0xc25a0f0c}, 31: {0: M + 0x3000}, 33: {13: 0x100a619d},
        37: {0: 0x20069850, 3: M + 0x2000}, 38: {4: 0xc1d8c1a0}, 46: {0: 0x2000}, 47: {4: 0x02000000},
        85: {13: 0x100cb79f}, 92: {13: 0x1015760d}, 124: {7: 0x220, 13: 0x100f0409},
        129: {0: 0, 7: 0x220, 13: 0x100f00bf}, 125: {4: 0xc18e4ebc}, 127: {4: 0xc18e4ebc},
        86: {6: 0x00000101, 7: 0x20060000, 5: 1},
        87: {0: 0x20060000},
        94: {0: 0xc1806688, 1: 0x00000010, 4: 0x20068000},
        96: {0: 0xc1806688, 4: 0x20068000},
        201: {4: M + 0x8000},
        202: {4: M + 0x8000},
        203: {4: M + 0x1000}, 212:{4:0xc26636a4}, 210: {0:0x20063000,1:3}, 211: {0:0x20063000,1:0x103},
        215:{1:1,2:M+0x48000},216:{1:1,2:M+0x48200,3:1},
        221:{0:M+0x4000,1:5,3:0xe0180,5:M+0x8000},
        222:{0:0x400,4:0xc1806688,6:M+0x48000,7:0x41072802},
        227:{0:0x41072800,1:M+0x48000},
    }
    for engine in (a, e):
        # Dedicated descriptor RAM must not alias this observer's IRQ rings.
        engine.u.mem_write(M+0x48000,bytes(1024))
        engine.put(M + 0x1000 + 0x7c, 1)
        engine.put(M + 0x1000 + 0xc, M + 0x1000)
        engine.put(M + 0x3200 + 0x30, 0x28780)
        # M+0x8000 sensor mode struct: type=3, fps_idx=4, flag_3c=1; M+0x8200 <- [0x11c57a5c] (8B)
        engine.u.mem_write(M + 0x8000, bytes(0x80))
        engine.u.mem_write(M + 0x8000, struct.pack('<B', 3))
        engine.u.mem_write(M + 0x8000 + 0x3c, struct.pack('<B', 1))
        engine.u.mem_write(M + 0x8000 + 0x5f, struct.pack('<B', 4))
        engine.u.mem_write(M + 0x8200, struct.pack('<HHI', 0xc0, 0, 0x480))

    print('running paired native equivalence...', flush=True)
    # 1. Paired exact stock equivalence (armed = 0 across all task, IRQ, and twof hooks)
    for kind, h in rows.items():
        site = int(h['site'], 16)
        if kind==215:site=0x100c19c0
        elif kind==216:site=0x100c1a36
        compare = fixture.STOP if h['compare_at'] is None else int(h['compare_at'], 16)
        variants = [None]
        if kind == 201:
            variants = [(1, 0x1013f188), (0, 0x1013f1ea)]
        elif kind == 202:
            variants = [(6, 4, 0x1013f1a0), (3, 2, 0x1013f1d4)]
        elif kind == 216:
            variants=[(selector,apply) for selector in (1,2,4,8,16,32,64,128,256,512,1024) for apply in (0,1)]
        elif kind==221:
            variants=[(flag,0x1013b622 if flag else 0x1013b69c) for flag in (0,1)]
        elif kind==222:
            variants=[(flags,0x101214d0 if flags&1 else 0x101214d8) for flags in (0,1,0xc,0x400,0x40d)]
        for var in variants:
            cmp_addr = compare
            extra_r = {}
            if kind == 201:
                flag3c, cmp_addr = var
                for engine in (a, e):
                    engine.u.mem_write(M + 0x8000 + 0x3c, struct.pack('<B', flag3c))
            elif kind == 202:
                mtype, fidx, cmp_addr = var
                extra_r = {1: fidx, 2: 0, 3: M + 0x8200}
                for engine in (a, e):
                    engine.u.mem_write(M + 0x8000, struct.pack('<B', mtype))
                    engine.u.mem_write(M + 0x8000 + 0x5f, struct.pack('<B', fidx))
            elif kind == 216:
                selector,apply=var
                extra_r={1:selector,3:apply}
            elif kind==221:
                flag3c,cmp_addr=var
                for engine in (a,e):engine.u.mem_write(M+0x8000+0x3c,bytes([flag3c]))
            elif kind==222:
                flags,cmp_addr=var;extra_r={0:flags}
            for phase in (0, 1):
                for align in (0, 4):
                    for engine in (a, e):
                        engine.put(fixture.KEY, 0x80000000, 0)
                        engine.put(M + 0x7000, 0xc0000000)
                    r = regs_base | cfg.get(kind, {}) | extra_r
                    if kind == 37:
                        r[13] = fixture.STOP | 1
                    e.put(state, phase)
                    e.put(active_slot, state if phase else 0)
                    e.put(state + b.TWOF_OFF, 0)  # disarmed for stock parity check
                    e.put(trace + 16, 0)
                    e.put(state + b.TG_SEQ_OFF, 0)
                    e.put(state + b.G0_SEQ_OFF, 0)
                    try:
                        lhs = a.run_at(site, cmp_addr, r, align)
                        rhs = e.run_at(site, cmp_addr, r, align)
                    except Exception as exc:
                        raise RuntimeError(f'Window {kind} ({h["name"]}) var={var} phase={phase} sp={align}') from exc
                    assert lhs == rhs, (kind, h['name'], var, phase, align, lhs, rhs)
                    if kind in (86, 87):
                        assert e.word(state + b.TG_SEQ_OFF) == phase, (kind, phase)
                    elif kind in (94, 96):
                        assert e.word(state + b.G0_SEQ_OFF) == phase, (kind, phase)
                    elif kind not in (201, 202, 203, 212,221,222,227,228,229):
                        expected = 0 if kind in (210,211,215,216) else 2 if kind in (125,127) else 1
                        if kind == 15:
                            assert 0 <= e.word(trace + 16) <= phase
                        else:
                            assert e.word(trace + 16) == phase * expected, (kind, phase, e.word(trace + 16))
                    alignments.append([kind, phase, align])

    # TG apply=0 must also retain the original condition flags while the
    # capture-only C tap is ACTIVE, not just when the observer is bypassed.
    for selector in (1,2,4,8,16,32,64,128,256,512,1024):
        for apply in (0,1):
            for align in (0,4):
                e.put(state,1);e.put(active_slot,state);e.put(state+b.TWOF_OFF,1,2)
                e.put(trace+16,0)
                r=regs_base|cfg[216]|{1:selector,3:apply}
                lhs=a.run_at(0x100c1a36,fixture.STOP,r,align)
                rhs=e.run_at(0x100c1a36,fixture.STOP,r,align)
                assert lhs==rhs,('active TG apply path',selector,apply,align,lhs,rhs)
                assert e.word(trace+16)==int(selector in (1,2))
                alignments.append([216,'capture_active',selector,apply,align])

    # 2. Active Type-5 override verification (qualified capture forces 30000 fps)
    e.put(state, 1)
    e.put(active_slot, state)
    e.put(state + b.TWOF_OFF, 1)
    e.put(state + b.TWOF_OFF+4,2)
    e.u.mem_write(M + 0x8000, struct.pack('<B', 5))
    e.u.mem_write(M + 0x8000 + 0x3c, struct.pack('<B', 0))
    e.u.mem_write(M + 0x8000 + 0x5f, struct.pack('<B', 2))
    if o.get('exposure_rebase'):
        # These are no longer edited in 10.2. Run stock ordinary-still path
        # to the gain consumer, and check the new exposure hooks in the pipeline.
        assert not ({201,202}&rows.keys()) and {228,229}<=rows.keys()
        for p in (0x1013f180,0x1013f198):
            assert e.read(p,8)==a.read(p,8)
        rate=None
    else:
        r_type5 = regs_base | {4: M + 0x8000}
        res_t1 = e.run_at(0x1013f180, 0x1013f188, r_type5, 0)
        assert res_t1[0][1] == 0x11c57a5c, hex(res_t1[0][1])
        res_t2 = e.run_at(0x1013f198, 0x1013f1a0, r_type5, 0)
        assert res_t2[0][0] == 30000, res_t2[0][0]

        rate=res_t2[0][0]
    # Actual compiled IRQ96 and post-classifier taps, not just ring injection.
    native_irq_cases={}
    for raw,mask,wanted in ((0xc0001040,0x400000a1,1),(0xef001040,0x400000a1,1),
                            (0xef001040,0xa1,0),(0x28000000,0x400000a1,0)):
        e.put(state,1);e.put(active_slot,state);e.put(state+b.TWOF_OFF,1,2)
        e.put(state+b.TWOF_OFF+12,0);e.put(state+b.TWOF_OFF+180,0)
        e.put(0xc1806688+0x44,mask);e.put(0x20068270,raw)
        h=rows[96]
        e.run_at(0x10121976,int(h['resume'],16),regs_base|cfg[96],0)
        assert e.word(state+b.TWOF_OFF+12)==wanted
        assert e.word(state+b.TWOF_OFF+180)==0
    e.put(0xc1806688+0x44,0x400000a1)
    for flags in (0x400,0xc,0x40c):
        e.put(state,1);e.put(active_slot,state);e.put(state+b.TWOF_OFF,1,2)
        e.put(state+b.TWOF_OFF+180,0);e.put(state+b.TWOF_OFF+208,1)
        e.put(trace+16,0);e.put(M+0x48000+0x14,8 if flags&0xc else 0)
        cmp_addr=0x101214d8
        lhs=a.run_at(0x101214c8,cmp_addr,regs_base|cfg[222]|{0:flags},0)
        rhs=e.run_at(0x101214c8,cmp_addr,regs_base|cfg[222]|{0:flags},0)
        assert lhs==rhs
        assert e.word(state+b.TWOF_OFF+180)==0
        assert e.word(state+b.TWOF_OFF+208)==1
        assert e.word(trace+16)==1
    # Actual original raw-descriptor predicate and STOP, before masking.
    # Category-0xC telemetry is not an equivalent decision point.
    e.intercept(0x10121588,lambda:0) # RTOS flag publication boundary
    for off,value in ((0x14,8),(0x14,0x10),(0x14,0x20),(0x18,8)):
        e.put(state,1);e.put(active_slot,state);e.put(state+b.TWOF_OFF,1,2)
        e.put(state+b.TWOF_OFF+180,0);e.put(state+b.TWOF_OFF+208,1);e.put(trace+16,0)
        e.u.mem_write(M+0x48000,bytes(32));e.put(M+0x48000+off,value);e.put(0x2006800c,0)
        e.ctx.call(0x10121e57,(0x41072800,M+0x48000),limit=100000)
        assert e.word(0x2006800c)==0xc
        assert e.word(state+b.TWOF_OFF+180)==5 and e.word(state+b.TWOF_OFF+208)==0
        assert e.word(trace+16)==1
    native_irq_cases.update(physical_ef_irq_not_false_fatal=True,disabled_irq_not_counted=True,
        generic_category_not_used_as_fatal_stop=True,actual_original_fatal_stop_latched_and_hold_cancelled=True)
    if o.get('frame_count',2)==5:
        from verify_pipeline_v8 import run_pipeline
    else:
        raise ValueError("Only the 5-frame test is included")
    runtime=run_pipeline(e,state,active_slot,o,regs_base,cfg,rows,base,out,bulk=bulk)
    runtime.update(native_irq_cases)
    return dict(paired_native_windows=len(alignments),type5_override_fps=rate,
                frame_count=o.get('frame_count',2),stage='BURST_PENDING_FULL_DATA_VALIDATION' if o.get('frame_count',2)==5 else 'PAIR_PENDING_FULL_DATA_VALIDATION',
                sensor_success=False,cases=runtime)
