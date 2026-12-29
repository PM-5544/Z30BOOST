"""Compare installed hooks to the matching C1.20 instructions; run ordinary and secondary entries."""
from pathlib import Path
import json,struct
import test_sustain as t
from investigation import edges

def check():
    # The deployed AB46 pointer is data at an OEM branch destination.
    old=edges.package('c20_ab46')
    c,h=edges.candidates(old.edits)
    assert any(row[:3]==('0x1009df10','0x1009df24','0x1009df20') for row in h)
    try:edges.audit_package(old)
    except ValueError as e:assert '1009df24' in str(e)
    else:raise AssertionError('legacy candidate should have failed its build')
    safety=edges.audit_package(t.pkg)
    change={ed.address:ed for ed in t.pkg.edits}
    rows=[]
    gate=0x1009df0c
    state=t.v.M+t.info['state_offset']
    g0=state+t.b.TWOF_OFF
    regs=t.REGS_ORDER
    ctrl=0xc24b4000
    desc=0xc24a0000
    plane=desc+0x200
    for is_new in (False,True):
        e=t.make_env(real_wait=True);u=e.u
        raw=edges.eg.b;fw=edges.eg.BASE
        assert u.mem_read(gate,30)==raw[gate-fw:gate-fw+30]
        if not is_new:
            for pc in (0x100efa74,0x100efb4c,0x1055d112,0x103bc43e,0x1009a4aa,0x100aa62c,0x1009a4c6):
                u.mem_write(pc,change[pc].expected)
        e.put(ctrl+0x64,1);e.put(ctrl+0x270,1)
        e.put(desc,0xa03);e.put(desc+0x14,plane)
        e.put(plane+0x88,720,480);e.put(plane+0xb0,0xecca7000)
        e.put(0xc181f6fc,2);e.put(0xc18292ac,0)
        e.put(0xc181b278,1);e.put(0xc237c7b4,1);e.put(0xc18200c0,0xd0959600)
        e.put(0xc2016904,0);e.put(0xc20168f8,0)
        e.put(0xc18a6380,0);e.put(0xc18a637c,0)
        # Establish a known result without relying on external graphics or the RTOS.
        gate_ret=[0]
        e.stub(0x10236c96,lambda:gate_ret[0])
        e.stub(0x10477c9c,lambda:0x121)
        # Remove the external EVF API stub: execute the installed first
        # twelve bytes of the original function for the entry comparison.
        u.hook_del(e._stub_hooks.pop(0x100aa62c))
        subset=[]
        def go(start,end,r0,label,call_site=False):
            for i,k in enumerate(regs[:13]):u.reg_write(k,0xa035000+i)
            for k,v in [(t.SP,t.TEST_STACK),(t.R0,r0),(t.LR,0x100f0409),(t.R6,ctrl)]:u.reg_write(k,v)
            u.reg_write(t.CPSR,(u.reg_read(t.CPSR)&0x0fffffff)|0x60000000)
            e.put(t.TEST_STACK+0x5c,t.STOP|1)
            if start==0x103bc43e:u.reg_write(t.LR,t.STOP|1)
            u.emu_start(start|1,end,count=100000)
            actual=u.reg_read(t.PC)
            assert actual==end,(label,hex(actual),hex(end))
            result=[u.reg_read(k) for k in regs]
            # Only volatile IP/LR can differ after the wrapper's simulated BL.
            if call_site:result[12]=result[14]=0
            sp=u.reg_read(t.SP)
            subset.append([label,hex(start),hex(end),result,u.mem_read(sp,max(0,t.TEST_STACK-sp)).hex()])
        for active in (0,1):
            ptr=e.base+int(t.info['active_slot'],16)-t.pkg.link_base
            e.put(ptr,state if active else 0);e.put(state,active)
            e.put(g0+152,active);e.put(g0,active)
            for ret in (0,1):
                gate_ret[0]=ret
                e.put(ctrl+0x270,ret)
                for gate2 in (0,1):
                    e.put(ctrl+0x64,gate2)
                    for start in (0x1009df0c,0x1009df20):
                        go(start,0x1009df2a if ret and gate2 else 0x1009df62,1,
                           f"evf_{active}_{ret}_{gate2}_{start:x}")
            for reply in (0,1):
                seen=[]
                def wait():
                    seen.append([e.reg(i) for i in range(4)])
                    return reply
                e.stub(0x10199eca,wait)
                go(0x1009a4aa,0x1009a4b6,13,f'wait_{active}_{reply}',True)
                assert seen==[[0xc2345a08,32,0,0xa035008]],(is_new,active,seen)
                go(0x100aa62c,0x100aa638,reply,f'begin_{active}_{reply}')
                go(0x1009a4c6,0x1009a4d0,reply,f'end_{active}_{reply}')
            for bit in (0,0x80,0x800):
                go(0x100efa74,0x100efa7c,bit,f'sensor_{active}_{bit}')
                go(0x100efb4c,0x100efb54 if bit else 0x100efbb0,bit,f'backend_{active}_{bit}')
            go(0x1055d112,0x1058217e,desc,f'gpu_{active}')
            go(0x103bc43e,t.STOP,desc,f'icon_{active}',True)
        rows.append(subset)
    for a,b in zip(*rows):
        assert a==b,(a,b)
    return dict(legacy_rejected=True,checked=safety,comparisons=len(rows[0]),cases=[row[:3] for row in rows[0]])
if __name__=='__main__':
    r=check()
    Path('evidence/hook_paths.json').write_text(json.dumps(r,indent=2))
    print('matched',r['comparisons'],'original branches; old AB46 rejected')
