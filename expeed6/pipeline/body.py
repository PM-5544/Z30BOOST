"""Minimal Unicorn adapters for replaying the two measured cohorts offline."""
from pathlib import Path
import os,sys,struct,json,statistics as st
ROOT=Path(__file__).resolve().parents[2]/'data'
wl=Path(os.environ['Z30_WL']).resolve()
sys.path[:0]=list(map(str,(ROOT.parent/'expeed6',wl/'src',wl/'tools')))
from eg import b,BASE
from native_runtime import Context,RAM
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_PC,UC_ARM_REG_LR

def word(f,a):
    return struct.unpack("<I",f.u.mem_read(a,4))[0]

def dump(name,report):
    out=ROOT.parent/'expeed6'/'out'
    out.mkdir(exist_ok=True)
    (out/name).write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')

class Fixture:
    def __init__(self, stock, image):
        self.ctx = Context(stock, image)
        self.u = self.ctx.u

    def word(self, at, *words):
        self.u.mem_write(at, struct.pack(f"<{len(words)}I", *words))

    def reg(self, i):
        return self.u.reg_read((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)[i])

    def stub(self, pc, call):
        def hook(u, at, size, data):
            value = call()
            if value is not None:
                u.reg_write(UC_ARM_REG_R0, value)
            u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
        self.u.hook_add(UC_HOOK_CODE, hook, begin=pc, end=pc)

    def see(self, pc, call):
        self.u.hook_add(UC_HOOK_CODE, lambda u, at, size, data: call(), begin=pc, end=pc)


def dist(a):
    return {k:round(v,6) for k,v in zip(('min','median','mean','max'),(min(a),st.median(a),st.mean(a),max(a)))}
def tables(f,scale):
    # Both the native ARM quantizer and an independent Q16 interpretation.
    f.word(RAM+0x30,RAM+0x100,RAM+0x140)
    f.ctx.call(0x1012daac,(RAM,scale),limit=10000)
    raw=list(f.u.mem_read(RAM+0x100,128))
    q=[max(1,min(8 if i%64==0 else 255,(v*scale+32768)>>16))
       for i,v in enumerate(b[0x114d6110-BASE:0x114d6190-BASE])]
    assert q==raw
    return q
