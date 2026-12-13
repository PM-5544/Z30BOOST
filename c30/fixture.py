"""Isolated ARM context with modeled file and cache services."""
import struct
from z30_extensions import card
from native_runtime import Context, STACK, STOP
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import *
from z30_extensions.features.card import loader as cl
from z30_extensions.features.menu import layout
from z30_extensions.platform.z30_120 import BASE

REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_R4,UC_ARM_REG_R5,
      UC_ARM_REG_R6,UC_ARM_REG_R7,UC_ARM_REG_R8,UC_ARM_REG_R9,UC_ARM_REG_R10,UC_ARM_REG_R11,UC_ARM_REG_R12)
M=0xc1a00000
KEY=0xc1f87a74
AF_MODE=0xc237c7f9
AF_NATIVE,AF_WORK,AF_RESULT=0xc25a0f0c,0xc25a1e6c,0xc25a1e70
AF_ARGS,AF_VALUES,KEY_SRC=M+0x3d000,M+0x3e000,M+0x3f000
PA,PB,CA,CB,RAW0,FILE0=M+0x20000,M+0x20100,M+0x20200,M+0x20300,M+0x22000,M+0x26000
P0=0xc1d8c1a0+0x2f2c
P7=P0+7*0x2f70
P14=P0+14*0x2f70
ACTIVE_PACKET=0xc239e048
IMAGE_CTX, SEQ_CTX, RAW_CTX=M+0x39000,M+0x39100,M+0x39200
P15=P0+15*0x2f70
EXPECTED_TARGET={2:0x1006e48c,3:0x10097286,6:STOP,15:0x101dd502}
LOG_PATH=r"A:\Z30\WL.PATCH"
LOG0=r"A:\Z30\WB000.BIN"
LOG1=r"A:\Z30\WB001.BIN"


class Engine:
    def __init__(self,stock,image,patch=None,base=0):
        self.ctx=Context(stock,image)
        self.u=self.ctx.u
        self.ctx.map(M,0x50000)
        self.ctx.map(KEY,20)
        self.ctx.map(AF_WORK,0x24)
        self.ctx.map(AF_MODE,1)
        self.timing_fixture=False
        self.ctx.map(P0,12);self.ctx.map(P7,12);self.ctx.map(P14,12);self.ctx.map(P15,12)
        self.ctx.map(ACTIVE_PACKET,0x50)
        self.put(KEY,0,0,0,0,0)
        self.u.mem_write(AF_MODE,b"\x01")
        self.put(AF_WORK,0,0)
        self.put(AF_ARGS+0x144,AF_VALUES)
        self.mode=0
        self.fd=3
        self.files={LOG0:bytearray(b"keep old")}
        self.active={}
        self.calls=[]
        self.sync_count=0
        self.dma_tx=None
        self.dma_rx=None
        self.read_permission=None
        self.force_zero=False
        self.force_close=False
        self.force_readback=False
        self.became_busy=False
        self.ui_calls=[]
        if patch:
            self.ctx.map(base,len(patch.tail))
            self.u.mem_write(base,card.relocate(patch.tail,patch.relocs,base-patch.link_base))
            for e in patch.edits:
                assert self.read(e.address,len(e.expected))==e.expected
                self.u.mem_write(e.address,card.relocate(e.replacement,e.relocs,base-patch.link_base))
        for site,func in ((0x1020bb8a,lambda:self.mode),(0x102c89c4,self.open),
                          (0x102c89ee,self.close),(0x102c8a6a,self.write),(0x102c8a3a,self.read_fd),
                          (0x1045f732,self.refresh),(0x10204b0c,self.sync_write),
                          (0x10204b7c,self.sync_read)):
            self.intercept(site,func)

    def put(self,addr,*words): self.u.mem_write(addr,struct.pack(f"<{len(words)}I",*words))
    def read(self,addr,n): return bytes(self.u.mem_read(addr,n))
    def word(self,addr): return struct.unpack("<I",self.read(addr,4))[0]
    def reg(self,r): return self.u.reg_read(REGS[r])
    def intercept(self,site,func):
        def answer(u,pc,size,data):
            u.reg_write(REGS[0],func()&0xffffffff)
            u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
        return self.u.hook_add(UC_HOOK_CODE,answer,begin=site,end=site)

    def refresh(self):
        self.ui_calls.append((self.reg(0),self.reg(1)))
        return 0

    def open(self):
        path=self.read(self.reg(0),20).split(b"\0",1)[0].decode()
        mode=self.reg(1)
        self.calls.append(("open",path,mode))
        if mode==0 and path not in self.files:return 0x80000010
        if mode!=0:
            assert path not in self.files, "existing file must not be overwritten"
            self.files[path]=bytearray()
        fd=self.fd;self.fd+=1;self.active[fd]=[path,0]
        return fd

    def close(self):
        fd=self.reg(0)
        self.calls.append(("close",fd))
        if self.force_close:
            return 1
        del self.active[fd]
        return 0

    def sync_write(self):
        ptr,n=self.reg(0),self.reg(1)
        assert ptr%64==0 and 0<n<=1024
        self.dma_tx=(ptr,n,self.read(ptr,n))  # DMA sees only cleaned memory.
        self.sync_count+=1
        return 0

    def sync_read(self):
        ptr,n=self.reg(0),self.reg(1)
        assert ptr%64==0 and 0<n<=1024
        if self.dma_rx is None:
            assert self.read_permission is None
            self.read_permission=(ptr,n)
        else:
            assert self.dma_rx[:2]==(ptr,n)
            if self.dma_rx[2]:
                self.u.mem_write(ptr,self.dma_rx[2])  # CPU sees DMA data after invalidation.
            self.dma_rx=None
        self.sync_count+=1
        return 0

    def write(self):
        fd,buf,size,out=[self.reg(i) for i in range(4)]
        path,_=self.active[fd]
        self.calls.append(("write",path,size))
        if self.became_busy:
            self.mode=2
        n=0 if self.force_zero else min(623,size)  # intentionally short
        assert self.dma_tx is not None and self.dma_tx[:2]==(buf,size)
        self.files[path].extend(self.dma_tx[2][:n]); self.dma_tx=None
        self.put(out,n)
        return 0

    def read_fd(self):
        fd,buf,size,out=[self.reg(i) for i in range(4)]
        path,off=self.active[fd]
        self.calls.append(("read",path,size))
        blob=bytes(self.files[path][off:off+min(size,127)])
        self.active[fd][1]+=len(blob)
        if blob:
            if self.force_readback: blob=bytes([blob[0]^1])+blob[1:]
        assert self.read_permission==(buf,size) and self.dma_rx is None
        self.read_permission=None; self.dma_rx=(buf,size,blob)
        self.put(out,len(blob))
        return 0

    def run_at(self,site,stop,regs,sp_mod=0,flags=0xa80f0033):
        sp=STACK+0xe0000+sp_mod
        for i,r in enumerate(REGS): self.u.reg_write(r,regs.get(i,0x12220000+i))
        self.u.reg_write(UC_ARM_REG_CPSR,flags)
        self.u.reg_write(UC_ARM_REG_SP,sp)
        self.u.reg_write(UC_ARM_REG_LR,regs.get(13,STOP|1))
        self.put(sp,0x55667788,0x66778899,STOP|1,0xf09ab345)
        if site==0x101884e4: self.put(sp,0xa1,0xa2,0xa3,STOP|1)
        self.u.emu_start(site|1,stop,count=600000)
        assert self.u.reg_read(UC_ARM_REG_PC)==stop,hex(self.u.reg_read(UC_ARM_REG_PC))
        now=self.u.reg_read(UC_ARM_REG_SP)
        local=self.read(now,min(0x100,sp-now)) if now<sp else b""
        # The submit prologue allocates 0x5c bytes of uninitialized scratch;
        # stock zeroes it at 0x10152cb2 before reading it. Compare saved registers.
        if site==0x10152ca2: local=local[-20:]
        regs2=[self.u.reg_read(r) for r in (*REGS,UC_ARM_REG_LR)]
        return (regs2,now,self.u.reg_read(UC_ARM_REG_CPSR)&0xf80f003f,local)
