"""RAW transfer ownership, descriptor geometry and pre-lock interleaving probes."""
from body import Fixture,b,struct,RAM,dump
from body import word
from native_runtime import STOP
from unicorn.arm_const import UC_ARM_REG_PC as PC, UC_ARM_REG_LR as LR, UC_ARM_REG_R0 as R0, UC_ARM_REG_R1 as R1, UC_ARM_REG_SP as SP
from unicorn import UC_HOOK_MEM_WRITE
S,T,S2,T2,I,M=[RAM+i*0x1000 for i in range(6)]
D=0xc2344f88
G=0xc18090d4
HW=0x20204000
DR=0xc1801d20
SRC,DST=0xbb429e00,0xb1eb4a00
W,H=5600,3728
N=8400*H
def test(name,fmt=2,outfmt=2,source=SRC,target=DST,tw=W,th=H,ts=None,offsets=(0,0),
         lock=True,caller=False,interleave=False,cache=0,missing=False):
    f=Fixture(b,b);c=f.u;rw=c.reg_write;rr=c.reg_read
    def get(a):return word(f,a)
    f.ctx.map(HW,4096);f.ctx.map(0xc2344f00,0x200);f.ctx.map(0xc2a1be00,0x100)
    f.ctx.call(0x10218350,limit=1000)
    for base in (source,target):
        for addr in (base,base+N-1):
            ent=f.ctx.call(0x102185d4,(addr,))
            assert (get(ent),get(ent+4),get(ent+12))==(0x8a600000,0,0xbf300000)
    if cache:f.word(ent+4,cache) # contrary region-policy fixture only
    f.word(G+4,DR);f.word(DR+4,0x101f440f)
    f.word(S,1);f.word(T+4,T+0x400);f.word(T+0x400,target,11200*H)
    f.word(I+0x3a4,M);f.word(I+0x1ec,S);f.word(M+0x228,1);f.word(M+0x22c,1)
    def setdesc(o,t,addr,width=W,height=H,stride=None,xy=(0,0)):
        stride=stride or {2:8400,3:11200,4:9808}.get(t,8400)
        c.mem_write(o+36,struct.pack('<Bx7HI',t,stride,width,height,width,height,*xy,addr))
    setdesc(S,fmt,source,xy=offsets);setdesc(T,outfmt,target,tw,th,ts)
    setdesc(S2,2,0xb9645a00);setdesc(T2,2,0xb5a7d200)
    a=dict(name=name,source=hex(source),target=hex(target),fmt=fmt,outfmt=outfmt,xy=offsets,
           target_geometry=[tw,th],original_caller=caller,region_attr=cache,actions=[],mmio={},waits=[])
    events=a['actions']
    def write(c,t,addr,n,v,d):
        a['mmio'][hex(addr-HW)]=hex(v)
    c.hook_add(UC_HOOK_MEM_WRITE,write,begin=HW,end=HW+4095)
    f.see(0x10204b7c,lambda:events.append(['cache_range',hex(f.reg(0)),f.reg(1)]))
    f.stub(0x10035ad0,lambda:events.append(['cache_service',f.reg(0),f.reg(1)]) or 0)
    f.stub(0x100cc512,lambda:events.append(['alloc',f.reg(1),f.reg(2)]) or T)
    f.stub(0x10141d7a,lambda:events.append(['return_source',hex(f.reg(0))]) or 0)
    f.see(0x101eee90,lambda:a.update(inner_rc=f.reg(0)))
    f.see(0x101eeeac,lambda:c.emu_stop())
    def state():
        return [hex(get(D+0x20)),hex(get(D+0x28))]
    second=False
    f.stub(0x10199bc6,lambda:events.append(['lock',hex(f.reg(0)),state()]) or int(lock and not second))
    def submit():
        header=f.reg(0)
        events.append(['dispatch',hex(get(header+16)),hex(get(header+20)),state()])
        rw(PC,0x101f4315)
    f.see(0x101f44ee,submit)
    f.see(0x101f454e,lambda:events.append(['callback',hex(f.reg(0))]))
    for fn in (0x1011ec8a,0x1011ece6,0x10199baa,0x1011b04c):f.stub(fn,lambda:0)
    pending=0
    def post():
        nonlocal pending
        pending|=f.reg(1);return 0
    def clear():
        nonlocal pending
        pending&=~f.reg(1);return 0
    f.stub(0x1011b01c,post);f.stub(0x1011b024,clear)
    paused=False
    def wait():
        nonlocal paused
        mask=f.reg(1)
        if not pending&mask:
            paused=True;c.emu_stop();return
        f.word(f.reg(2),pending&mask);a['waits'].append([mask,pending&mask])
        rw(R0,1);rw(PC,rr(LR))
    f.see(0x1011b034,wait)
    def call(start,stop=STOP):
        c.emu_start(start|1,stop,count=50000)
        assert paused or rr(PC) in (stop,0x101eeeac),hex(rr(PC))
    rw(SP,0x600f0000);rw(LR,STOP|1);rw(R0,I if caller else S+36);rw(R1,T+36)
    if interleave:
        # A holds the service lock, B is allowed to run only to its own lock refusal.
        call(0x101ecb6e,0x101f450e);saved=c.context_save()
        second=True;rw(SP,0x600c0000);rw(LR,STOP|1);rw(R0,S2+36);rw(R1,T2+36)
        call(0x101ecb6e);a['competitor_rc']=rr(R0)
        second=False;c.context_restore(saved)
        call(rr(PC))
    else:call(0x101eee26 if caller else 0x101ecb6e)
    if paused and not missing:
        saved=c.context_save();paused=False
        f.word(HW+0x2c,0x100);f.word(HW+0x194,0x101,0x202,0x303)
        rw(SP,0x60090000);rw(LR,STOP|1)
        call(0x1011eb58);c.context_restore(saved)
        call(rr(PC))
    a.update(blocked_at_wait=paused,transfer_rc=a.get('inner_rc') if caller else (None if paused else rr(R0)),
             image_raw=hex(get(I+0x1ec)),result_words=[get(D+k) for k in (56,60,64)])
    return a
def main():
    rows=[test('same'),test('noncache_path',cache=1),test('missing',missing=True),
          test('lock_denied',lock=False),test('interleaved',interleave=True),
          test('caller',caller=True,outfmt=3),test('caller_lock_failed',caller=True,lock=False,outfmt=3),
          test('different_target',tw=2800,th=1864,ts=4208),test('offset',offsets=(16,8)),
          test('alias',target=SRC),test('bad_format',outfmt=9),test('14_to_12',fmt=4),
          test('12_to_14',outfmt=4),test('padded',ts=8448)]
    for x in rows:print(x['name'],x['transfer_rc'],x['image_raw'],[x['mmio'].get(hex(i)) for i in (0x40,0x400,0x420,0x424,8)])
    d={r['name']:r for r in rows}
    x=d['same']
    assert x['actions'][:4]==[['cache_range',hex(SRC),N],['cache_service',3,2],
                              ['cache_range',hex(DST),N],['cache_service',3,2]]
    assert x['actions'][5:]==[['dispatch','0x42182c44',hex(D),[hex(SRC),hex(DST)]],['callback','0x42182c04']]
    assert x['transfer_rc']==0 and x['result_words']==[0x101,0x202,0x303]
    assert not any(e[0]=='cache_service' for e in d['noncache_path']['actions'])
    assert d['missing']['blocked_at_wait'] and not d['missing']['transfer_rc']
    assert d['lock_denied']['transfer_rc']==3 and not d['lock_denied']['mmio']
    race=d['interleaved']
    assert race['competitor_rc']==3 and race['transfer_rc']==0
    assert [race['mmio'][k] for k in ('0x400','0x420')]==['0xb9645a00','0xb5a7d200']
    bad=d['caller_lock_failed']
    assert not bad['mmio'] and bad['inner_rc']==3 and bad['image_raw']==hex(T)
    assert bad['actions'][-1]==['return_source',hex(S)]
    assert d['caller']['mmio']['0x424']==hex(11200)
    assert d['different_target']['mmio']==dict(x['mmio'],**{'0x424':hex(4208)})
    assert d['offset']['mmio']==x['mmio']
    assert d['alias']['mmio']['0x400']==d['alias']['mmio']['0x420']
    assert d['bad_format']['mmio']['0x40']=='0x2'
    assert d['14_to_12']['mmio']['0x40']=='0x11' and d['12_to_14']['mmio']['0x40']=='0xa'
    assert d['padded']['mmio']['0x424']==hex(8448)
    dump('transfer.json',rows)
if __name__=='__main__':main()
