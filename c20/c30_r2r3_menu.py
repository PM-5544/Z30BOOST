"""Menu strings & C-bridge for Route B: C20 60F + R2+R3 Dual-Core MIPU + 2-Slot Pipeline."""
import struct
from z30_extensions.assembly import assemble, constant as c, invoke

NAME = "C20 V97 L25"
ROWS = ("C20 5s Burst", "Off / Reset")
STATUS = (
    "Off",              # 0: ST_OFF
    "Ready:60F",    # 1: ST_ARMED
    "Captured",         # 2: ST_CAPTURED
    "Sustain Saved",    # 3: ST_SAVED
    "Camera Busy",      # 4: ST_WAIT
    "SD Write Err",     # 5: ST_IO
    "Recorder Busy",    # 6: ST_BUSY
    "No Events",        # 7: ST_EMPTY
    "Not Init",         # 8: ST_NOT_INIT
    "60F Failed",       # 9: ST_FAIL
    "Wait Frame A",     # 10: ST_A_WAIT
    "Timing Err",       # 11: ST_TIMING
    "RAW A Failed",     # 12: ST_DMA_A
    "Burst Failed",     # 13: ST_DMA_B
    "Bank Err",         # 14: ST_BANK
    "Deadline Err",     # 15: ST_DEADLINE
    "Capturing 60F",    # 16: ST_CAPTURING
    "Wait Frame A",     # 17: ST_WAIT_A
    "No Source A",      # 18: ST_NO_SRC
    "Pool Low",         # 19: ST_POOL_ERR
    "EVF Busy",         # 20: ST_EVF_BUSY
    "MIPU Err",         # 21: ST_MIPU_ERR
    "JPEG Err",         # 22: ST_JPEG_ERR
    "Pipe 60F Run",     # 23: ST_PIPELINING
    "SD Flush 60F",     # 24: ST_FLUSHING
    "Task Err",         # 25: ST_TASK_ERR
    "Wake Err",         # 26: ST_WAKE_ERR
    "ISP Prep Err",     # 27: ST_META_ERR
    "Release Shutter",  # 28: ST_RELEASE
    "Stop Unconfirmed",
    "OEM Capture Err",
    "OEM Save Wait",
    "Check Live View",
)

I18N = {
    NAME: ("C20 V97 旗舰", "C20 V97 旗艦"),
    ROWS[0]: ("开启:5秒100张", "開啟:5秒100張"),
    ROWS[1]: ("关闭 / 停止", "關閉 / 停止"),
    "Off": ("已关闭", "已關閉"),
    "Ready:60F": ("已开启", "已開啟"),
    "Captured": ("连拍采集完成", "連拍採集完成"),
    "Sustain Saved": ("连拍JPG已保存", "連拍JPG已儲存"),
    "Camera Busy": ("相机忙碌请稍候", "相機忙碌請稍候"),
    "SD Write Err": ("写卡失败", "寫卡失敗"),
    "Recorder Busy": ("后台忙碌", "後台忙碌"),
    "No Events": ("无事件记录", "無事件記錄"),
    "Not Init": ("未初始化", "未初始化"),
    "60F Failed": ("60帧采集失败", "60幀採集失敗"),
    "Wait Frame A": ("等待A帧完成", "等待A幀完成"),
    "Timing Err": ("时序校验失败", "時序校驗失敗"),
    "RAW A Failed": ("A帧DMA失败", "A幀DMA失敗"),
    "Burst Failed": ("连拍DMA失败", "連拍DMA失敗"),
    "Bank Err": ("DMA Bank错误", "DMA Bank錯誤"),
    "Deadline Err": ("20fps超时", "20fps超時"),
    "Capturing 60F": ("正在连拍60帧", "正在連拍60幀"),
    "No Source A": ("无A帧源文件", "無A幀源檔案"),
    "Pool Low": ("内存池不足", "記憶體池不足"),
    "EVF Busy": ("图像引擎忙", "影像引擎忙"),
    "MIPU Err": ("MIPU处理失败", "MIPU處理失敗"),
    "JPEG Err": ("JPEG硬编失败", "JPEG硬編失敗"),
    "Pipe 60F Run": ("连拍编码中", "連拍編碼中"),
    "SD Flush 60F": ("后台处理中", "背景處理中"),
    "Task Err": ("任务创建失败", "任務建立失敗"),
    "Wake Err": ("任务唤醒失败", "任務喚醒失敗"),
    "ISP Prep Err": ("ISP模板未就绪", "ISP模板未就緒"),
    "Stop Unconfirmed": ("末帧停机未确认","末幀停機未確認"),
    "OEM Capture Err": ("原厂拍摄异常","原廠拍攝異常"),
    "OEM Save Wait": ("原厂写入未确认","原廠寫入未確認"),
    "Check Live View": ("取景未确认","取景未確認"),
    "Release Shutter": ("请松开快门", "請鬆開快門"),
}


LAST_TABLE = None


def bridge(plan, f, base, entries, action, active_slot):
    global LAST_TABLE
    ptrs = []
    for name in ("c30_entry", "c30_worker", "jpg_entry", "jpeg_worker", "sd_entry", "sd_worker", "view_entry", "view_worker"):
        here = plan.address
        ptrs.append(
            plan.alloc(
                assemble(
                    f"push {{r4,lr}};mov r4,r0;{invoke(f['bitrate_get'])}"
                    f"mov r1,r4;{invoke(base + entries[name])}pop {{r4,pc}};",
                    here,
                    64,
                )
            )
            | 1
        )
    ptrs2 = []
    for name in ("jpg2_entry", "jpg2_worker"):
        here = plan.address
        ptrs2.append(
            plan.alloc(
                assemble(
                    f"push {{r4,lr}};mov r4,r0;{invoke(f['bitrate_get'])}"
                    f"mov r1,r4;{invoke(base + entries[name])}pop {{r4,pc}};",
                    here,
                    64,
                )
            )
            | 1
        )
    here = plan.address
    ipu_cb = (
        plan.alloc(
            assemble(
                "stmdb sp!,{r0-r12,lr};mrs r3,apsr;mov r4,sp;bic r6,r4,#7;mov sp,r6;sub sp,#8;str r3,[sp];"
                f"{c('r0', active_slot)}ldr r0,[r0];cmp r0,#0;beq icb_skip;"
                f"ldr r1,[r4];ldr r2,[r4,#4];{invoke(base + entries['ipu_scale_cb'])}"
                "icb_skip:ldr r3,[sp];mov sp,r4;msr apsr_nzcvqg,r3;ldmia sp!,{r0-r12,pc};",
                here,
                128,
            )
        )
        | 1
    )
    ipu_ctx = plan.alloc(bytes(0x880))
    table = plan.alloc(struct.pack("<12I", *ptrs, ipu_cb, ipu_ctx, *ptrs2))
    LAST_TABLE = table
    here = plan.address
    return plan.alloc(
        assemble(f"push {{r4,lr}};{c('r3', table)}{invoke(action)}pop {{r4,pc}};", here, 64)
    )


