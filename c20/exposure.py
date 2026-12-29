import test_sustain as t
import exposure_replay as exp
from pathlib import Path
import json
def case(tv,flag=0):
 e=exp.v.fixture.Engine(t.stock,t.resident.image,t.pkg,exp.BASE)
 st=t.v.M+t.info['state_offset']
 t.v.seed_engines(e,e,st)
 e.u.mem_map(exp.T,0x168000)
 exp.setup(e,exp.T)
 e.data=[];e.calls=[]
 e.intercept(0x1019d868,lambda:e.data.append(e.read(e.reg(0),e.reg(1)).hex()) or 0)
 e.put(exp.BASE+int(t.info['active_slot'],16)-t.pkg.link_base,st)
 e.put(st,1)
 e.put(st+t.b.TWOF_OFF,1,2)
 r=exp.run(e,tv,flag=flag)
 off=t.info['exp_b8_offset']
 r.update(tv=tv,flag=flag,expected=e.word(st+off),packet=e.word(st+off+8),mask=e.word(st+t.b.TWOF_OFF+512))
 print(tv,flag,r['tg_lines'],r['shutter'],r['expected'],r['packet'],r['mask'])
 return r
if __name__=='__main__':
 results=[case(tv) for tv in [1152,1472,1851,1852,1853,1855,1856,1857]]+[case(1856,1)]
 assert all(x['tg_lines']==[7348,7348] and x['expected']==x['packet']==x['shutter'] for x in results[:-1])
 assert not results[-1]['expected'] and results[-1]['tg_lines']!=[7348,7348]
 Path('exposure.json').write_text(json.dumps(results,indent=2))
