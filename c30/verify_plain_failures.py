"""Run compiled v10 menu failure paths. RTOS, FDs and memory leases are modeled."""
import json,struct
from pathlib import Path
import verify as v
R=Path(__file__).resolve().parent
V=R/'v10'
C=V/'candidate-5f-uncompressed'
SOURCE=r'A:\DCIM\100NZ_30\DSC_4584.NEF'
LOG=r'A:\Z30\C3T000.BIN'
class IO(v.fixture.Engine):
    def open(self):
        name=self.read(self.reg(0),32).split(b'\0',1)[0].decode()
        if self.reg(1):
            assert name not in self.files and name!=SOURCE
            self.files[name]=bytearray()
        if name not in self.files:return 0x80000010
        self.fd+=1;self.active[self.fd]=[name,0];return self.fd
    def sync_read(self):return 0
    def sync_write(self):return 0
    def write(self):
        fd,b,n,out=[self.reg(i) for i in range(4)];p,off=self.active[fd]
        if self.mode10=='zero_log' and p==LOG:n=0
        if self.mode10=='zero_header' and p.endswith('.NEF'):n=0
        assert p!=SOURCE
        self.files[p].extend(self.read(b,n));self.put(out,n);return 0
    def read_fd(self):
        fd,b,n,out=[self.reg(i) for i in range(4)];p,off=self.active[fd]
        data=bytes(self.files[p][off:off+n])
        if self.mode10=='corrupt_log' and data and p==LOG:data=bytes([data[0]^1])+data[1:]
        self.u.mem_write(b,data);self.active[fd][1]+=len(data);self.put(out,len(data));return 0
