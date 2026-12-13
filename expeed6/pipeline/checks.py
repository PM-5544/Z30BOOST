"""Model inputs are injected lengths. No claim that each physical exposure retried."""
from body import ROOT,json,Fixture,b,dist,dump,tables
from route import probe
from collections import Counter

def main():
    rows=json.loads((ROOT/'jpeg-body.json').read_text())['rows']
    base=probe([rows[0]['main']])
    target,upper,lower=base['decisions'][0]['inputs'][:3]
    assert (target,upper,lower)==(5167104,6711180,4127628)
    cases={'reference':base,'relocated':probe([5400000],slot=1),
      'format2_control':probe([5400000],old420=True),'vpu_rejected':probe([5400000],vpu_rc=1),
      'bridge_wait_zero':probe([5400000],bridge_wait=0),'policy0':probe([5400000],policy=0),
      'jpeg_timeout':probe([],drop=True),'upper':probe([upper]),'one_over':probe([upper+1,5100000]),
      'lower_under_floor':probe([lower-1]),'fine_index':probe([10400000],quality=0),
      'basic_index':probe([2590000],quality=2),
      'second':probe([rows[0]['main']],second=True),
      'second_retry':probe([upper+1,5100000],second=True),
      'second_timeout':probe([],second=True,drop=True)}
    for i,j in [('reference','second'),('one_over','second_retry')]:
        a,c=cases[i],cases[j]
        assert c['original_selector']==a['original_selector']==0
        assert a['jpeg_command']=='0x42181801' and c['jpeg_command']=='0x42181c01'
        assert c['history']==a['history'] and c['copied']==a['copied'] and c['gateway']==1
        for s,t in zip(a['starts'],c['starts'],strict=True):
            for k in ('Y','C','target','cap','dqt_y','dqt_c'):assert s[k]==t[k]
            for k in ('0x410','0x414','0x418','0x41c','0x430','0x434','0x440','0x458'):
                assert s['regs'][k]==t['regs'][k]
    assert cases['second_timeout']['gateway']==0 and cases['second_timeout']['copied']==0
    for name in ('reference','relocated'):
        x=cases[name];s=x['starts'][0];io=x['bridge'][0]['io']
        assert x['vpu']['0x310']==x['commands'][0]['raw']
        assert x['vpu']['0x400']=='0x80e80' and x['vpu']['0x40c']=='0x15c00010'
        assert io==[x['vpu']['0x488'],x['vpu']['0x498'],s['Y'],s['C']]
        assert x['bridge'][1]['io'][:2]==io[2:]
        assert x['waits']==[['0xc23592dc',32]]*2
        assert [s['regs'][k] for k in ('0x430','0x434','0x440')]==[s['Y'],s['C'],s['target']]
        assert s['regs']['0x0']=='0x31' and s['cap']==6717440==int(s['regs']['0x458'],16)*512
        assert x['vpu_ok']==x['gateway']==1 and x['copied']==x['length']
    assert cases['format2_control']['starts'][0]['regs']['0x0']=='0x32'
    assert not cases['policy0']['bridge'] and cases['policy0']['commands'][0]['pair']==1
    assert cases['vpu_rejected']['vpu_ok']==0 and cases['vpu_rejected']['photo_outer']==base['photo_outer']==0
    assert cases['bridge_wait_zero']['current_mark']==1 and cases['bridge_wait_zero']['after_bridge']==base['after_bridge']
    assert cases['jpeg_timeout']['gateway']==0 and cases['jpeg_timeout']['outer_mark']==1
    assert cases['jpeg_timeout']['copied']==0 and cases['jpeg_timeout']['replies']==['0x42181806','0x42181803']
    assert cases['upper']['attempts']==cases['lower_under_floor']['attempts']==1
    assert cases['one_over']['history']==[(4259,6711181),(6604,5100000)]
    assert cases['one_over']['starts'][0]['target']==cases['one_over']['starts'][1]['target']
    assert cases['one_over']['copied']==5100000
    f=Fixture(b,b)
    def predicted(n,q):
        return f.ctx.call(0x1012ddfc,(target,n,q,4259))
    # Size buckets above the high threshold. These are *reported* trial sizes,
    # possibly beyond output capacity. No backing is written in this experiment.
    lookup={}
    for k in range(32*upper//target,65):
        lo=max(upper+1,(k*target+31)//32)
        hi=((k+1)*target+31)//32-1
        a=predicted(lo,4259)
        assert a==predicted(hi,4259)
        lookup[a]=(lo,hi)
    result=[];previous=None
    for row in rows:
        before=predicted(previous['main'],previous['scale']) if previous else None
        scale=row['scale']
        history=before==scale
        floor=scale==4259
        candidate=lookup.get(scale)
        if history:group='prior_compatible'
        elif floor:group='floor'
        elif candidate:group='retry_candidate'
        else:group='other'
        record=dict(owner=row['owner'],file=row['file'],scale=scale,prior_prediction=before,
                    group=group,main_ms=row['main_ms'],possible_first_report_from_4259=candidate)
        result.append(record)
        previous=row
    groups=Counter(x['group'] for x in result)
    print(groups)
    short=[x['main_ms'] for x in result if x['group']!='retry_candidate']
    long=[x['main_ms'] for x in result if x['group']=='retry_candidate']
    summary=dict(groups=groups,short=dist(short),candidate=dist(long),short_serial_fps=1000*len(short)/sum(short))
    for x in result:
        if x['group']!='retry_candidate':continue
        row=rows[x['owner']-1];lo=x['possible_first_report_from_4259'][0]
        key='synthetic_retry_'+str(x['owner'])
        c=probe([lo,row['main']],slot=x['owner']-1)
        assert c['history']==[(4259,lo),(row['scale'],row['main'])]
        y=c['starts'][1]
        assert y['dqt_y']+y['dqt_c']==tables(f,row['scale'])
        cases[key]=c
    print(summary)
    assert groups['retry_candidate']==8 and groups['other']==0
    assert min(long)>max(short)
    dump('feedback.json',dict(scope='Previous-frame predictor is conditional. Retry inputs are inferred, not measured.',
                             summary=summary,rows=result))
    dump('route.json',dict(scope='Synthetic descriptors and scheduling. Bridge and IRQ results controlled, no pixel processing.',
                           cases=cases))
if __name__=='__main__':main()
