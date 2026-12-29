"""Live USB WL.DEV control & EVF/C20 telemetry client for c20_usb54 (opcode 0x9FFB)."""
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, r"D:\FILES\Z30\raw2jpeg-study\c20_v25\wl090\tools")
import ptp_wpd  # noqa: E402

OP_EXT = 0x9FFB
OP_READMEM = 0x9FF1
OP_POKE = 0x9FF8
OP_LOADPAT = 0x9FF9
OP_SHOT = 0x9207

EVF_Q0 = 0xC236BB9C
SW_Q0 = 0xC1809088
HW0 = 0xC1801D00
HW1 = 0xC1801D04
PH = 0xC18A6300
E80 = 0xC18A6380


class Z30:
    def __init__(self):
        self.cam = ptp_wpd.Camera()

    def ext(self, cmd, arg0=0, arg1=0):
        rc, data = self.cam.run(OP_EXT, [cmd, arg0, arg1], read=True)
        if rc != 0x2001 or len(data) != 32:
            raise RuntimeError(f"0x9FFB({cmd},{arg0},{arg1}) -> rc={rc:#x}, len={len(data)}")
        return struct.unpack("<8I", data)

    def r32(self, addr):
        rc, data = self.cam.run(OP_READMEM, [addr, 4], read=True)
        if rc != 0x2001 or len(data) != 4:
            raise RuntimeError(f"r32({addr:#x}) -> rc={rc:#x}")
        return struct.unpack("<I", data)[0]

    def ping(self):
        rc, data = self.cam.run(OP_POKE, [0x10020000, 0xFFFFFFFE], read=True)
        return rc, struct.unpack("<I", data)[0] if len(data) == 4 else None

    def load_patch(self):
        rc, data = self.cam.run(OP_LOADPAT, [], read=True)
        if rc != 0x2001 or len(data) != 20:
            raise RuntimeError(f"load_patch -> rc={rc:#x}, len={len(data)}")
        return struct.unpack("<5I", data)

    def snap(self, label=""):
        s5 = self.ext(5)
        s8 = self.ext(8)
        s9 = self.ext(9)
        s11 = self.ext(11)
        s12 = self.ext(12)
        eq = self.r32(EVF_Q0)
        sq = self.r32(SW_Q0)
        hw0 = self.r32(HW0)
        hw1 = self.r32(HW1)
        ph = self.r32(PH)
        e80 = self.r32(E80)
        info = s8[6]
        r6_64 = s8[7] & 0xFFFF
        r6_270 = s8[7] >> 16
        return dict(
            label=label,
            t=time.monotonic(),
            s=hex(s5[0]),
            slot=hex(s5[1]),
            status=s5[2],
            err_detail=hex(s5[3]),
            phase=s5[4],
            wake=s5[5],
            evf_valid=s5[6],
            hook_d=s5[7],
            cb_cnt=s8[0],
            cb_frame=s8[1],
            cb_80x=s8[2],
            cb_r0=hex(s8[3]),
            cb_r1=hex(s8[4]),
            de2a_cnt=s8[5],
            de2a_r6_d=info & 0xFF,
            de2a_r5_64=(info >> 8) & 0xFF,
            de2a_r5_74=(info >> 16) & 0xFF,
            de2a_r6_ok=(info >> 24) & 1,
            de2a_r6_64=r6_64,
            de2a_r6_270=r6_270,
            returned=s9[0],
            oem_m_done=s9[1],
            writer_seen=s9[2],
            new_photo=s9[3],
            off_done=s9[4],
            early_evf=s9[5],
            recfg_ret=hex(s9[6]),
            ticks7=hex(s9[7]),
            ctl=f"a={s11[0]}/m={s11[1]}/j={s11[2]}/w={s11[3]}",
            quar=s11[4],
            g0_ok=s11[5],
            res_ret=s11[6],
            batch=s11[7],
            evf_cfg_cnt=s12[0],
            wait_rc=s12[4],
            resume_ret=s12[7],
            eq=eq,
            sq=sq,
            hw0=hw0,
            hw1=hw1,
            ph=hex(ph),
            e80=hex(e80),
        )

    def fmt(self, d):
        return (
            f"[{d['label']}] st={d['status']} err={d['err_detail']} ph={d['phase']} w={d['wake']} "
            f"ctl={d['ctl']} ret={d['returned']} m={d['oem_m_done']} ws={d['writer_seen']} np={d['new_photo']} "
            f"off={d['off_done']} eq={d['eq']} sq={d['sq']} hw0={d['hw0']} hw1={d['hw1']} "
            f"cb={d['cb_cnt']}(f={d['cb_frame']},80x={d['cb_80x']},r0={d['cb_r0']},r1={d['cb_r1']}) "
            f"de2a={d['de2a_cnt']}(r6d={d['de2a_r6_d']},r5_64={d['de2a_r5_64']},r5_74={d['de2a_r5_74']},r6_64={d['de2a_r6_64']},r6_270={d['de2a_r6_270']}) "
            f"hd={d['hook_d']} ev={d['evf_valid']} cfg={d['evf_cfg_cnt']} recfg={d['recfg_ret']} oem_ph={d['ph']} e80={d['e80']}"
        )

    def shot(self, flags=0, hold_ms=0, max_frames=0, test_flags=0):
        print(f"--- SHOT test_flags={test_flags:#x} hold_ms={hold_ms} max_frames={max_frames} ---")
        print("before:", self.fmt(self.snap("pre")))
        r7 = self.ext(7, test_flags)
        if hold_ms or max_frames:
            self.ext(2, 1 if hold_ms > 0 else 0, max_frames)
        else:
            self.ext(2, 0, 1)
        arm = self.ext(0)
        print(f"arm: {arm}")
        t0 = time.monotonic()
        rc, _ = self.cam.run(OP_SHOT, [0xFFFFFFFF, 0], read=False)
        print(f"0x9207 rc={rc:#x} dt={(time.monotonic()-t0)*1000:.1f}ms")
        if hold_ms > 0:
            time.sleep(hold_ms / 1000.0)
            self.ext(2, 0, max_frames)
        for i in range(40):
            time.sleep(0.15)
            d = self.snap(f"+{int((time.monotonic()-t0)*1000)}ms")
            print(" ", self.fmt(d))
            if d["wake"] == 0 and d["phase"] in (0, 2, 3) and i >= 2:
                break
        self.ext(3)


if __name__ == "__main__":
    z = Z30()
    cmd = sys.argv[1] if len(sys.argv) > 1 else "status"
    if cmd == "ping":
        print(z.ping())
    elif cmd == "load":
        res = z.load_patch()
        print("LoadPatch:", [hex(x) for x in res])
    elif cmd == "status":
        print(z.fmt(z.snap("now")))
    elif cmd == "shot":
        tf = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0
        hold = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0
        mf = int(sys.argv[4], 0) if len(sys.argv) > 4 else 1
        z.shot(test_flags=tf, hold_ms=hold, max_frames=mf)
    elif cmd == "reset":
        print("reset:", z.ext(4, int(sys.argv[2], 0) if len(sys.argv) > 2 else 0))
    elif cmd == "probe":
        arg = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0
        print("probe:", z.ext(6, arg))
        time.sleep(0.3)
        print(z.fmt(z.snap("post-probe")))
    elif cmd == "watch":
        arg = int(sys.argv[2], 0) if len(sys.argv) > 2 else 1
        print("watch:", z.ext(10, arg))
    else:
        print("unknown:", cmd)
