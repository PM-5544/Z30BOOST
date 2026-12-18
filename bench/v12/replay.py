"""Exercise delivered Thumb code and both stock synchronous services in one RAM.
File, scheduler, pool, bulk CPU functions, device pixels and IRQs are fixtures."""
import sys,json,struct,zlib,argparse
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'build/v12'
sys.path.insert(0,str(root.parents[2]/'c30'))
import build_observer as b
import verify as v
from verify_plain_failures import IO
from native_runtime import STACK,STOP
from unicorn.arm_const import UC_ARM_REG_PC as PC,UC_ARM_REG_LR as LR,UC_ARM_REG_SP as SP,UC_ARM_REG_R0 as R0
report=json.loads((root/'build-report.json').read_text())
info=report['features']['burst_observer']
blob=(root/'WL.PATCH').read_bytes()
pkg=b.card.parse(blob)
stock,resident=b.inputs()
symbols={a[2]:int(a[0],16) for l in (root/'symbols.txt').read_text().splitlines() if len(a:=l.split())==3}
z='A:\\Z30\\'

from PIL import Image
import numpy as np,io
from functools import lru_cache
leases=[]
top=0xe55e8000
for blocks in [12,12]+[3]*4+[2]*12+[4]*2:
    length=blocks*0x34c800
    top-=length
    leases.append(dict(a=top,n=length))

@lru_cache(maxsize=18)
def encode(sample,table):
    a=np.frombuffer(samples[sample],'u1').reshape(2,3712,5568)
    im=Image.frombytes('YCbCr',(5568,3712),np.stack([a[0],a[1,:,::2].repeat(2,1),a[1,:,1::2].repeat(2,1)],axis=-1).tobytes())
    buf=io.BytesIO()
    im.save(buf,format='JPEG',subsampling=1,qtables=[list(table[:64]),list(table[64:])])
    return buf.getvalue()
class Card(IO):
    mode10='bench'
def test(fault='ok',mode=0):
    base=0xd0010000
    rel=lambda k:base+int(info[k],16)-pkg.link_base
    e=Card(stock,resident.image,pkg,base)
    state=v.M+info['state_offset'];v.seed_engines(e,e,state)
    u=e.u;w=e.put;rd=e.read;get=e.word;reg=e.reg;rw=u.reg_write;rr=u.reg_read
    e.files={z+f'F6S{i}.BIN':bytearray(s) for i,s in enumerate(samples)}
    if fault=='crc':e.files[z+'F6S0.BIN'][2048]^=1
    if fault=='short':e.files[z+'F6S0.BIN']=bytearray(512)
    if fault=='old':e.files[z+'W6J3.JPG']=bytearray(b'old')
    def copy():
        a,p,n=map(reg,range(3));u.mem_write(a,rd(p,n));return a
    e.intercept(0x10199bdc,copy)
    e.intercept(rel('code')+symbols['check'],lambda:zlib.crc32(rd(reg(0),reg(1))))
    e.intercept(rel('code')+symbols['fill'],lambda:u.mem_write(reg(0),bytes([165])*reg(1)) or 0)
    e.intercept(0x10141c94,lambda:1)
    e.intercept(0x100cc63c,lambda:0 if fault=='low' else 74 if fault=='partial' else 80)
    slots=[]
    dual=not mode and fault not in ('offline','partial')
    order=list(range(18)) if dual else [0,1,4,5,6,7,16,17]
    pool_rows=leases[:2]+[leases[i+2] for i in order]
    def pool():
        assert (reg(0),reg(1),reg(2))==(1,16,pool_rows[len(slots)]["n"])
        i=len(slots)
        h=v.M+0x40000+i*128;addr=pool_rows[i]["a"]
        if fault=='alias' and i==1:addr=slots[0]
        slots.append(addr)
        w(h,1,h+64);w(h+64,addr,pool_rows[i]["n"],h)
        return h
    u.mem_map(0xe55e8000-68*0x34c800,68*0x34c800)
    e.intercept(0x100cc512,pool)
    X=[0x24072000,0x24073000];Q=[0xc1d7f6c8,0xc1d7f840]
    e.ctx.map(X[0],8192)
    w(0xc1885db0,0xc18a2ffc);e.ctx.call(0x10096e7a,(),limit=100000)
    w(0xc1809044,0xc1801cd8);w(0xc1809060,0 if fault=='offline' else 0xc1801ccc)
    ev=[0,0];starts=[];jobs=[];peer=[]
    for addr in (0x101a00fe,0x101a016e,0x1019fddc,0x101a0658,0x1019fa4e,0x1019fab4,0x1019f7e8,0x10199baa,0x1021994a,0x10199cd6):
        e.intercept(addr,lambda:0)
    e.intercept(0x10199bc6,lambda:1)
    e.intercept(0x10199d78,lambda:w(reg(0),11) or 0)
    def new():
        jobs.append(get(reg(0)+44));w(reg(0),10+len(jobs));return 0
    e.intercept(0x10219876,new)
    def queue():
        if reg(0)==state+100:peer.append(len(hits))
        else:assert reg(0)==state+16
        return 0
    e.intercept(0x10199cdc,queue)
    def post():
        ev[Q.index(reg(0))]|=reg(1);return 0
    def clear():
        ev[Q.index(reg(0))]&=~reg(1);return 0
    e.intercept(0x1011b01c,post);e.intercept(0x1011b024,clear)
    def see(a,f):u.hook_add(v.UC_HOOK_CODE,lambda *_:f(),begin=a,end=a)
    def wait():
        k=Q.index(reg(0));bits=ev[k]&reg(1)
        if bits:w(reg(2),bits);rw(R0,1)
        elif fault=='timeout':rw(R0,0)
        else:u.emu_stop();return
        rw(PC,rr(LR))
    see(0x1011b034,wait)
    def dispatch(i):
        assert get(reg(0)+16)==[0x42181801,0x42181c01][i]
        rw(PC,[0x1021934d,0x10125bfd][i])
    hits=[];attempts={}
    def start(i):
        x=X[i];dst=get(x+0x440);k=order[slots.index(dst-4096)-2]
        s=int(k in (1,2,5,6,9,11,12,14,17));y=slots[s]+4096
        cap=3*0x34c800-8192 if k<4 else 6717440 if k<16 else 12582912
        assert i==int(k in (2,3,11,15))
        assert [get(x+j) for j in (0x418,0x41c,0x430,0x434,0x440,0x458)]==[5568,3712,y,y+20668416,dst,cap//512]
        tab=get([0xc1801cdc,0xc1801cd0][i])+[0x20,0x1c][i]
        table=rd(get(tab),64)+rd(get(tab+8),64)
        if k not in attempts:
            assert rd(y,41336832)==samples[s] and rd(dst,4)==bytes([165])*4
            hits.append(k);attempts[k]=[]
        data=encode(s,table)
        count=len(data)
        assert count<=cap, (k,count,cap)
        attempts[k].append(count)
        if len(data)<=cap and fault!='timeout':
            u.mem_write(dst,data)
            if fault=='stale' and k==6:u.mem_write(dst+800,bytes([data[800]^1]))
        if fault=='guard':u.mem_write(dst+cap,b'X')
        if fault=='source' and k==17:u.mem_write(y+123,bytes([samples[s][123]^1]))
        starts.append([i,s,count])
    for i in range(2):
        see([0x102193d2,0x10125c7e][i],lambda i=i:dispatch(i))
        see([0x101a04b6,0x1019fdaa][i],lambda i=i:start(i))
    def run(pc):
        u.emu_start(pc|1,STOP,count=30000000)
        assert rr(PC) in (STOP,0x1011b034),hex(rr(PC))
    def first(a,stack):
        rw(SP,STACK+stack);rw(LR,STOP|1);rw(R0,1);run(a)
    def complete(i,n):
        x=X[i]
        for cause in (1<<27,1<<15,1<<14):
            w(x+0x480,cause,0xc000)
            if i:
                lo,mid,hi,top=struct.pack('<I',n)
                u.mem_write(x+11,bytes((hi,mid,lo,128,top)))
            else:w(x+0x20,n);w(x+0x2c,0x80000000)
            first([0x1019febe,0x1019f812][i],0x90000)
            assert rr(PC)==STOP
    e.ctx.call(rel('action'),(state,mode,0),limit=100000)
    assert len(jobs)==2-mode
    first(jobs[0],0xf0000)
    while rr(PC)!=STOP:
        ctx=u.context_save();i,_,n=starts[-1]
        if peer:
            assert i==0 and peer.pop() in (8,12)
            if fault!='peer':
                first(jobs[1],0xc0000);assert rr(PC)==0x1011b034
                while rr(PC)!=STOP:
                    ctx2=u.context_save();complete(1,starts[-1][2])
                    u.context_restore(ctx2);run(rr(PC))
        complete(i,n)
        u.context_restore(ctx);run(rr(PC))
    status=get(state+12);assert get(state)==3
    e.ctx.call(rel('action'),(state,mode,0),limit=100000)
    assert len(jobs)==2-mode and not e.active
    if fault=='old':assert e.files[z+'W6J3.JPG']==b'old'
    return dict(status=status,hits=hits,attempts=attempts,mode=mode)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('samples',type=Path)
    args=parser.parse_args()
    samples=[(args.samples/f'F6S{i}.BIN').read_bytes() for i in range(2)]
    assert all(len(x)==41336832 for x in samples)
    assert [zlib.crc32(x) for x in samples]==report['input_crc32']
    if b.sha(blob)!=report['sha256']:raise ValueError('Build report and candidate differ')
    results={}
    for f,s,n in [('ok',5,18),('single',5,8),('short',6,0),('crc',13,0),('alias',7,0),('low',7,0),('old',12,0),('timeout',10,1),('guard',11,2),('peer',14,11),('stale',11,8),('offline',16,8),('partial',16,8),('source',13,18)]:
        r=test('ok' if f=='single' else f,int(f=='single'))
        print(f,r,flush=True)
        assert r['status']==s and len(r['hits'])==n
        if f=='ok' and report['input_crc32']==[1005748966,818825793]:
            assert [len(r['attempts'][k]) for k in range(18)]==[2]*4+[1]*12+[2]*2
        results[f]=r
    (root/'tests.json').write_text(json.dumps(results,indent=1))
