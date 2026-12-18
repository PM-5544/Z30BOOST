"""Build one offline JPEG benchmark variant. Never deploy to a card."""
import argparse
from pathlib import Path
import sys,struct,json,subprocess,zlib
from unittest.mock import patch
from functools import partial
root=Path(__file__).resolve().parent
lab=root.parent/'c30'
sys.path.insert(0,str(lab))
import build_observer as b,c30_menu as ui
from z30_extensions.assembly import assemble,constant as c,invoke

def bridge(plan,f,base,entries,action,slot):
    ptr=[]
    for name in ('entry0','worker','entry1','peer'):
        text=f"push {{r4,lr}};mov r4,r0;{invoke(f['bitrate_get'])}mov r1,r4;{invoke(base+entries[name])}pop {{r4,pc}};"
        ptr.append(plan.alloc(assemble(text,plan.address,64))|1)
    table=plan.alloc(struct.pack('<4I',*ptr))
    return plan.alloc(assemble(f"push {{r4,lr}};{c('r3',table)}{invoke(action)}pop {{r4,pc}};",plan.address,64))


def finish(layout, plan, f, page, ids):
    ptr=plan.alloc(struct.pack('<2I',*ids))
    for key,text in page['codes'].items():
        plan.put(f[key],assemble(text.replace('IDS;',c('r1',ptr)),f[key],b.SIZES[key]))
    plan.features['burst_observer']=dict(iteration=layout,page_index=b.PAGE_INDEX,hooks=[],
        state_offset=page['state_offset'],init=hex(page['init']|1),ready=hex(page['ready']),
        action=hex(page['action']|1),code=hex(page['record']),active_slot=hex(page['active_slot']))

# Layout ID, WL tag, persistent bytes, title, Chinese labels.
PROFILES = {
    'v10': ('E6B1', 'E6 Bench 1.0', 16384, 'EXPEED 6 Bench', 'EXPEED 6 测试', 'EXPEED 6 測試'),
    'v11': ('F6B2', 'F6 Bench 1.1', 49152, 'Full JPEG 1.1', '全图 JPEG 1.1', '全圖 JPEG 1.1'),
    'v12': ('W6B3', 'W6 Bench 1.2', 65536, 'Full JPEG 1.2', '全图 JPEG 1.2', '全圖 JPEG 1.2'),
}

def build(version, samples):
    layout, tag, state, name, cn, tw = PROFILES[version]
    if subprocess.check_output(['git','-C',str(b.UP),'rev-parse','HEAD'],text=True).strip()!=b.PIN:
        raise ValueError('Wrong Wonder Lantern revision')
    work = root/'build'/version
    work.mkdir(parents=True,exist_ok=True)
    crc = [0xf157d68c,0x2da5c47c] if version=='v10' else [1005748966,818825793]
    if samples:
        if version=='v10':
            raise ValueError('v10 compares against fixed camera JPEG references')
        pair = [(samples/f'F6S{i}.BIN').read_bytes() for i in range(2)]
        crc = list(map(zlib.crc32,pair))
        if any(len(x)!=41336832 for x in pair) or crc[0]==crc[1]:
            raise ValueError('Expected two different full-frame Y/C files')
    (work/'inputs.h').write_bytes(''.join(
        f'#define SAMPLE_{letter}_CRC {value}u\n' for letter,value in zip('AB',crc)).encode())
    cmd = ['bash','../../compile.sh',version]
    if sys.platform=='win32':
        cmd=['wsl','--exec',*cmd]
    subprocess.run(cmd,cwd=work,check=True)
    blob=(work/'bench.code').read_bytes()
    entries={a[2]:int(a[0],16) for line in (work/'symbols.txt').read_text().splitlines() if len(a:=line.split())==3}
    # Shared page builder needs these names; finish installs no capture hooks.
    entries.update({k:0 for k in ('observer_record','twof_on_alloc_a','twof_run_burst','twof_on_post_a','twof_dma_program_trace','twof_defer_normal_stop')})
    entries['observer_action']=entries['action']
    rows=('Run all' if version=='v12' else 'Dual JPEG test','Codec only')
    labels={'v10':('双 JPEG 测试','雙 JPEG 測試'),'v11':('双 JPEG 对比','雙 JPEG 對比'),'v12':('全部测试','全部測試')}
    status=('Ready','Starting','Loading samples','Serial JPEG','Paired JPEG','Done: check log','Card error','Pool unavailable','Task error','Camera busy','Service error','Check failed','Log exists','Sample error','Peer timeout','Device offline','Primary done')
    if version!='v12':
        status=status[:-1]
    trans={name:(cn,tw),rows[0]:labels[version],rows[1]:('仅测主编码器','僅測主編碼器')}
    zh=['待测试','启动中','读取样本','JPEG 编码中','双 JPEG 中','已完成','文件错误','缓存池不可用','任务启动失败','相机忙','编码服务失败','校验失败','检查旧日志','样本错误','任务超时','设备未就绪','仅主编码完成']
    hant=['待測試','啟動中','讀取樣本','串行編碼中','雙路編碼中','已完成','讀寫失敗','快取不可用','任務啟動失敗','相機忙','編碼服務失敗','校驗失敗','檢查舊日誌','樣本錯誤','任務超時','設備未就緒','僅主編碼完成']
    trans.update(zip(status,zip(zh,hant)))
    with patch.multiple(ui,NAME=name,ROWS=rows,STATUS=status,I18N=trans,bridge=bridge),patch.multiple(b,C30_AUTO=True,TAG=tag,STATE=state,finish=partial(finish,layout)):
        package,report=b.build(blob,entries)
    report['input_crc32']=crc
    (work/'WL.PATCH').write_bytes(package)
    (work/'build-report.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(version,layout,len(package),work)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('version',choices=PROFILES)
    ap.add_argument('--samples',type=Path,help='local directory containing F6S0.BIN and F6S1.BIN')
    args=ap.parse_args()
    build(args.version,args.samples)
