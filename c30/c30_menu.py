"""C30's choice page inside the pinned Wonder Lantern Settings Extensions."""
from z30_extensions.assembly import assemble, constant as c, invoke
from z30_extensions.features.menu import text

NAME='C30 burst'
ROWS=('On: 5 NEF at 30 fps','Off')
STATUS=('Off','Ready: press shutter','Captured','Saved','Camera busy','Card write error','Busy',
        'No events','Not initialized','Capture failed','Waiting for NEF','Saving','Burst failed',
        'Wait for DMA','Timing error','RAW A failed','RAW failed','Bank mismatch','Deadline missed',
        'Capturing','Waiting for NEF','A NEF error','NEF header error','No memory','RAW check failed',
        'Saved A','Saved B','Saved C','Saved D','5 saved: restart','Partial: stop',
        'Task unavailable','Start failed','A NEF timeout','Release shutter','Ready',
        'Saving 1/5','Saving 2/5','Saving 3/5','Saving 4/5','Saving 5/5')
I18N={NAME:('C30 连拍','C30 連拍'), ROWS[0]:('开启：30 fps 自动保存5张','開啟：30 fps 自動儲存5張'),
      'Off':('关闭','關閉'),'Ready: press shutter':('按快门拍摄','按快門拍攝'),
      'Camera busy':('相机正在处理','相機正在處理'),'Capturing':('正在连拍','正在連拍'),
      'Waiting for NEF':('等待保存 NEF','等待儲存 NEF'),'Release shutter':('请松开快门','請鬆開快門'),
      '5 saved: restart':('已保存5张 请重启','已儲存5張 請重啟'),
      'Burst failed':('连拍失败','連拍失敗'),'Capture failed':('拍摄失败','拍攝失敗'),
      'Card write error':('写入失败','寫入失敗'),'Start failed':('启动失败','啟動失敗'),
      'A NEF error':('原始 NEF 错误','原始 NEF 錯誤'),'RAW check failed':('RAW 错误','RAW 錯誤'),
      **{f'Saving {i}/5':(f'正在保存 {i}/5',f'正在儲存 {i}/5') for i in range(1,6)}}

def bridge(plan,f,base,entries,action,slot):
    # Only these veneers contain WL relocations. Worker receives the event
    # bits from the native dispatcher and looks up the pinned menu state.
    ptrs=[]
    for name in ('c30_entry','c30_worker'):
        here=plan.address
        ptrs.append(plan.alloc(assemble(f'''push {{r4,lr}};mov r4,r0;{invoke(f['bitrate_get'])}
            mov r1,r4;{invoke(base+entries[name])}pop {{r4,pc}};''',here,64))|1)
    import struct
    table=plan.alloc(struct.pack('<II',*ptrs))
    here=plan.address
    return plan.alloc(assemble(f'''push {{r4,lr}};{c("r3",table)}{invoke(action)}pop {{r4,pc}};''',here,64))

def twenty(version):
    """Keep status numbers in sync with the twenty-frame worker."""
    from types import SimpleNamespace
    stripes = version == 'v11.1'
    row = '20 NEF: HW previews' if stripes else '20 NEF + HW test'
    extra = (('Codec stopped', '硬编停止 请重启', '硬編停止 請重啟'),
             ('HW: 20 saved', '20张完成 请重启', '20張完成 請重啟'),
             ('20 saved: software', '20张完成 软件预览', '20張完成 軟體預覽')) if stripes else (
             ('HW test', '硬编测试中', '硬編測試中'),
             ('Done: check JPEG', '已完成 请检查JPG', '已完成 請檢查JPG'),
             ('HW incomplete', '20张完成 硬编未过', '20張完成 硬編未過'))
    status = (STATUS[:25] + tuple('Saved '+chr(65+i) for i in range(19))
              + ('20 saved: restart',) + STATUS[30:36]
              + tuple(f'Saving {i}/20' for i in range(1,21))
              + tuple(t[0] for t in extra) + ('Log error','Trace loss','Pool low'))
    labels = dict(I18N)
    labels.update({key:(cn,tw) for key,cn,tw in extra})
    labels.update({
        NAME: (f'C30 连拍 {version}', f'C30 連拍 {version}'),
        row: ('开启：20张 硬件预览','開啟：20張 硬體預覽') if stripes else ('开启：20张+硬编测试','開啟：20張+硬編測試'),
        '20 saved: restart': ('20张已保存 请等待','20張已儲存 請等待'),
        'Log error': ('日志写入失败','日誌寫入失敗'),
        'Trace loss': ('日志不完整','日誌不完整'),
        **{f'Saving {i}/20':(f'正在保存 {i}/20',f'正在儲存 {i}/20') for i in range(1,21)}
    })
    return SimpleNamespace(NAME=NAME, ROWS=(row,'Off'), STATUS=status, I18N=labels, bridge=bridge)
