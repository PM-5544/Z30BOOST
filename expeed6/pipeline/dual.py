"""Two stock JPEG services, one Unicorn RAM, alternating ARM stacks. No device I/O."""
from body import Fixture,b,BASE,RAM,ROOT,struct,json,dump
from body import word
from native_runtime import STOP
from unicorn.arm_const import UC_ARM_REG_PC as PC, UC_ARM_REG_SP as SP, UC_ARM_REG_R0 as R0, UC_ARM_REG_LR as LR
from collections import defaultdict

def registration():
    f=Fixture(b,b);devices=[];irqs=[]
    f.stub(0x10199b08,lambda:0)
    f.stub(0x101d82de,lambda:devices.append((hex(f.reg(0)),hex(f.reg(1)))) or 0)
    def record():
        irq=f.reg(0);addr=0x105b2b16+(irq-32)*32-BASE
        irqs.append((irq,b[addr:addr+32].split(b'\0')[0].decode(),hex(f.reg(1)&~1)))
        return 0
    f.stub(0x1019dfd6,record)
    for entry in (0x1011b69c,0x1019e7ae,0x101a00c8,0x1019fa16,0x1011ebc2):
        f.ctx.call(entry)
    assert [i[0] for i in irqs]==[99,100,102,105,106,121]
    return dict(devices=devices,irqs=irqs)
G=[0xc1809040,0xc180905c]
D=[0xc1801cd8,0xc1801ccc]
Q=[0xc1d7f6c8,0xc1d7f840]
HW=[0x24072000,0x24073000]
def replay(order,stale=False):
    f=Fixture(b,b);c=f.u; rr=c.reg_read;rw=c.reg_write
    def U(a):return word(f,a)
    rows=json.loads((ROOT/'jpeg-body.json').read_text())['rows'][:2]
    f.ctx.map(HW[0],8192)
    f.word(0xc1885db0,0xc18a2ffc);f.ctx.call(0x10096e7a)
    for i in range(2):
        f.word(G[i]+4,D[i])
        assert U(G[i]+8)==0xc18a2ffc
    log=[];ev=defaultdict(int);pending={};active=0
    def obj(i):return RAM+i*0x10000
    def job(i):return obj(i)+0x1000
    def record(k,*args):log.append([k,active,*args])
    def dispatch(i):
        assert active==i
        h=f.reg(0)
        assert U(h+16)==[0x42181801,0x42181c01][i] and U(h+20)==job(i)
        record('dispatch',hex(U(h+16)),hex(U(h+20)))
        rw(PC,[0x1021934d,0x10125bfd][i])
    def post():
        k=f.reg(0);mask=f.reg(1)
        assert k in Q
        ev[k]|=mask;record('post',Q.index(k),mask)
        return 0
    def clear():
        ev[f.reg(0)]&=~f.reg(1);return 0
    def wait():
        k=f.reg(0);mask=f.reg(1)
        assert k==Q[active]
        if not ev[k]&mask:
            assert active not in pending
            record('wait',hex(k),mask)
            pending[active]=c.context_save()
            c.emu_stop();return
        f.word(f.reg(2),ev[k]&mask)
        rw(R0,1);rw(PC,rr(LR))
    def lock():
        record('lock',hex(f.reg(0)));return 1
    for k in (0x101a00fe,0x101a016e,0x1019fddc,0x101a0658,0x1019fa4e,0x1019fab4,0x1019f7e8,0x10199baa):
        f.stub(k,lambda:0)
    f.stub(0x10199bc6,lock)
    f.stub(0x10211f4c,lambda:job(active))
    f.stub(0x10211f5e,lambda:record('free',hex(f.reg(0))) or 0)
    f.see(0x102193d2,lambda:dispatch(0));f.see(0x10125c7e,lambda:dispatch(1))
    f.stub(0x1011b01c,post);f.stub(0x1011b024,clear);f.see(0x1011b034,wait)
    def start(i):
        assert active==i
        x=HW[i]
        assert U(x+0x418)==5568 and U(x+0x41c)==3712 and U(x+0x458)==13120
        assert (U(x+0x430),U(x+0x434),U(x+0x440))==tuple(int(rows[i][k],16) for k in ('pool9','chroma','dest'))
        record('start',hex(x),hex(U(x+0x430)),hex(U(x+0x434)),hex(U(x+0x440)),hex(U(D[i]+4)))
    f.see(0x101a04b6,lambda:start(0));f.see(0x1019fdaa,lambda:start(1))
    def run(a):
        c.emu_start(a|1,STOP,count=100000)
        assert rr(PC) in (STOP,0x1011b034)
    def first(a,stack,arg):
        rw(SP,stack);rw(LR,STOP|1);rw(R0,arg);run(a)
    for active in (0,1):
        p=obj(active);row=rows[active]
        f.word(p,p+256,p+512,6717440,active)
        c.mem_write(p+30,bytes([1]))  # request index 1 (Normal)
        f.word(p+44,p+768)
        c.mem_write(p+256,struct.pack('<BB9HII',1,0,5568,5568,5568,3712,5568,3712,16,8,0,
             int(row['pool9'],16),int(row['chroma'],16)))
        f.word(p+520,int(row['dest'],16))
        first(0x10096ee6,0x600e0000-active*0x10000,p)
        assert active in pending
    assert all(U(G[i]+12)==job(i) for i in (0,1))
    assert U(D[0]+4)!=U(D[1]+4) and not any(ev.values())
    results={}
    for active in order:
        i=active;x=HW[i]
        n=rows[0 if stale and i==1 else i]['main']
        other_before=ev[Q[1-i]]
        for cause in (1<<27,1<<15,1<<14):
            f.word(x+0x480,cause,0xc000)
            if i:
                lo,mid,hi,top=struct.pack('<I',n)
                c.mem_write(x+11,bytes((hi,mid,lo,128,top)))
            else:
                f.word(x+0x20,n);f.word(x+0x2c,0x80000000)
            first([0x1019febe,0x1019f812][i],0x600a0000,0)
            assert ev[Q[i]]==int(cause==1<<14) and ev[Q[1-i]]==other_before,(i,cause,dict(ev),log)
        if len(pending)==2:
            assert U(job(1-i)+0x48)==0 and U(obj(1-i)+524)==0
        c.context_restore(pending.pop(i));run(rr(PC))
        assert rr(PC)==STOP
        p=obj(i)
        result=[U(p+768+k) for k in (0,4,8,12)]
        assert result==[1,4259,n,1] and U(p+524)==n and rr(R0)==1,(result,rr(R0))
        results[i]=dict(returned=result,expected=rows[i]['main'],matches=n==rows[i]['main'])
    assert not pending and all(ev[q]==1 for q in Q)
    record('retained_flags_after_both',*[ev[q] for q in Q])
    return dict(order=order,inject_prior_length_on_lane1=stale,log=log,results=results)
if __name__=='__main__':
    reg=registration()
    print(reg)
    cases=[replay([1,0]),replay([0,1]),replay([1,0],True)]
    assert not cases[2]['results'][1]['matches']
    print([c['results'] for c in cases])
    dump('dual.json',dict(scope='Two CPU contexts in one RAM, inline dispatch and synthetic IRQ. Clock/power and locks stubbed, no hardware or concurrent throughput measured.',
                          registration=reg,cases=cases))
