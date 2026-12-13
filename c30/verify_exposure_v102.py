"""Paired C1.20 shutter regression. The SPI endpoint is intercepted in Unicorn."""
import json,math
from exposure_replay import camera,run,Q,V,fields
from pathlib import Path
def main():
    stock,old,new=[camera(x) for x in (None,'v10.1','v10.2')]
    sweep=[]
    for d in (30,40,50,60,80,100,125,160,200,250,320,400,500,640,800,1000,1250,1600,2000,2500,3200,4000):
        tv=64*round(math.log2(d)*3)
        a=run(stock,tv)
        assert a['calls']==['0x1013efc8'] and a['shutter']==1980
        for seed in (0,617,1980,2360):
            off=run(new,tv,seed,False)
            assert not off.pop('events') and off==a
            old_r=run(old,tv,seed);r=run(new,tv,seed)
            assert old_r['calls']==['0x1013f198'] and old_r['shutter']==seed and old_r['fine']==4096
            assert r['calls']==a['calls'] and r['fine']==a['fine']
            assert r['lines']==4898 and r['tg_lines']==[4898,4898]
            assert r['native_delta_lines']==a['native_delta_lines'] and r['derived_ns']==a['derived_ns']
            assert len(r['events'])==2 and r['events'][0][0:2]==[228,0] and r['events'][1][0]==229
            assert r['events'][1][7]==1 and r['events'][1][1]==r['events'][1][2]==r['shutter']
            assert r['packets'][0]==a['packets'][0] and r['packets'][1][:6]=='810007'
            if seed==0:baseline=r
            else:assert r==baseline
        sweep.append(dict(nominal_denominator=d,tv=tv,standard=a,fixed=r))
    # 29/3 and 1856/192 are the same APEX value, and the OEM normalizes both.
    alt=run(new,29,0,override=lambda e:e.put(Q+0x10,3,29))
    assert alt['shutter']==2360 and alt['native_delta_lines']==178 and alt['fine']==4140
    def other(e):e.put(Q+0x74,1)
    negatives=[]
    for label,tv,flag,override in [('too_long',768,0,None),('alternate',1856,0,other),('fixed_mode',1856,1,None)]:
        a=run(stock,tv,0,True,flag,override)
        b=run(new,tv,0,True,flag,override)
        events=b.pop('events')
        assert events[0][1] and b==a,(label,b,a)
        negatives.append(dict(case=label,rejection=events[0][1],matches_unmodified=True))
    old_cases=[dict(seed=k,**run(old,1856,k)) for k in [0,617,1980]]
    result=dict(passed=True,scope='Unicorn: native 10114dc8 to gain entry, then native command-5 and selector-3 with modeled resources and stubbed SPI. No optical claim.',
        table='WB015-audit.json type 5, sub 0, 490 clocks, 3964 baseline, overhead field 406',
        old_1_800=old_cases,equivalent_rational_tv=alt,controls=negatives,denominators=len(sweep),seeds=[0,617,1980,2360],sweep=sweep)
    (V/'exposure-sweep.json').write_text(json.dumps(result,indent=2))
    print(len(sweep),'shutter settings x 4 seeds, on/off plus 3 negative controls')
    print(sweep[14])
if __name__=='__main__':main()
