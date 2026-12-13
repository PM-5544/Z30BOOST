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
