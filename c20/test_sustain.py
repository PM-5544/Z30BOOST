"""Unicorn ARM Thumb-2 tests for c20_sustain (25-slot Pool 0 ring + up to 60 frames C20 + single-segment Pool 16 FIFO)."""
import json
import struct
import sys
from pathlib import Path

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_CPSR as CPSR,
    UC_ARM_REG_LR as LR,
    UC_ARM_REG_PC as PC,
    UC_ARM_REG_R0 as R0,
    UC_ARM_REG_R1 as R1,
    UC_ARM_REG_R2 as R2,
    UC_ARM_REG_R3 as R3,
    UC_ARM_REG_R4 as R4,
    UC_ARM_REG_R5 as R5,
    UC_ARM_REG_R6 as R6,
    UC_ARM_REG_R7 as R7,
    UC_ARM_REG_R8 as R8,
    UC_ARM_REG_R9 as R9,
    UC_ARM_REG_R10 as R10,
    UC_ARM_REG_R11 as R11,
    UC_ARM_REG_R12 as R12,
    UC_ARM_REG_SP as SP,
)

import os
root = Path(__file__).resolve().parent
if os.environ.get("REPLAY_C1")=="1": root=root.parent/"sustain27"
lab = Path(r"D:\project\Z30\c30-two-frame-a2")
sys.path[:0] = [str(root.parent/"c20_v25"),str(lab / "v11.2"), str(lab), str(root)]

import build_observer as b  # noqa: E402
import decode_c3b  # noqa: E402
import verify as v  # noqa: E402
from verify_plain_failures import IO  # noqa: E402
from native_runtime import STOP  # noqa: E402

report = json.loads((root / "build-report.json").read_text())
info = report["features"]["burst_observer"]
blob = (root / "candidate" / "WL.PATCH").read_bytes()
pkg = b.card.parse(blob)
stock, resident = b.inputs()

ADDR_P = 0xC2351734
ADDR_QPARAMS_DFT = 0xC2359330
ADDR_EVF_Q0 = 0xC236BB9C
ADDR_EVF_CB = 0xC236BBBC
ADDR_EVF_CFG = 0xC236BBC8
ADDR_EVF_DFT_CFG = 0xC23469BC
ADDR_EVF_DFT_CB = 0x10098F61
ADDR_HW_BUSY0 = 0xC1801D00
ADDR_HW_BUSY1 = 0xC1801D04
ADDR_SW_Q0 = 0xC1809088
ADDR_MIPU0_BUSY = 0xC1809090
ADDR_SW = 0xC1F87A74
G0_MODE_BYTE = 0xC26636BC
PHOTO_REQUEST = 0xC18E4EBC
RAW_EXTENT = 31_315_200
RAW_ALLOC_BYTES = 31_343_616
OUT_UNIT = 3_459_072
Q20 = 7348
CPU_MS = 48_000
ACTIVE_TICKS = (3728 * 490 * 48_000_000 + 72_000_000 - 1) // 72_000_000

TG_SEQ_OFF = 55556
G0_SEQ_OFF = 55560
TG_RING_OFF = 55588
G0_RING_OFF = 80164

PHOTO_STACK = 0x400E8000
MAIN_STACK = 0x400D8000
JPG_STACK = 0x400C8000
TEST_STACK = 0x400B8000

REGS_ORDER = (R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10, R11, R12, SP, LR, PC, CPSR)


def phase_ticks(edge: int) -> int:
    lines = edge * Q20
    return (lines * 980 + 1) // 3


def load_layout(syms: dict) -> dict:
    code_blob = (root / "patch.code").read_bytes()
    vals = struct.unpack_from("<14I", code_blob, syms["observer_sustain_layout"])
    keys = (
        "twof_bank_off",
        "twof_mask_off",
        "twof_cycles_off",
        "twof_period_off",
        "twof_ctrl_off",
        "task_main_off",
        "task_jpg_off",
        "shutter_mode_off",
        "test_shutter_held_off",
        "max_frames_off",
        "rate_switch_gen_off",
        "ctl_off",
        "writer_seen_off", "task_sd_off",
    )
    return dict(zip(keys, vals))


class SustainEnv(v.fixture.Engine):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.mapped_pools = False
        self.pool0_h_next = 0xC2800000
        self.pool0_bk_next = 0x8a600000
        self.pool0_handles = {}
        self.pool0_free_list = []
        self.pool0_remain = 163

        self.yc_next = {8:0xef56a800,9:0xf6bae800}
        self.desc_next = 0xC3000000
        self.yc_handles = {}
        self.pool8_remain = 3
        self.pool9_remain = 3

        self.p16_base = 0xd7596000
        self.p16_remain = 80
        self.p16_handles = {}
        self.split_p16_test = False
        self.force_mipu_fail_at = -1

        self.meta_next = 0xC6000000
        self.meta_freed = []
        self.tasks = []
        self.posted_tasks = []
        self.idmac1_calls = []
        self.mipu_calls = []
        self.jpg_calls = []
        self.sensor_exp_calls = []
        self.tg_period_calls = []
        self.evf_calls = []
        self.clean_calls = []
        self.inv_calls = []
        self.clean_inv_calls = []
        self.files = {}

        self.now = 10_000_000
        self.t0 = 10_000_000
        self.cur_task = None
        self.task_ctxs = {}
        self.hw_events = []
        self.g0_stop_at = None
        self.last_tg_edge = None
        self.current_gen_queued = 0
        self.hw_period_lines = Q20
        self.gen_jpg_bytes = {}
        self.mipu_ms = 35
        self.jpg_ms = 36
        self.sd_ms = 85
        self.layout = {}
        self.rtos_heap_next = 0xC4000000
        self.rtos_allocs = {}
        self.pool3_remain = 4
        self.aux_allocs = {}
        self.force_early_isp_fail = False
        self.isp_prep_calls = 0

    def map_extra_pools(self):
        if self.mapped_pools:
            return
        self.mapped_pools = True
        mapped_regions = list(self.u.mem_regions())
        def map_safe(addr, size):
            end = (addr + size + 4095) & ~4095
            cur = addr & ~4095
            while cur < end:
                # Advance over any already-mapped overlap
                hit = None
                for rs, re_, _ in mapped_regions:
                    if not (re_ < cur or rs >= end):
                        if rs <= cur <= re_:
                            cur = (re_ + 1 + 4095) & ~4095
                            hit = True
                            break
                if hit:
                    continue
                next_end = end
                for rs, re_, _ in mapped_regions:
                    if cur < rs < next_end:
                        next_end = rs & ~4095
                if next_end > cur:
                    self.u.mem_map(cur, next_end - cur)
                    mapped_regions.append((cur, next_end - 1, 7))
                cur = next_end

        for addr, size in (
            (0x8a600000, 0xbd20e200-0x8a600000),
            (0xC1800000, 0x06200000),  # Full 0xC1800000..0xC7A00000 RAM heap (handles, meta, globals)
            (0xef56a800, 6*5568*3712*2),
            (0xD4E00000, 80 * OUT_UNIT),
            (0x40000000, 0x00120000),
        ):
            map_safe(addr, size)
        self.files = {r"A:\Z30\WL.LOG": bytearray(b"keep old")}

    def open(self):
        return super().open()

    def write(self):
        fd, buf, size, out = [self.reg(i) for i in range(4)]
        path, _ = self.active[fd]
        self.files[path].extend(self.read(buf, size))
        self.put(out, size)
        if path.endswith(".JPG") and "\\J" in path and self.cur_task:
            self._yield_task(self.sd_ms * CPU_MS, 0)
        return 0

    def close(self):
        return super().close()

    def sync_write(self):
        ptr, n = self.reg(0), self.reg(1)
        assert ptr % 64 == 0 and 0 < n <= 65536, f"Bad CLEAN span: {ptr:#x} {n}"
        self.dma_tx = (ptr, n, self.read(ptr, min(n, 4096)))
        self.sync_count += 1
        return 0

    def sync_read(self):
        ptr, n = self.reg(0), self.reg(1)
        assert ptr % 64 == 0 and 0 < n <= 65536, f"Bad CLEAN_INVALIDATE span: {ptr:#x} {n}"
        self.sync_count += 1
        return 0

    def _remain(self):
        return {0: self.pool0_remain, 3: self.pool3_remain, 8: self.pool8_remain, 9: self.pool9_remain, 16: self.p16_remain}.get(self.reg(0), 0)

    def _pool_on(self):
        return 1 if self.reg(0) in (0, 3, 8, 9, 16) else 0

    def _raw_alloc(self):
        owner, meta = self.reg(0), self.reg(1)
        if self.pool0_remain < 6:
            return 0
        if self.pool0_free_list:
            h, bk = self.pool0_free_list.pop(0)
        else:
            bk = (self.pool0_bk_next + 63) & ~63
            h = self.pool0_h_next
            self.pool0_h_next += 0x1000
            self.pool0_bk_next += RAW_ALLOC_BYTES
        self.pool0_remain -= 6
        self.pool0_handles[h] = (bk, True)
        self.put(h + 0x00, owner)
        self.put(h + 0x04, h + 0x100)
        self.u.mem_write(h + 0x24, bytes([2, 0]))
        self.u.mem_write(h + 0x26, struct.pack("<HHH", 8400, 5600, 3728))
        self.put(h + 0x34, bk)
        return h

    def _raw_free(self):
        h = self.reg(0)
        if h in self.pool0_handles and self.pool0_handles[h][1]:
            bk, _ = self.pool0_handles[h]
            self.pool0_handles[h] = (bk, False)
            self.pool0_remain += 6
            self.pool0_free_list.append((h, bk))
        return 0

    def _yc_alloc(self, pool):
        if pool == 8:
            if self.pool8_remain < 1:
                return 0
            self.pool8_remain -= 1
        else:
            if self.pool9_remain < 1:
                return 0
            self.pool9_remain -= 1
        h = self.desc_next
        self.desc_next += 0x1000
        plane_base = self.yc_next[pool]
        span = 5568*3712*2
        assert plane_base+span <= {8:0xf6bae800,9:0xfe1f2800}[pool]
        assert all(not live or abs(plane_base-base)>=span for _,base,live in self.yc_handles.values())
        self.yc_next[pool] += span
        self.yc_handles[h] = (pool, plane_base, True)
        self.put(h + 0x18, h + 0x200)
        self.put(h + 0x2C, plane_base)
        self.put(h + 0x18 + 20, plane_base)
        self.put(h + 0x18 + 24, plane_base + 5568 * 3712)
        return h

    def _pool_get(self):
        owner, pool, span = self.reg(0), self.reg(1), self.reg(2)
        assert pool == 16
        units = span // OUT_UNIT
        if self.split_p16_test:
            h = self.desc_next
            rec = h + 0x80
            self.desc_next += 0x1000
            self.put(h + 0, 1)
            self.put(h + 4, rec)
            self.put(rec + 0, self.p16_base)
            self.put(rec + 4, 38 * OUT_UNIT)
            self.put(rec + 8, h)
            return h
        if units > self.p16_remain:
            return 0
        self.p16_remain -= units
        h = self.desc_next
        rec = h + 0x80
        self.desc_next += 0x1000
        base = self.p16_base
        assert base+span==0xe55e8000
        self.p16_handles[h] = (units, True)
        self.put(h + 0, 1)
        self.put(h + 4, rec)
        self.put(rec + 0, base)
        self.put(rec + 4, span)
        self.put(rec + 8, h)
        return h

    def _pool_free_yc16(self):
        h = self.reg(0)
        if h in self.yc_handles and self.yc_handles[h][2]:
            pool, bk, _ = self.yc_handles[h]
            self.yc_handles[h] = (pool, bk, False)
            if pool == 8:
                self.pool8_remain += 1
            else:
                self.pool9_remain += 1
        elif h in self.p16_handles and self.p16_handles[h][1]:
            units, _ = self.p16_handles[h]
            self.p16_handles[h] = (units, False)
            self.p16_remain += units
        return 0

    def _m_alloc(self):
        mc = self.meta_next
        self.meta_next += 0x20000
        self.u.mem_write(mc, b"\x00" * 0x10000)
        return mc

    def _m_copy(self):
        src, dst = self.reg(0), self.reg(1)
        self.u.mem_write(dst, bytes(self.u.mem_read(src, 0x31A0)))
        for i in range(31):
            ln = self.word(src + 0x2948 + 8 * i)
            sp = self.word(src + 0x294C + 8 * i)
            dp = self.word(dst + 0x294C + 8 * i)
            self.put(dst + 0x2948 + 8 * i, ln)
            if ln:
                self.u.mem_write(dp, bytes(self.u.mem_read(sp, ln)))
        return 0

    def _m_free(self):
        self.meta_freed.append(self.reg(0))
        return 1

    def _rtos_malloc(self):
        sz = self.reg(0)
        p = self.rtos_heap_next
        self.rtos_heap_next += (sz + 63) & ~63
        self.rtos_allocs[p] = sz
        self.u.mem_write(p, b"\x00" * sz)
        return p

    def _rtos_free(self):
        p = self.reg(0)
        assert p in self.rtos_allocs, f"Unexpected RTOS_FREE({p:#x})"
        self.rtos_allocs.pop(p)
        return 0

    def _aux_alloc(self):
        if self.force_early_isp_fail or self.pool3_remain < 1:
            return 0
        self.pool3_remain -= 1
        p = self.desc_next
        self.desc_next += 0x1000
        self.u.mem_write(p, b"\x00" * 0xE00)
        self.put(p + 0x04, p + 0xE00)
        self.put(p + 0x2C, 0x11223344)
        self.aux_allocs[p] = True
        return p

    def _aux_free(self):
        p = self.reg(0)
        if p in self.aux_allocs and self.aux_allocs[p]:
            self.aux_allocs[p] = False
            self.pool3_remain += 1
        return 0

    def _isp_prep_run(self):
        task = self.reg(0)
        img = self.word(task + 0x0C)
        mc = self.word(img + 0x3A4)
        aux = self.word(img + 0x264)
        assert task and img and mc and aux
        # Simulate writing task+0x588..0x3f9c, mc+0x45c, and mutating synth_aux (to verify img_a->aux is untouched)
        self.u.mem_write(task + 0x588, struct.pack("<II", 0xCAFE0001, 0xCAFE0002))
        self.u.mem_write(task + 0x3F94, struct.pack("<II", 0x12345678, 0x9ABCDEF0))
        self.u.mem_write(mc + 0x45C, struct.pack("<II", 0xBEEF0001, 0xBEEF0002))
        self.u.mem_write(aux + 0x34, b"\x77" * 32)
        self.isp_prep_calls += 1
        if self._yield_task(11 * CPU_MS, 0):
            return None
        return 0

    def _ev_create(self):
        self.put(self.reg(0), 0x100 + len(self.tasks))
        return 0

    def _task_create(self):
        t, entry = self.reg(0), self.reg(1)
        self.put(t, 0x200 + len(self.tasks))
        self.tasks.append((t, entry, self.word(t + 44)))
        return 0

    def _task_post(self):
        t, ev = self.reg(0), self.reg(1)
        self.posted_tasks.append((t, ev, self.now))
        if t == self.state_addr + self.layout["task_sd_off"] and "sd" in self.task_ctxs:
            self.task_ctxs["sd"]["active"] = True
        if t == self.state_addr + self.layout["task_main_off"] and "main" in self.task_ctxs:
            self.task_ctxs["main"]["active"] = True
            self.task_ctxs["main"]["wake"] = min(self.task_ctxs["main"]["wake"], self.now)
        elif t == self.state_addr + self.layout["task_jpg_off"] and "jpg" in self.task_ctxs:
            self.task_ctxs["jpg"]["active"] = True
            self.task_ctxs["jpg"]["wake"] = min(self.task_ctxs["jpg"]["wake"], self.now)
        return 0

    def _save_regs(self):
        return [self.u.reg_read(r) for r in REGS_ORDER]

    def _restore_regs(self, saved):
        # Restore CPSR before banked SP/LR, and keep PC last
        self.u.reg_write(CPSR, saved[16])
        for r, val in zip(REGS_ORDER[:-1], saved[:-1]):
            self.u.reg_write(r, val)

    def _yield_task(self, delay_ticks: int, ret_val: int):
        if not self.cur_task:
            return False
        saved = self._save_regs()
        saved[0] = ret_val & 0xFFFFFFFF
        saved[15] = saved[14]  # PC <- LR (preserve Thumb T bit on resume)
        self.task_ctxs[self.cur_task]["regs"] = saved
        self.task_ctxs[self.cur_task]["wake"] = self.now + max(1, delay_ticks)
        self.u.emu_stop()
        return True

    def _sleep(self):
        ms = self.reg(0)
        if self._yield_task(max(1, ms) * CPU_MS, 0):
            return None
        return 0

    def _idmac1(self):
        desc = self.reg(0)
        mode, ss, ds, wb, h = struct.unpack("<HHHHH", self.u.mem_read(desc, 10))
        src, dst = self.word(desc + 12), self.word(desc + 16)
        assert mode == 1 and wb == 8400 and h == 3728
        self.idmac1_calls.append((src, dst, self.now))
        self.u.mem_write(dst, bytes(self.u.mem_read(src, 4096)))
        self.u.mem_write(dst + RAW_EXTENT - 4096, bytes(self.u.mem_read(src + RAW_EXTENT - 4096, 4096)))
        if self._yield_task(22 * CPU_MS, 0):
            return None
        return 0

    def _mipu_prep(self):
        job, cmd, payload = self.reg(0), self.reg(1), self.reg(2)
        assert not (0xC236BB98 <= cmd < 0xC236BB98 + 0x8F0), "prep touched OEM Q0 cmd"
        assert not (0xC236BB98 <= payload < 0xC236BB98 + 0x8F0), "prep touched OEM Q0 payload"
        self.put(cmd, job)
        self.put(cmd + 4, payload)
        self.last_priv_job = job
        return 0

    def _mipu_submit_q0(self):
        cmd, timeout = self.reg(0), self.reg(1)
        assert not (0xC236BB98 <= cmd < 0xC236BB98 + 0x8F0), "submit touched OEM Q0"
        assert timeout == 3000
        assert self.word(0xC236BB98) == 1, "Q0 busy flag not held during private submit"
        p = self.word(cmd)
        assert p == self.last_priv_job
        if getattr(self,"model_oem",False):
            assert self.word(p+0x374)==1
            assert not hasattr(self,"off_exit") and self.word(ADDR_EVF_Q0)==0
        idx = len(self.mipu_calls)
        raw_h = self.word(p + 0x008)
        yc_y = self.word(p + 0x1D8)
        self.mipu_calls.append((0, raw_h, yc_y, self.now))
        assert p != ADDR_P and (p % 64) == 0
        rc = 1 if idx == self.force_mipu_fail_at else 0
        if self._yield_task(self.mipu_ms * CPU_MS, rc):
            return None
        return rc

    def _submit_tail(self):
        cmd=self.reg(0)
        assert self.reg(1)==3000 and self.word(0xc236c488)==1
        assert not 0xc236bb98<=cmd<0xc236cd78
        p=self.word(cmd)
        assert p==self.last_priv_job and p!=ADDR_P and self.word(p+0x374)==0
        assert self.word(ADDR_EVF_Q0)==1 and self.now>=self.off_exit+500*CPU_MS
        idx=len(self.mipu_calls)
        self.mipu_calls.append((1,self.word(p+8),self.word(p+0x1d8),self.now))
        rc=int(idx==self.force_mipu_fail_at)
        if self._yield_task(self.mipu_ms*CPU_MS,rc):return None
        return rc

    def _mipu_enq(self):
        q, p = self.reg(0), self.reg(1)
        if not self.cur_task and p == ADDR_P:
            return 1
        if getattr(self,"model_oem",False):
            assert self.word(p+0x374)==(1 if q==0 else 0)
            if q==1:
                assert self.word(ADDR_EVF_Q0)==1 and self.now>=self.off_exit+500*CPU_MS
            else:
                assert not hasattr(self,"off_exit") and self.word(ADDR_EVF_Q0)==0
        idx = len(self.mipu_calls)
        raw_h = self.word(p + 0x008)
        yc_y = self.word(p + 0x1D8)
        self.mipu_calls.append((q, raw_h, yc_y, self.now))
        assert p != ADDR_P and (p % 64) == 0
        rc = 0 if idx == self.force_mipu_fail_at else 1
        if self._yield_task(self.mipu_ms * CPU_MS, rc):
            return None
        return rc

    def _jpeg_prep(self):
        out_ptr = struct.unpack("<I", self.u.mem_read(self.u.reg_read(SP), 4))[0]
        self.u.mem_write(out_ptr, struct.pack("<6I", 5, 0, 0, 0, 0, 0))
        return 0

    def _jpeg_build(self):
        a, jf, j = self.reg(0), self.reg(1), self.reg(2)
        yc_d, out_arr, max_b = self.word(a), self.word(a + 4), self.word(a + 8)
        dst = self.word(out_arr + 8)
        self.put(j + 20, self.word(yc_d + 20))
        self.put(j + 24, self.word(yc_d + 24))
        self.put(j + 28, dst)
        self.put(j + 32, max_b)
        return 0

    def _jpeg_sync(self):
        j = self.reg(0)
        dst = self.word(j + 28)
        idx = len(self.jpg_calls)
        self.jpg_calls.append((idx, dst, self.now))
        n = self.size_for(idx) if hasattr(self,"size_for") else 4_520_000 + ((idx * 1733) & 0xFFFF)
        assert n <= 6_711_180
        head = b"\xFF\xD8\xFF\xE0" + struct.pack("<II", idx, n) + b"\xAA" * 64
        tail = b"\x55" * 62 + b"\xFF\xD9"
        self.u.mem_write(dst, head)
        self.u.mem_write(dst + n - 64, tail)
        self.gen_jpg_bytes[idx] = (n, head, tail)
        self.put(j + 16 * 4, 0)
        self.put(j + 17 * 4, 10_000)
        self.put(j + 18 * 4, n)
        self.put(j + 19 * 4, 1)
        self.put(j + 20 * 4, 10_200)
        self.put(j + 21 * 4, n)
        if self._yield_task(self.jpg_ms * CPU_MS, 0):
            return None
        return 0

    def _evf_stop(self):
        self.evf_calls.append(("stop", self.now))
        self.put(ADDR_EVF_Q0, 0)
        self.put(ADDR_HW_BUSY0, 0)
        self.put(ADDR_MIPU0_BUSY, 0)
        if self._yield_task(CPU_MS, 0):
            return None
        return 0

    def _evf_cfg(self):
        self.evf_calls.append(("cfg", self.now))
        self.put(ADDR_SW_Q0, 1)
        return 0

    def _evf_resume(self):
        self.evf_calls.append(("resume", self.now))
        self.put(ADDR_EVF_Q0, 1)
        return 1

    def _sensor_exp_set(self):
        a0, a1 = self.reg(0), self.reg(1)
        self.sensor_exp_calls.append((
            a0, a1, self.word(a1 + 0xA0),
            struct.unpack("<H", self.u.mem_read(a1 + 0xB8, 2))[0],
            self.current_gen_queued + 1, self.now,
        ))
        return 0

    def _tg_period_set(self):
        a0, a1 = self.reg(0), self.reg(1)
        lines = self.word(a1 + 0xA0)
        self.tg_period_calls.append((a0, a1, lines, self.current_gen_queued + 1, self.now))


        return 0

    def _g0_prepare_launch(self):
        leaf = self.reg(0)
        h = self.word(leaf + 12)
        bk = self.word(h + 0x34)
        twof = self.state_addr + b.TWOF_OFF
        self.u.mem_write(twof + self.layout["twof_bank_off"], struct.pack("<4I", bk, 0, 0, 0))
        self.put(twof + self.layout["twof_mask_off"], self.word(twof + self.layout["twof_mask_off"]) | 1)
        self.current_gen_queued += 1
        gen = self.current_gen_queued
        edge = self.t0 + phase_ticks(gen)
        self.hw_events.append((edge - 4000, "tg86", edge - 4000))
        self.hw_events.append((edge, "tg87", (gen, edge)))
        self.hw_events.append((edge + 68_000, "irq96", (gen + 1, edge + 68_000)))
        self.hw_events.append((edge + 1285680, "g0_end", edge + 1285680))
        return 1

    def _g0_stop(self):
        if self.g0_stop_at is None:
            ack_t = self.now + 960
            self.g0_stop_at = ack_t
            self.hw_events.append((ack_t, "g0_ack", ack_t))
        return 0

    def click_menu(self, menu_action: int, state: int, row: int, active_slot: int):
        u = self.u
        u.reg_write(SP, TEST_STACK)
        u.reg_write(LR, STOP | 1)
        u.reg_write(R0, state)
        u.reg_write(R1, row)
        u.reg_write(R2, active_slot)
        u.reg_write(R3, 0xDEADBEEF)
        u.emu_start(menu_action | 1, STOP, count=2_000_000)
        return self.word(state + 12)

    def stub(self, even_addr, fn):
        site = even_addr & ~1
        if not hasattr(self, "_stub_hooks"):
            self._stub_hooks = {}
        if site in self._stub_hooks:
            self.u.hook_del(self._stub_hooks[site])

        def answer(u, pc, size, data):
            res = fn()
            if res is not None:
                u.reg_write(R0, res & 0xFFFFFFFF)
                u.reg_write(PC, u.reg_read(LR))

        self._stub_hooks[site] = self.u.hook_add(UC_HOOK_CODE, answer, begin=site, end=site)

    def call(self, fn_addr, *args):
        u = self.u
        for idx, val in enumerate(args[:4]):
            u.reg_write((R0, R1, R2, R3)[idx], val & 0xFFFFFFFF)
        sp = TEST_STACK
        if len(args) > 4:
            extra = args[4:]
            sp -= len(extra) * 4
            u.mem_write(sp, struct.pack(f"<{len(extra)}I", *extra))
        u.reg_write(SP, sp)
        u.reg_write(LR, STOP | 1)
        prev = self.cur_task
        self.cur_task = None
        u.emu_start(fn_addr | 1, STOP, count=2_000_000)
        self.cur_task = prev
        return u.reg_read(R0)


def make_env(*,real_wait=False):
    base = 0xD0010000
    e = SustainEnv(stock, resident.image, pkg, base)
    e.base = base
    state = v.M + info["state_offset"]
    e.state_addr = state
    orig_intercept = e.intercept
    e.intercept = lambda site, fn: None if site in (0x1021994A,0x100b0966) or (real_wait and site==0x10199eca) else orig_intercept(site, fn)
    try:
        v.seed_engines(e, e, state)
    finally:
        e.intercept = orig_intercept
    e.map_extra_pools()

    syms = {t[2]: int(t[0], 16) for line in (root / "symbols.txt").read_text().splitlines() if len(t := line.split()) == 3}
    e.layout = load_layout(syms)
    e.syms = syms
    e.code_base = base + int(info["code"], 16) - pkg.link_base

    init_fn = base + int(info["init"], 16) - pkg.link_base
    e.put(0x40000100, 2,56,0,0,0,0,0x0205,0x6926A9DF)
    e.call(init_fn, 0x40000100, base, len(pkg.tail))

    for addr, fn in (
        (0x100CC63D, e._remain),
        (0x10141C95, e._pool_on),
        (0x10141CDF, e._raw_alloc),
        (0x10141D7B, e._raw_free),
        (0x10142A79, lambda: e._yc_alloc(8)),
        (0x10142ACB, lambda: e._yc_alloc(9)),
        (0x100CC513, e._pool_get),
        (0x10142B51, e._pool_free_yc16),
        (0x101418B7, e._m_alloc),
        (0x101419CB, e._m_copy),
        (0x10141B39, e._m_free),
        (0x10211F4D, e._rtos_malloc),
        (0x10211F5F, e._rtos_free),
        (0x10142117, e._aux_alloc),
        (0x10142149, e._aux_free),
        (0x10072B69, lambda: 0),
        (0x10072AE7, lambda: 0),
        (0x10078433, lambda: 21),
        (0x100A25F1, e._isp_prep_run),
        (0x10199D79, e._ev_create),
        (0x10219877, e._task_create),
        (0x10199CD7, lambda: 0),
        (0x10199CDD, e._task_post),
        (0x10199C91, lambda: 0),
        (0x101F4B19, e._idmac1),
        (0x100AA1E1, e._mipu_enq),
        (0x100aaac3, lambda:0),
        (0x100AAC4B, e._mipu_prep),
        (0x100C9E99, e._mipu_submit_q0),(0x100C9F25,e._submit_tail),
        (0x100A5FB5, e._jpeg_prep),
        (0x100978A5, e._jpeg_build),
        (0x10219469, e._jpeg_sync),
        (0x1021994B, e._sleep),
        (0x100AA70B, e._evf_stop),
        (0x100AA5CF, e._evf_cfg),
        (0x100AA62D, e._evf_resume),
        (0x100AA665, lambda: 1),
        (0x1020BB8B, lambda: 0),
        (0x10204B0D, lambda: 0),
        (0x10204B49, lambda: 0),
        (0x10204B7D, lambda: 0),

        (0x100B4333, e._g0_prepare_launch),
        (0x100cb573, lambda: 1),  # IRQ mask programming only; run real policy/STOP
    ):
        e.stub(addr & ~1, fn)

    e.put(0xc26636a4,0x100,0x100,0x100,0x100,0x100,0)
    e.put(ADDR_SW, 0)
    e.put(ADDR_EVF_Q0, 1)
    e.put(ADDR_EVF_CB, ADDR_EVF_DFT_CB)
    e.put(ADDR_EVF_CFG, ADDR_EVF_DFT_CFG)
    e.put(ADDR_HW_BUSY0, 0)
    e.put(ADDR_HW_BUSY1, 0)
    e.put(ADDR_SW_Q0, 1)
    e.put(ADDR_MIPU0_BUSY, 0)
    e.put(ADDR_QPARAMS_DFT, 0x11223344)
    e.put(0xC26645F4, 0x10000)
    for i in range(31):
        e.put(0xC26645F4 + 4 + 4 * i, 0x100)
    e.put(0xC23469BC + 0x360, 0xC3600000)
    e.u.mem_write(0xC3600000, b"\x00" * 0x4000)
    e.u.mem_write(0xC18C9480, bytes([0] * 16))

    c_begin = e.code_base
    c_end = c_begin + len((root / "patch.code").read_bytes())

    def _cache_op_hook(u, pc, size, _):
        if size == 2:
            ins = int.from_bytes(u.mem_read(pc, 2), "little")
            if (ins & 0xFF87) == 0x4780:
                tgt = e.reg((ins >> 3) & 0xF)
                if tgt == 0x10204B0D:
                    e.clean_calls.append((e.reg(0), e.reg(1)))
                elif tgt == 0x10204B49:
                    e.inv_calls.append((e.reg(0), e.reg(1)))
                elif tgt == 0x10204B7D:
                    e.clean_inv_calls.append((e.reg(0), e.reg(1)))

    # Only BLX register sites need the cache audit.
    code=bytes(e.u.mem_read(c_begin,c_end-c_begin))
    for i in range(0,len(code)-1,2):
        if (struct.unpack_from("<H",code,i)[0]&0xff87)==0x4780:
            e.u.hook_add(UC_HOOK_CODE,_cache_op_hook,begin=c_begin+i,end=c_begin+i)
    return e


def _setup_exposure_and_alloc(e: SustainEnv):
    state = e.state_addr
    twof = state + b.TWOF_OFF
    code_base, syms = e.code_base, e.syms
    active_slot = e.base + int(info["active_slot"], 16) - pkg.link_base
    action = e.base + int(info["action"], 16) - pkg.link_base

    st = e.click_menu(action, state, 0, active_slot)
    assert st == 1, f"Expected ST_ARMED (1), got {st}"
    e.call(code_base + syms["c30_entry"], state)
    e.call(code_base + syms["jpg_entry"], state)
    e.call(code_base + syms["sd_entry"], state)

    img_a = 0xC2400000
    meta_a = 0xC2500000
    aux_a = 0xC2480000
    e.u.mem_write(img_a, b"\x00" * 0x1300)
    e.u.mem_write(meta_a, b"\x00" * 0x10000)
    e.u.mem_write(aux_a, b"\x5A" * 0xE00)
    e.put(img_a + 0, 1)
    e.put(img_a + 0x264, aux_a)
    e.put(img_a + 0x3A4, meta_a)
    for k in range(8):
        e.put(meta_a + 0x45C + 4 * k, 0x12340000 + k)

    h_a = e.call(0x10141CDF, 1, meta_a)
    assert h_a != 0
    bk_a = e.word(h_a + 0x34)
    e.put(img_a + 0x1EC, h_a)
    e.put(img_a + 0x30C, 0)
    e.u.mem_write(bk_a, b"\xA5" * 4096)
    e.u.mem_write(bk_a + RAW_EXTENT - 4096, b"\x5A" * 4096)

    e.u.mem_write(G0_MODE_BYTE, b"\x81")
    e.call(code_base + syms["twof_on_alloc_a"], state, img_a, h_a)
    assert e.word(twof + 4) == 2
    assert e.word(twof + 0) == 1
    assert e.pool0_remain == 163 - 26 * 6, f"Expected 7 remain after 26 leases, got {e.pool0_remain}"

    q = PHOTO_REQUEST
    e.u.mem_write(q, b"\x00" * 0x100)
    e.u.mem_write(q, struct.pack("<B", 5))
    e.put(q + 0x10, 1)
    e.put(q + 0xA0, 4896)
    e.u.mem_write(q + 0xA8, struct.pack("<H", 490))
    e.put(q + 0xAC, 5640)
    e.u.mem_write(q + 0xB8, struct.pack("<H", 1980))
    e.put(q + 0xBC, 6000)

    pkt_buf = 0xC2401000
    lens_buf = 0xC2401100
    reg_dump = 0xC2401200
    e.u.mem_write(pkt_buf, b"\x00" * 64)
    rec_fn = code_base + syms["observer_record"]
    e.call(rec_fn, state, 228, pkt_buf)
    exp_b8 = e.word(state + info["exp_b8_offset"])
    assert exp_b8 == (Q20 - (4896 - 2 * 1980)) // 2
    assert e.word(q + 0xA0) == Q20

    e.u.mem_write(pkt_buf, struct.pack("<BBBBB", 0x81, 0, 3, 0, 0) + struct.pack("<BBBH", 0x81, 0, 7, exp_b8))
    e.u.mem_write(lens_buf, struct.pack("<HHH", 5, 5, 0))
    e.u.mem_write(reg_dump, struct.pack("<14I", pkt_buf, lens_buf, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x1013A361))
    e.call(rec_fn, state, 229, reg_dump)
    assert e.word(state + info["exp_b8_offset"] + 8) == exp_b8

    p360 = 0xC3610000
    p364 = 0xC3620000
    e.put(ADDR_P + 0x008, h_a)
    e.put(ADDR_P + 0x35C, meta_a + 0x45C)
    e.put(ADDR_P + 0x360, p360)
    e.put(ADDR_P + 0x364, p364)
    e.put(ADDR_P + 0x374, 1)
    e.put(ADDR_P + 0x380, img_a)
    # Synthetic type-5 timing table. Execute actual op5/op3, including all taps.
    base = 0xC3000000
    e.put(0xC18E4FEC + 0x14, base)
    for bank in (0,1):
        e.u.mem_write(base+0x19b0+0x20+48*bank+6,bytes([1,0,1,0,bank,2,1]))
    for addr,record in [(0x10139f44,e._sensor_exp_set),(0x1013b83c,e._tg_period_set)]:
        e.u.hook_add(UC_HOOK_CODE,lambda m,a,n,d:d(),record,begin=addr,end=addr)
    # Return after the packet witness and prologue; do not model serial I/O.
    e.u.mem_write(0x10140200,bytes.fromhex("0020bde8f081"))
    from unicorn import UC_HOOK_MEM_WRITE
    e.mmio=[]
    def writes(m,k,a,n,value,d):
        e.mmio.append((a,value))
    e.u.hook_add(UC_HOOK_MEM_WRITE,writes,begin=0x20063000,end=0x20063fff)
    e.stop_writes=[]
    def observe_stop(m,k,a,n,value,d):
        # No standalone STOP from a patch worker. Only Group0Task after END.
        assert value==0x400 and m.reg_read(PC)==0x10121896 and e.in_policy
        assert not e.stop_writes and not e.word(0xc26636a4)&0x100
        e.stop_writes.append(e.now)
        e._g0_stop()
    e.u.hook_add(UC_HOOK_MEM_WRITE,observe_stop,begin=0x2006800c,end=0x2006800c)
    return img_a, h_a, bk_a


def test_type5_fixed():
    e = make_env()
    _setup_exposure_and_alloc(e)
    state = e.state_addr
    q = PHOTO_REQUEST

    def call_type5(r1, r5):
        u = e.u
        u.reg_write(R0, 100)
        u.reg_write(R3, 200)
        u.reg_write(R1, r1)
        u.reg_write(R5, r5)
        u.reg_write(SP, TEST_STACK)
        u.emu_start(0x1013B60E | 1, 0x1013B622, count=50_000)
        return u.reg_read(R0)

    assert call_type5(5, q) == Q20
    # Unmatched request preserves R0 = 300 on fallback to period_original
    e.put(q + 0xA0, 12345)
    e.u.mem_write(q + 0x3C, b"\x01")
    assert call_type5(5, q) == 12345
    e.u.mem_write(q + 0x3C, b"\x00")
    print("[PASS] test_type5_fixed (fixed 7348 lines)")


def _make_task_ctx(fn_addr, stack, arg0, arg1, base_cpsr, active=False):
    regs = [0] * len(REGS_ORDER)
    regs[0] = arg0 & 0xFFFFFFFF
    regs[1] = arg1 & 0xFFFFFFFF
    regs[13] = stack
    regs[14] = STOP | 1
    regs[15] = fn_addr | 1
    regs[16] = (base_cpsr | 0x20) & 0xFFFFFFFF
    return {"regs": regs, "wake": 0, "active": active, "done": False}


def run_sustain_scenario(
    target_frames=60,
    tpl_ms=None,
    release_after_gen=None,
    split_p16=False,
    force_early_isp_fail=False,
    mipu_ms=35,
    jpg_ms=36,
    sd_ms=85,
    full=False, configure=None,
):
    e = make_env()
    e.split_p16_test = split_p16
    e.force_early_isp_fail = force_early_isp_fail
    e.mipu_ms = mipu_ms
    e.jpg_ms = jpg_ms
    e.sd_ms = sd_ms
    state = e.state_addr
    twof = state + b.TWOF_OFF
    code_base, syms = e.code_base, e.syms

    pending_clock = {}
    c_begin = code_base
    c_end = c_begin + len((root / "patch.code").read_bytes())

    def clock_cb(u, pc, size, _):
        if pc in pending_clock:
            lo, hi, tv = pending_clock.pop(pc)
            u.reg_write(v.UC_REGS[lo], tv & 0xFFFFFFFF)
            u.reg_write(v.UC_REGS[hi], tv >> 32)
        if size == 4:
            a, w2 = struct.unpack("<HH", u.mem_read(pc, 4))
            if (a & 0xFFF0) == 0xEC50 and (w2 & 0xF0F) == 0xF0E:
                pending_clock[pc + 4] = ((w2 >> 12) & 15, a & 15, e.now)

    clock_h=[]
    code=bytes(e.u.mem_read(c_begin,c_end-c_begin))
    for i in range(0,len(code)-3,2):
        a,b2=struct.unpack_from("<HH",code,i)
        if (a&0xfff0)==0xec50 and (b2&0xf0f)==0xf0e:
            clock_h.append(e.u.hook_add(UC_HOOK_CODE,clock_cb,begin=c_begin+i,end=c_begin+i+4))

    img_a, h_a, bk_a = _setup_exposure_and_alloc(e)
    if full: e.put(state+212,768)
    if configure: configure(e)
    e.in_policy=False
    e._orig_meta_snap = bytes(e.u.mem_read(0xC2500000, 0x31A0))
    e._orig_aux_snap = bytes(e.u.mem_read(0xC2480000, 0xD98))
    e._orig_img_snap = bytes(e.u.mem_read(0xC2400000, 0x3A8))

    L = e.layout
    e.put(state + L["shutter_mode_off"], 1)
    e.put(state + L["test_shutter_held_off"], 1)
    assert e.word(twof + 576 + 25*72 + 16) == 96

    t0 = e.t0
    e.now = t0 - 150_000
    e.u.mem_write(twof + 184, struct.pack("<Q", t0 - 200_000))  # t_a_kick
    e.u.mem_write(twof + 144, struct.pack("<Q", t0 - 400_000))  # alloc_tick
    e.u.mem_write(twof + L["twof_bank_off"], struct.pack("<4I", bk_a, 0, 0, 0))
    e.put(twof + L["twof_mask_off"], 1)
    e.put(twof + L["twof_cycles_off"], 490)
    e.put(twof + L["twof_cycles_off"] + 4, 490)
    e.put(twof + L["twof_period_off"], Q20)
    e.put(twof + L["twof_period_off"] + 4, Q20)
    e.put(twof + L["twof_period_off"] + 8, 3)    # a_tg_mask
    e.put(twof + L["twof_ctrl_off"], 0x11022)
    e.put(twof + L["twof_ctrl_off"] + 4, 0x11122)
    e.put(twof + L["twof_ctrl_off"] + 8, 3)      # a_tg_ctrl_mask

    # Frame 0 TG & IRQ96 + Frame 0 end + async ISP template events
    e.hw_events.append((t0 - 4000, "tg86", t0 - 4000))
    e.hw_events.append((t0, "tg87", (0, t0)))
    e.hw_events.append((t0 + 68_000, "irq96", (1, t0 + 68_000)))
    e.hw_events.append((t0+1285680,"g0_end",t0+1285680))
    if tpl_ms is not None:
        e.hw_events.append((t0 + tpl_ms * CPU_MS, "tpl_ready", t0 + tpl_ms * CPU_MS))
        if tpl_ms >= 1000:
            # Fallback mode (OEM ISP after burst end): simulate OEM Frame A writer completion too
            e.hw_events.append((t0 + (tpl_ms + 150) * CPU_MS, "writer_seen", t0 + (tpl_ms + 150) * CPU_MS))

    base_cpsr = e.u.reg_read(CPSR)
    e.task_ctxs = {
        "photo": _make_task_ctx(0x1011724a, PHOTO_STACK, state, 0, base_cpsr, active=True),
        "main": _make_task_ctx(code_base + syms["c30_worker"], MAIN_STACK, state, 1, base_cpsr, active=False),
        "sd": _make_task_ctx(code_base + syms["sd_worker"], 0x400A8000, state, 1, base_cpsr, active=False),
        "jpg": _make_task_ctx(code_base + syms["jpeg_worker"], JPG_STACK, state, 1, base_cpsr, active=False),
    }

    # Use the installed event-4 entry and its real control flow. Only
    # the RTOS event wait/clear service itself is stubbed by the fixture.
    e.task_ctxs['photo']['regs'][4]=PHOTO_REQUEST
    e.task_ctxs['photo']['regs'][5]=0
    e.task_ctxs['photo']['regs'][7]=100
    order = ["photo", "main", "jpg", "sd"]
    rr = 0
    for step in range(250_000):
        # Deliver due hardware events
        e.hw_events.sort(key=lambda x: x[0])
        while e.hw_events and e.hw_events[0][0] <= e.now:
            t_ev, kind, pay = e.hw_events.pop(0)
            lo_t, hi_t = t_ev & 0xFFFFFFFF, t_ev >> 32
            if kind=="dense_irq":
                for base,off,tag,num in [(TG_RING_OFF,TG_SEQ_OFF,86,18),(G0_RING_OFF,G0_SEQ_OFF,94,4)]:
                    seq=e.word(state+off)
                    for _ in range(num):
                        e.u.mem_write(state+base+(seq&1023)*24,struct.pack("<IIIIII",tag|(1<<24),seq,lo_t,hi_t,1,0))
                        seq+=1
                    e.put(state+off,seq)
            elif kind == "tg86":
                seq = e.word(state + TG_SEQ_OFF)
                e.u.mem_write(state + TG_RING_OFF + (seq & 1023) * 24, struct.pack("<IIIIII", 86 | (1 << 24), seq, lo_t, hi_t, 0x403, 0))
                e.put(state + TG_SEQ_OFF, seq + 1)
            elif kind == "tg87":
                gen, edge = pay
                seq = e.word(state + TG_SEQ_OFF)
                e.u.mem_write(state + TG_RING_OFF + (seq & 1023) * 24, struct.pack("<IIIIII", 87 | (1 << 24), seq, lo_t, hi_t, 0x80, 0))
                e.put(state + TG_SEQ_OFF, seq + 1)
                e.last_tg_edge = edge
                if release_after_gen is not None and gen >= release_after_gen:
                    e.put(state + L["test_shutter_held_off"], 0)
            elif kind == "irq96":
                cnt, irq_t = pay
                e.put(twof + 12, cnt)
                e.u.mem_write(twof + 24, struct.pack("<Q", irq_t))
            elif kind == "g0_end":
                seq = e.word(state + G0_SEQ_OFF)
                e.u.mem_write(state + G0_RING_OFF + (seq & 1023) * 24, struct.pack("<IIIIII", 94 | (1 << 24), seq, lo_t, hi_t, 6, 0))
                e.put(state + G0_SEQ_OFF, seq + 1)
                # Normal handler is queued by the end-of-readout interrupt,
                # independently of what the patch decides. Actual OEM stop site.
                e.hw_events.append((t_ev+5760,"policy",0))
            elif kind == "policy":
                if getattr(e,"fault_case","")=="no_policy" and e.current_gen_queued==7:continue
                e.in_policy=True
                for reg,val in [(SP,TEST_STACK),(R4,0xc26636a4),(LR,STOP|1)]:
                    e.u.reg_write(reg,val)
                e.u.emu_start(0x100b0c01,0x100b0c08,count=150000)
                assert e.u.reg_read(PC)==0x100b0c08
                e.in_policy=False
            elif kind == "g0_ack":
                seq = e.word(state + G0_SEQ_OFF)
                e.u.mem_write(state + G0_RING_OFF + (seq & 1023) * 24, struct.pack("<IIIIII", 94 | (1 << 24), seq, lo_t, hi_t, 8, 0))
                e.put(state + G0_SEQ_OFF, seq + 1)
            elif kind=="probe":
                pay(e)
            elif kind=="other_photo":
                dump=0xc24b4000
                e.put(dump+16,0xc2402000)
                e.call(code_base+syms["observer_record"],state,31,dump)
            elif kind=="button":
                e.put(ADDR_SW,pay)
            elif kind=="bank1":
                e.put(ADDR_HW_BUSY1,pay)
            elif kind=="oem_m":
                # Use the installed ROM branch, not a synthetic success flag.
                for reg,val in [(SP,TEST_STACK),(R0,1),(R4,img_a),(R5,ADDR_P),(LR,STOP|1)]:
                    e.u.reg_write(reg,val)
                e.u.emu_start(0x100a30dd,0x100a30ee,count=50000)
                assert e.u.reg_read(PC)==0x100a30ee
            elif kind == "oem_writer":
                # Run the installed WRITER tap even with a saturated trace.
                r4,r5=0xc24b0000,0xc24b0200
                e.put(r4+0x7c,1)
                if getattr(e,"fault_case","")=="bad_marker":
                    e.u.mem_write(e.jpg_calls[50][1],bytes(2))
                e.put(r4+12,img_a)
                if getattr(e,"fault_case","")=="foreign_writer":e.put(r4+12,img_a+8)
                e.put(r5+0x30,0)
                for reg,value in [(R0,getattr(e,"stock_writer_rc",0)),(R4,r4),(R5,r5),(R6,img_a),(SP,TEST_STACK),(LR,STOP|1)]:
                    e.u.reg_write(reg,value)
                e.u.emu_start(0x1009fc35,0x1009fc3c,count=50000)
                assert e.u.reg_read(PC)==0x1009fc3c
            elif kind=="evf_tick":
                e.put(ADDR_EVF_Q0,1)
                for reg,val in [(SP,TEST_STACK),(R0,0),(R1,0xc24b1000),(R6,0xc24b1000),(LR,STOP|1)]:
                    e.u.reg_write(reg,val)
                e.u.emu_start(0x1009df35,0x1009df40,count=50000)
                assert e.u.reg_read(PC)==0x1009df40
                if not e.task_ctxs["main"]["done"]:
                    e.hw_events.append((e.now+33*CPU_MS,"evf_tick",0))
            elif kind == "tpl_ready":
                # Execute real compiled ARM hook_mipu between task slices
                e.call(code_base + syms["hook_mipu"], state, 0, ADDR_P, img_a)
            elif kind == "writer_seen":
                e.put(state + L["writer_seen_off"], 1)

        active_tasks = [k for k in order if e.task_ctxs[k]["active"] and not e.task_ctxs[k]["done"]]
        if not active_tasks:
            break

        ready = []
        for offset_i in range(len(order)):
            name = order[(rr + offset_i) % len(order)]
            ctx = e.task_ctxs[name]
            if ctx["active"] and not ctx["done"] and ctx["wake"] <= e.now:
                ready.append(name)

        if ready:
            pick = ready[0]
            rr = (order.index(pick) + 1) % len(order)
            ctx = e.task_ctxs[pick]
            e.cur_task = pick
            e._restore_regs(ctx["regs"])
            pc_start = ctx["regs"][15] | 1
            pending_clock.clear()
            try:
                e.u.emu_start(pc_start, (0x10117306 if hasattr(e,"off_start") else 0x101172c2) if pick=="photo" else STOP, count=20_000_000)
            except Exception:
                print(
                    f"CRASH task={pick} now={e.now} step={step} gen={e.current_gen_queued} "
                    f"PC={e.u.reg_read(PC):#x} LR={e.u.reg_read(LR):#x} SP={e.u.reg_read(SP):#x} "
                    f"R0..3={[hex(e.u.reg_read(r)) for r in (R0, R1, R2, R3)]} "
                    f"R4..7={[hex(e.u.reg_read(r)) for r in (R4, R5, R6, R7)]}"
                )
                raise
            pc_end = e.u.reg_read(PC)
            if pick=="photo" and (pc_end & ~1)==0x101172c2 and not hasattr(e,"off_start"):
                assert e.u.reg_read(SP)==PHOTO_STACK and e.u.reg_read(R4)==PHOTO_REQUEST and e.u.reg_read(R5)==0
                e.off_start=e.now
                ctx["regs"]=_make_task_ctx(0x101172f4,PHOTO_STACK,state,0,base_cpsr,active=True)["regs"]
                ctx["regs"][5]=0x12345678
            elif pick=="photo" and (pc_end & ~1)==0x10117306:
                e.off_exit=e.now
                if getattr(e,"model_oem",False) and not getattr(e,"skip_oem",False):
                    assert e.pool8_remain==e.pool9_remain and e.pool8_remain in (2,3) and e.p16_remain>=8
                    if getattr(e,"fault_case","")=="new_photo":e.hw_events.append((e.now+700*CPU_MS,"other_photo",0))
                    writer_ms=1900 if getattr(e,"fault_case","")=="writer_late" else 500
                    if getattr(e,"fault_case","")=="zero8":writer_ms=585.282
                    for dt,evt in [(233.603 if getattr(e,"fault_case","")=="zero8" else 210,"oem_m"),(300,"evf_tick"),(writer_ms,"oem_writer")]:
                        if getattr(e,"drop",None)!=evt:
                            e.hw_events.append((e.now+round(dt*CPU_MS),evt,0))
                assert [e.u.reg_read(reg) for reg in (R0,R1,R2,R4,SP,LR)]==[0xc2a0cf68,0xc18e4e78,0xf0,0x12345678,PHOTO_STACK,0x1013b1a3]
                ctx["done"]=True
                ctx["active"]=False
            elif (pc_end & ~1) == STOP:
                ctx["done"] = True
                ctx["active"] = False
            e.cur_task = None
        else:
            next_task_t = min(e.task_ctxs[k]["wake"] for k in active_tasks)
            next_ev_t = e.hw_events[0][0] if e.hw_events else next_task_t
            e.now = min(next_task_t, next_ev_t)

    for h in clock_h: e.u.hook_del(h)
    return e



def idle(e):e.put(ADDR_EVF_Q0,0)
def oem(e):
    idle(e)
    e.model_oem=True
def test_c20_60():
    # Run WITHOUT any fake hook_mipu event: build_early_isp_tpl() itself must unblock the pipeline!
    e = run_sustain_scenario(target_frames=60, tpl_ms=None,release_after_gen=59,configure=oem)
    st = e.word(e.state_addr + 12)
    phase = e.word(e.state_addr + 0)
    assert st == 3, f"Expected ST_SAVED (3), got {st} err={hex(e.word(e.state_addr + e.layout['ctl_off'] + 280))}"
    assert phase == 3, f"Expected SAVED phase (3), got {phase}"
    assert e.isp_prep_calls == 1
    assert bytes(e.u.mem_read(0xC2500000, 0x31A0)) == e._orig_meta_snap, "meta_a mutated!"
    assert bytes(e.u.mem_read(0xC2480000, 0xD98)) == e._orig_aux_snap, "aux_a mutated!"
    assert bytes(e.u.mem_read(0xC2400000, 0x3A8)) == e._orig_img_snap, "img_a mutated!"

    assert not e.sensor_exp_calls and not e.tg_period_calls and e.mmio==[(0x200632e0,0x103),(0x200632e4,1)]
    assert e.current_gen_queued==59 and len(e.gen_jpg_bytes)==60
    for i in range(60):
        fn = rf"A:\Z30\J0_{i:04d}.JPG"
        assert fn in e.files, f"Missing {fn}"
        n, head, tail = e.gen_jpg_bytes[i]
        data = e.files[fn]
        assert len(data) == n and data[:len(head)] == head and data[-len(tail):] == tail

    # Verify C3B000.BIN v28 decodes cleanly
    raw_log = e.files[r"A:\Z30\C3B000.BIN"]
    tmp = root / "test_c3b000.bin"
    tmp.write_bytes(raw_log)
    dec = decode_c3b.decode_file(tmp)
    tmp.unlink()
    assert dec["version"] == 28
    assert dec["build"] == hex(0x2612287e)
    assert dec["early_isp_tpl"] is True and dec["hook_mipu_tpl"] is False and dec["early_isp_fallback_rc"] == 0
    proof=dec["burst"]
    assert proof["native"]["ordered"] and len(e.stop_writes)==1
    assert proof["g0_ok"] and proof["cleanup_ok"] and proof["sd_at_stop"]>0
    assert proof["max_phase_error_ticks"]<=480 and sum(r["size"] for r in proof["frames"])==dec["total_jpg_bytes"]
    assert all(r["end"] and r["size"] and r["close"] for r in proof["frames"])
    (root/"sim60.bin").write_bytes(raw_log)
    assert dec["status"] == 3
    sus = dec["sustain"]
    assert sus["sustain_magic"] == 0x53555331
    assert sus["frames_admitted"] == 60
    assert sus["frames_visible"] == 60
    assert sus["frames_mipu"] == 60
    assert sus["frames_retired"] == 60
    assert sus["frames_jpg"] == 60
    assert sus["frames_sd"] == 60
    assert sus["rate_switch_gen"] == 0
    assert sus["tg_target_lines"] == Q20
    assert sus["max_yc_depth"] <= 2
    assert sus["max_raw_depth"] <= 23
    assert dec["fifo"]["held_bytes"] == 0
    assert sus["ctl_error"] == 0

    # Cache integrity: DCIMVAC <= 64 KiB, zero DCCIMVAC, zero JPEG CLEAN
    assert e.inv_calls, "Expected DCIMVAC calls"
    assert all(sz <= 65536 for _, sz in e.inv_calls)
    assert all(n == 0x900 for _, n in e.clean_inv_calls), f"unexpected CLEAN_INVALIDATE: {e.clean_inv_calls}"
    assert len(e.clean_inv_calls) == len(e.mipu_calls)
    p16_start = e.p16_base
    p16_end = p16_start + 68 * OUT_UNIT
    # Only guard() 64/512B sentinels before JPEG_SYNC may clean inside Pool 16; SD WRITE (clean_cache=0) must never CLEAN
    assert all(sz <= 512 for ptr, sz in e.clean_calls if p16_start <= ptr < p16_end)

    # Zero leaks across Pool 0 (Frame A still held by OEM = 156 remain), Pool 8/9, Pool 16, m_clone
    assert e.pool0_remain == 157, f"Pool 0 leak: {e.pool0_remain}"
    assert e.pool3_remain == 4, f"Pool 3 leak: {e.pool3_remain}"
    assert not e.rtos_allocs, f"RTOS heap leak: {e.rtos_allocs}"
    assert e.pool8_remain == 3 and e.pool9_remain == 3
    assert e.p16_remain == 80
    assert len(e.meta_freed) == 1
    assert not any(k in ("resume","stop","cfg") for k,_ in e.evf_calls)
    print(
        f"[PASS] test_c20_60: 60/60 simulated files saved, early_isp_tpl={dec['early_isp_tpl']}, "
        f"switch@gen={sus['rate_switch_gen']}, wraps={sus['fifo_wraps']}, "
        f"max_raw={sus['max_raw_depth']}, max_yc={sus['max_yc_depth']}, max_jpg={sus['max_jpg_depth']}"
    )


def test_early_shutter_release_35f():
    e = run_sustain_scenario(target_frames=60, tpl_ms=None, release_after_gen=35,configure=oem)
    st = e.word(e.state_addr + 12)
    assert st == 3, f"Expected ST_SAVED on early shutter release, got {st}"
    tmp = root / "test_c3b_early.bin"
    tmp.write_bytes(e.files[r"A:\Z30\C3B000.BIN"])
    dec = decode_c3b.decode_file(tmp)
    tmp.unlink()
    assert dec["early_isp_tpl"] is True and dec["hook_mipu_tpl"] is False
    sus = dec["sustain"]
    assert 35 <= sus["frames_sd"] <= 36
    assert sus["frames_admitted"] == sus["frames_sd"]
    assert sus["ctl_error"] == 0 and not e.sensor_exp_calls
    assert e.pool0_remain == 157 and e.pool3_remain == 4 and not e.rtos_allocs
    assert e.pool8_remain == 3 and e.pool9_remain == 3 and e.p16_remain == 80
    print(f"[PASS] test_early_shutter_release_35f: clean drain {sus['frames_sd']} frames, 0 leaks")



def test_refuse():
    for setup,err in [(None,20),(idle,31)]:
        e=run_sustain_scenario(configure=setup,force_early_isp_fail=err==31)
        assert e.word(e.state_addr+12)==err and not e.mipu_calls and not e.jpg_calls
        assert not e.evf_calls and e.pool0_remain==157 and e.pool8_remain==3 and e.pool9_remain==3 and e.p16_remain==80
        print('refused',err)
def test_pool16_split_refusal():
    e = run_sustain_scenario(target_frames=60, tpl_ms=None, split_p16=True,configure=idle)
    st = e.word(e.state_addr + 12)
    assert st == 19, f"Expected ST_POOL_ERR (19), got {st}"
    assert len(e.jpg_calls) == 0
    assert e.pool0_remain == 157 and e.pool8_remain == 3 and e.pool9_remain == 3
    print("[PASS] test_pool16_split_refusal: ST_POOL_ERR (19), 0 JPEG/SD jobs, clean Pool 0/8/9 cleanup")


if __name__ == "__main__":
    test_type5_fixed()
    test_c20_60()
    test_early_shutter_release_35f()
    test_refuse()
    test_pool16_split_refusal()
    print("ALL SUSTAIN TESTS PASSED")
