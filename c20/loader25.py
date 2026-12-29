"""Execute the stock-compatible WL 2.5 services on a new private QEMU card.
The resident part is the official v0.9.0 code/font pool, not an installer.
No camera or user physical volume is touched."""
import json,sys,struct
from pathlib import Path
root=Path(__file__).resolve().parent
deps=root.parent/'c20_v25'
sys.path.insert(0,str(deps/'wl090'/'src'))
from z30_extensions import card
from z30_extensions.features.card import loader
FOLDER=deps/'guest25'
def prepare():
    stock=Path('D:/project/Z30patch/zmod-recovery-20261117/runs/verified-redraw-v4/recovery/EG209020.BIN').read_bytes()
    r=card.build_resident(stock)
    assert r.identity==0x6926a9df and loader.VERSION_CODE==0x205 and loader.INIT_ABI==2
    FOLDER.mkdir(exist_ok=True)
    pool,=r.report['reclaimed_writes']
    start=int(pool['offset'],16)
    (FOLDER/'font_loader_pool.dat').write_bytes(r.image[start:start+pool['size']])
    font,=[x for x in r.report['edits'] if x['name']=='cjk-font-tables']
    cfg=dict(origin='WL v0.9.0 7178e876',pool_address=0x10020000+start,size=pool['size'],
             font=font,loader=r.report['features']['card_loader'])
    (FOLDER/'resident.json').write_text(json.dumps(cfg,indent=2))
    print(hex(r.identity),hex(cfg['pool_address']),pool['size'])

def boot(q,session,raw,pkg,feature,r,out):
    x=json.loads((FOLDER/'resident.json').read_text())
    remote=session.remote
    pool=(FOLDER/'font_loader_pool.dat').read_bytes()
    assert len(pool)==x['size'] and pkg.resident_id==0x6926a9df
    q.place(remote,x['pool_address'],pool)
    font=x['font']; pos=0x10020000+int(font['offset'],16)
    assert remote.memory(pos,font['size'])==bytes.fromhex(font['expected_hex'])
    q.place(remote,pos,bytes.fromhex(font['replacement_hex']))
    print('loader and CJK mounted',flush=True)
    L=x['loader']
    info=int(L['info'],16)
    cell=int(L['cell'],16)
    fun={k:int(v,16) for k,v in L['functions'].items()}
    v=struct.unpack('<14I',remote.memory(info,56))
    assert v[:2]==(2,56) and v[6:8]==(0x205,pkg.resident_id)
    assert all(remote.memory(e.address,len(e.expected))==e.expected for e in pkg.edits)
    assert q.read_u32(remote,cell)==0
    retry=loader.START if remote.memory(loader.UI_SERVICE_PHASE,1)[0] in (1,2) else loader.RETRY_UNTIL
    q.place(remote,cell,struct.pack('<I',retry-2))
    session.input(fun['load'],[],seconds=12)
    assert q.read_u32(remote,cell)==retry-1
    names={fun[k]:k for k in ['load_file','crc32','validate','apply_edits','call_init','write_log']}
    x=session.input(fun['load'],[],seconds=50,observe=list(names))
    code=q.read_u32(remote,cell);base=code&0xffff0000
    r['wl_log']=q.open_log(session).strip()
    r['services']=[names[int(j['pc'],16)] for j in x['observations']]
    print(r['wl_log'],r['services'],flush=True)
    assert code&loader.DONE and ((code>>8)&15)==1 and base
    assert r['wl_log'].startswith('WL.PATCH S=01 ') and 'V=0205 R=6926A9DF' in r['wl_log']
    assert set(names.values())<=set(r['services'])
    offset=base-pkg.link_base
    for e in pkg.edits:
        assert remote.memory(e.address,len(e.expected))==card.relocate(e.replacement,e.relocs,offset),hex(e.address)
    r['changed_edits']=len(pkg.edits)
    ready=int(feature['ready'],16)-pkg.link_base
    expected=bytearray(card.relocate(pkg.tail,pkg.relocs,offset))
    struct.pack_into('<I',expected,ready,1)
    actual=remote.memory(base,len(expected))
    (out/'native-loaded-tail.bin').write_bytes(actual)
    r['init_offsets']=pkg.init
    r['tail_comparison']={'bytes':len(actual),'exact':expected==actual}
    r['ready']=q.read_u32(remote,base+ready)
    if expected!=actual:
        differences=[i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b]
        r['tail_diff_count']=len(differences); r['tail_first_differences']=differences[:16]
    assert expected==actual and r['ready']==1
    return base
if __name__=='__main__':prepare()
