# 04. 内存池、固件 ABI、寄存器与 `C3B1` 遥测参考手册（C20 v97）

这篇文档作为日常查阅手册，汇总了 **`c20_v97`** 用到的全部关键固件地址、函数签名、DRAM 内存池布局、`0x9FFB` 远程控制协议与 `C3B1` 遥测日志格式。

> **适用版本**：Nikon Z30 固件 **C 1.20（`EG209020.BIN`，加载基址 `0x10020000`）**  
> **本版标识**：`BUILD = 0x26123097`，`LOADER / RESIDENT_ID = 0x6926a9df`，`BURST_LIMIT = 104`，`RAW_COUNT = 25`（`RAW_LIMIT = 23`），`YC_COUNT = 4`，`TAIL_SLOTS = 2`，`C3B1 version = 28`

---

## 一、核心固件函数 ABI（Thumb-2 地址，已含 `+1` 调用位）

### 文件 I/O、目录、缓存与 RTOS 调度
- **`OPEN` (`0x102c89c5`)**：`int32_t OPEN(const char *path, U flags, U mode)`。新建写入**必须**用 `(path, 0x101u, 0u)`（误用 `0x201, 0x100` 会写卡失败）；检查文件是否存在用 `(path, 0u, 0u)`，不存在返回 `0x80000010`。
- **`READ` (`0x102c8a3b`) / `WRITE` (`0x102c8a6b`) / `CLOSE` (`0x102c89ef`)**：标准文件读写关；大块零拷贝 `WRITE` 的源地址须 64 B 对齐。
- **`MKDIR` (`0x102c8c27`)**（v97 新增）：`U MKDIR(const char *path, U mode)`，传 `(dir, 0)` 按批次创建独立目录 `A:\Z30\Bxxx`，将 `sd_open` 耗时从 `10–22.7 ms` 降至 `5.4–6.4 ms`。
- **`CLEAN` (`0x10204b0d`) / `INVALIDATE` (`0x10204b49`) / `CLEAN_INVALIDATE` (`0x10204b7d`)**：D-Cache 操作，单次调用长度上限 `DCACHE_CHUNK_MAX = 65,536 B`，地址须 64 B 对齐。
- **`MEMCPY` (`0x10199bdc`)**：软件拷贝，实测吞吐仅 `~50.1 MB/s`，大块拷贝与 LCD 显存清框务必改用 `IDMAC1`。
- **`SLEEP` (`0x1021994b`)**：毫秒级休眠 `void SLEEP(U ms)`。
- **`EV_CREATE` (`0x10199d79`) / `TASK_CREATE` (`0x10219877`) / `TASK_START` (`0x10199cd7`) / `TASK_POST` (`0x10199cdd`) / `TASK_DISPATCH` (`0x10199c91`)**：工作线程创建与唤醒原语（C20 v97 共驻留 5 个协作线程：`c30_worker`、`jpg_worker`、`jpg2_worker`、`sd_worker`、`view_worker`）。

### 内存池、DMA 与图像处理引擎
- **`REMAIN` (`0x100cc63d`)**：`unsigned REMAIN(unsigned pool_id, unsigned arg)`，查询指定 Pool 当前剩余单元数。
- **`RAW_ALLOC` (`0x10141cdf`) / `RAW_FREE` (`0x10141d7b`)**：Pool 0 RAW 缓冲分配与释放。
- **`YC_ALLOC_P8` (`0x10142a79`) / `YC_ALLOC_P9` (`0x10142acb`) / `POOL_FREE_YC16` (`0x10142b51`)**：Pool 8 / 9 / 16 分配与释放。
- **`M_ALLOC` (`0x101418b7`) / `M_COPY` (`0x101419cb`) / `M_FREE` (`0x10141b39`)**：元数据对象克隆接口。**`M_ALLOC` 必须传 `(1, 1)`**，传 `(0, 0)` 会失败。
- **`IDMAC1` (`0x101f4b19`)**：`U IDMAC1(const void *desc, U timeout)`。硬件 2D DMA，`height` 字段仅 **13-bit（`≤ 8191`）**；用于 Frame 0 RAW 拷贝（`8400×3728`, `~20–25 ms`）以及 Pool 28 显存 bank-to-bank 克隆（`Y: 768×480` + `UV: 768×240`，共 `552,960 B`，**`0.35 ms`**）。
- **`MIPU_ENQ` (`0x100aa1e1`) / `MIPU_PREP` (`0x100aac4b`) / `MIPU_SUBMIT_Q0` (`0x100c9e99`)**：`Queue 0` 入队、组包与提交（支持 `pair=1` 双核并行）。
- **`MIPU_SUBMIT_Q1` (`0x100c9f25`)**：`U (void *cmd, U timeout_ms)`。`Queue 1` 单核提交，尾段 `tail_job` 使用此接口与原厂 EVF 并行排空（v97 升级为 `TAIL_SLOTS = 2` 双槽重叠 `MIPU Q1 ∥ JPEG`）。
- **`JPEG_BUILD` (`0x100978a5`) / `JPEG_SYNC` (`0x10219469`)**：硬件 `0x113` 主路 JPEG 编码器。
- **`JPEG_ENC_SYNC` (`0x10125caf`)**：硬件 `0x114` 副路 JPEG 编码器同步入口（默认自适应模式 `dual_jpg_mode = 0`：连拍 `FAST` 期关闭避免与 `MIPU pair=1` 争夺 DDR 带宽，拍后 `BARRIER` 期按需启用辅助排空；支持 `0x9FFB cmd 18` 动态切换）。
- **`IPU_SVC` (`0x100e9b09`)**：`U IPU_SVC(U svc_id, void *ctx, U cb)`。`svc_id = 0x0d` 为缩放与色彩空间转换（CSC），成功回调消息号为 `0x42183009`；源行跨度受硬件 **14-bit（`≤ 16383`）** 限制，故 `5568` 宽下最大合法跳行为 `2×`（`11136`）。
- **`EVF_CFG` (`0x100aa5cf`) / `EVF_RESUME` (`0x100aa62d`) / `EVF_UPDATE` (`0x100aa665`) / `EVF_STOP` (`0x100aa70b`)**：原厂实时取景状态机接口。
- **`PHOTO_PHASE` (`0x1020bb8b`)**：返回当前原厂拍摄阶段，闲置时为 `0`。

### 防原厂 `H+` 抢拍与释放模式钩子（v92–v97 新增）
- **`cap_is_cont` (`0x10222508`, 26 B)**：原厂决定是否触发下一轮 `H+/CH/CL` 连拍的判断块；在 `stage >= TWOF_ALLOCATED` 时返回 `0` 封锁续拍，在 `TWOF_ARMED` 返回 `1`。
- **`ui_get_rel` (`0x1045A7F8`, 8 B)**：覆盖全部 21 处 UI 释放模式查询，武装与采集中（`!returned`）统一对外报告 `H+ (3)`。

---

## 二、关键全局状态与硬件寄存器

| 地址 | 名称 | 工程说明 |
| --- | --- | --- |
| `0xC1832D34` | `anchor_ptr` | 驻留态锚点指针；运行中 **`struct state *s = *(U*)0xC1832D34 + 0x450`** |
| `0xC1F87A74` | `SW` | 拍摄开关状态字（按住快门掩码 `BITS = 0xC0000000`） |
| `0xC26636BC` | `G0_MODE_BYTE` | `G0` 释放模式字节，用于检查拍摄期间是否被意外篡改 |
| `0xC181F6FC` | `ADDR_UI_STATE` | 原厂顶层 UI 状态字节：**`1` 或 `2` = Live View（同时 `0xC18A6300` 低字节为 `0x08`），`4` = 菜单/回放（同时 `0xC18A6300` 低字节为 `0x01`）**；`in_live_view()` 依此避免非取景界面误调 `EVF_CFG / EVF_RESUME` |
| `0xC18A6300` | `ADDR_CAM_PHASE` | 机身核心状态阶段字（Live View 低字节 `0x08`，菜单/回放低字节 `0x01`；`0x1020201` 代表陷入 `Err` 故障态） |
| `0xC2351734` | `ADDR_P` | MIPU 主参数模板对象（`+0x360` 指向 `0x3a0c B` ISP LUT，`+0x364` 指向 `8 B` 附加数据） |
| `0xC236BB9C` | `ADDR_EVF_Q0` | 原厂 EVF 是否正占用 `Q0`（**两帧之间空闲时会短暂为 `0`，不可单独作为失权判据**） |
| `0xC236C488` | `OWNER_Q1` | `Q1` 原子互斥锁，提交 `tail_job` 前必须 CAS 抢锁 |
| `0xC1801D00` / `0xC1801D04` | `HW_BUSY0` / `HW_BUSY1` | 硬件 `MIPU_0` / `MIPU_1` 实时忙标志（注意：`non_lv_ui_idle()` 绝不可在 `TAIL_SLOTS=2` 期间检查 `HW_BUSY1`，因为那正是己方 Q1 在工作！） |
| `0xC1809088` | `SW_Q0` | **粘滞配置标志**，不是实时忙标志！ |
| `0xC1809090` | `MIPU0_BUSY` | 真实的 `MIPU_0` 忙标志（判定 `Q0` 空闲应查这里） |
| `0xC236B010` | `IPU_SLOT13_BUSY` | `IPU 0x0d` 忙标志 |
| `0x20068000` | `G0_0` | TG/G0 控制寄存器（正常待机时为 `0x232` 或 `0x0`） |
| `0x20144200..0x20144260` | `LCD_BASE + ...` | LCD `720×480 NV12` 图层寄存器（`0x9FF1` USB 读内存命令禁止访问此 MMIO 段，会返回 `0x201d`） |

---

## 三、核心 DRAM 内存池地图（Photo Mode 2 + Static）

| Pool | 物理起止地址 | 单元字节 | 单元总数 | C20 v97 用途 |
| ---: | --- | ---: | ---: | --- |
| **`0`** | `0x8A600000..0xBD20E200` | `5,223,936` | `163` | RAW 主池；12-bit LE12 占 6 单元/帧；`RAW_COUNT = 25`（`24` 环槽 + `1` `A_copy`，自由槽位循环支持 100+ 帧） |
| **`8`** | `0xEF56A800..0xF6BAE800` | `41,336,832` | `3` | `MIPU` 全图 `5568×3712 NV16` 输出（`FAST` 用 2 槽，移交时归还至 `2` 槽供 `TAIL_SLOTS = 2`） |
| **`9`** | `0xF6BAE800..0xFE1F2800` | `41,336,832` | `3` | 原厂 `IIP` 输出池，与 `Pool 8` 物理无缝相邻，旁路 IIP 后合入 4-slot YC 环 |
| **`16`** | `0xD4E00000..0xE55E8000` | `3,459,072` | `80` | JPEG 单段环形 FIFO（`70` 单元 = `230.9 MiB` / `242.1 MB`）+ `2` 单元副路 staging 区 |
| **`28`** | `0xEEE5A800..0xEF56A800` | `1,851,392` (`0x1c4000`) | `4` | LCD `720×480 NV12` 显存；单槽内布置 **3-Bank 三缓冲**（`Bank 0/1` 干净画面乒乓双缓冲、`Bank 2` 专用 1-Vsync 闪框银行，每 bank `540 KiB` = `552,960 B`） |

---

## 四、USB 远程控制与遥测命令（PTP `0x9FFB`，兼容 PR #153 协议）

在搭载 Wonder Lantern PR #153 `TEST.PAT` 的联调环境下，通过 USB PTP opcode `0x9FFB`（4 参数 `cmd, arg0, arg1, arg2`，返回 32 B = `8 × uint32_t`）可直接进行无拔卡闭环测试与实时监控：

| `cmd` | 作用 | 返回 `out[0..7]` 摘要 |
| ---: | --- | --- |
| `0` / `1` | 查版本/状态 / 武装与退武装 C20 | `build`, `status`, `phase`, `batch_idx`, `err_detail`, `quarantine` 等 |
| `15` | 采集与队列高水位汇总 | `maxraw`, `maxyc`, `maxjpeg`, `q.high`, `ctl.error`, `ctl.stop`, `target_count`, `admitted` |
| `16` | TG 边沿与队列跨度 | `t_tg1`, `t_tg2`, `dt`, `q.span`, `cross[0][4..5]`, `q.switches`, `q.used` |
| `17` | **实时取景延迟与翻页遥测（v91+）** | `first - edge0`, `last_ipu_dur`, `age_min`, `age_last`, `age_sum_ms`, `lff_picks`, `flipped_cnt`, `active_changed_cnt` |
| `18` | **热切换 IPU/闪框/双 JPEG 模式 + 见证计数（v92+）** | `arg0` 设 `csc/skip/dual_jpg`，`arg1` 设 `border_mode`；返回当前模式、`a_copy_ticks`、`stall_tot`、`bank1_en`、`witness(late/confirmed/rejected)` |
| `19` | **防抢拍与副路统计（v93+）** | `j2_done_cnt`, `j2_fallback_cnt`, `j2_last_rc`, `ipu_skip_used`, `ui_cont_hits`, `cap_supp_hits`, `ipu_skip_mode`, `dual_jpg_mode` |

---

## 五、`C3B*.BIN`（version `28`）遥测日志说明

每拍完一组连拍，补丁会在 `A:\Z30\C3B000.BIN .. C3B099.BIN` 中写出一条带末尾 IEEE CRC-32 校验的二进制日志（JPEG 照片位于对应目录 `A:\Z30\B000\J0000.JPG ..`）。运行：

```powershell
python c20/decode_c3b.py evidence/C3B015.BIN
```

即可导出完整的 JSON 报告，重点字段包括：

- **顶层汇总**：`status`（`3 = ST_SAVED`）、`err_detail`、`batch_idx`、`frames_done`、`a_copy_ms`、`pipe_wall_ms`、`sd_wall_ms`、`sd_mb_s`、`total_jpg_bytes`。
- **`frames[0..25]`**：前 26 帧的逐帧明细，含 `mipu_ms`、`mipu_gap_ms`、`jpg_ms`、`attempts`、`first_scale`、`final_scale`、`jpg_bytes`、`sd_open_ms / sd_write_ms / sd_close_ms`、`jpg_rc`、`sd_rc`。
- **`sustain`**：全组统计（`frames_admitted/visible/mipu/retired/jpg/sd`、`max_raw_depth`、`max_yc_depth`、`max_jpg_depth`、`fifo_wraps`）。
- **`burst`**：每帧精确 `edge / end / size / close` 时间表，以及 `native`（五点停机秩序校验）、`display`（`last_ui_flags` 与 `photo_context`）、`witness`（`IRQ-stall` 分支触发与确认次数）、`bridge`（`wait_rc / resume_rc / q1_done`）和 `recovery`（异常排空结果）。
