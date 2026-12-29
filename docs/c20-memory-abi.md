# 04. 内存池、固件 ABI、寄存器与 `C3B1` 遥测参考手册

这篇文档作为日常查阅手册，汇总了 `c20_vh89` 用到的全部关键地址、函数签名、DRAM 内存池布局、`struct state` 诊断偏移和 `C3B1` 日志格式。

> **适用版本**：Nikon Z30 固件 **C 1.20（`EG209020.BIN`，加载基址 `0x10020000`）**  
> **本版标识**：`BUILD = 0x2612287e`，`LOADER / RESIDENT_ID = 0x6926a9df`，`sizeof(struct state) = 151,472 B`

---

## 一、核心固件函数 ABI（Thumb-2 地址，已含 `+1` 调用位）

### 文件 I/O、缓存与 RTOS 调度
- **`OPEN` (`0x102c89c5`)**：`int32_t OPEN(const char *path, U flags, U mode)`。新建写入**必须**用 `(path, 0x101u, 0u)`（误用 `0x201, 0x100` 会写卡失败）；检查文件是否存在用 `(path, 0u, 0u)`，不存在返回 `0x80000010`。
- **`READ` (`0x102c8a3b`) / `WRITE` (`0x102c8a6b`) / `CLOSE` (`0x102c89ef`)**：标准文件读写关；大块零拷贝 `WRITE` 的源地址须 64 B 对齐。
- **`CLEAN` (`0x10204b0d`) / `INVALIDATE` (`0x10204b49`) / `CLEAN_INVALIDATE` (`0x10204b7d`)**：D-Cache 操作，单次调用长度上限 `DCACHE_CHUNK_MAX = 65,536 B`，地址须 64 B 对齐。
- **`MEMCPY` (`0x10199bdc`)**：软件拷贝，实测吞吐仅 `~50.1 MB/s`，大块数据务必改用 `IDMAC1`。
- **`SLEEP` (`0x1021994b`)**：毫秒级休眠 `void SLEEP(U ms)`。
- **`EV_CREATE` (`0x10199d79`) / `TASK_CREATE` (`0x10219877`) / `TASK_START` (`0x10199cd7`) / `TASK_POST` (`0x10199cdd`) / `TASK_DISPATCH` (`0x10199c91`)**：Wonder Lantern 工作线程创建与唤醒原语。

### 内存池、DMA 与图像处理引擎
- **`REMAIN` (`0x100cc63d`)**：`unsigned REMAIN(unsigned pool_id, unsigned arg)`，查询指定 Pool 当前剩余单元数。
- **`RAW_ALLOC` (`0x10141cdf`) / `RAW_FREE` (`0x10141d7b`)**：Pool 0 RAW 缓冲分配与释放。
- **`YC_ALLOC_P8` (`0x10142a79`) / `YC_ALLOC_P9` (`0x10142acb`) / `POOL_FREE_YC16` (`0x10142b51`)**：Pool 8 / 9 / 16 分配与释放。
- **`M_ALLOC` (`0x101418b7`) / `M_COPY` (`0x101419cb`) / `M_FREE` (`0x10141b39`)**：元数据对象克隆接口。**`M_ALLOC` 必须传 `(1, 1)`**，传 `(0, 0)` 会失败。
- **`IDMAC1` (`0x101f4b19`)**：`U IDMAC1(const void *desc, U timeout)`。硬件 2D DMA，`height` 字段仅 **13-bit（`≤ 8191`）**，大块拷贝请重排成合适的 `width × height`（如 `8400 × 3728`）。
- **`MIPU_ENQ` (`0x100aa1e1`) / `MIPU_PREP` (`0x100aac4b`) / `MIPU_SUBMIT_Q0` (`0x100c9e99`)**：`Queue 0` 入队、组包与提交（支持 `pair=1` 双核并行）。
- **`MIPU_SUBMIT_Q1` (`0x100c9f25`)**：`U (void *cmd, U timeout_ms)`。`Queue 1` 单核提交，尾段 `tail_job` 使用此接口与原厂 EVF 并行排空。
- **`JPEG_BUILD` (`0x100978a5`) / `JPEG_SYNC` (`0x10219469`)**：硬件 `0x113` JPEG 编码器。
- **`IPU_SVC` (`0x100e9b09`)**：`U IPU_SVC(U svc_id, void *ctx, U cb)`。`svc_id = 0x0d` 为缩放与色彩空间转换（CSC），成功回调消息号为 `0x42183009`。
- **`EVF_CFG` (`0x100aa5cf`) / `EVF_RESUME` (`0x100aa62d`) / `EVF_UPDATE` (`0x100aa665`) / `EVF_STOP` (`0x100aa70b`)**：原厂实时取景状态机接口。
- **`PHOTO_PHASE` (`0x1020bb8b`)**：返回当前原厂拍摄阶段，闲置时为 `0`。

---

## 二、关键全局状态与硬件寄存器

| 地址 | 名称 | 工程说明 |
|---|---|---|
| `0xC1832D34` | `anchor_ptr` | 驻留态锚点指针；运行中 **`struct state *s = *(U*)0xC1832D34 + 0x450`** |
| `0xC1F87A74` | `SW` | 拍摄开关状态字（按住快门掩码 `BITS = 0xC0000000`） |
| `0xC26636BC` | `G0_MODE_BYTE` | `G0` 释放模式字节，用于检查拍摄期间是否被意外篡改 |
| `0xC2351734` | `ADDR_P` | MIPU 主参数模板对象（`+0x360` 指向 `0x3a0c B` ISP LUT，`+0x364` 指向 `8 B` 附加数据） |
| `0xC236BB9C` | `ADDR_EVF_Q0` | 原厂 EVF 是否正占用 `Q0`（**注意：两帧之间空闲时会短暂为 `0`，不可单独作为失权判据**） |
| `0xC236C488` | `OWNER_Q1` | `Q1` 原子互斥锁，提交 `tail_job` 前必须 CAS 抢锁 |
| `0xC1801D00` / `0xC1801D04` | `HW_BUSY0` / `HW_BUSY1` | 硬件 `MIPU_0` / `MIPU_1` 实时忙标志 |
| `0xC1809088` | `SW_Q0` | **粘滞配置标志**，不是实时忙标志！ |
| `0xC1809090` | `MIPU0_BUSY` | 真实的 `MIPU_0` 忙标志（判定 `Q0` 空闲应查这里） |
| `0xC236B010` | `IPU_SLOT13_BUSY` | `IPU 0x0d` 忙标志 |
| `0x20068000` | `G0_0` | TG/G0 控制寄存器（正常待机时为 `0x232` 或 `0x0`） |
| `0x20144200..0x20144260` | `LCD_BASE + ...` | LCD `720×480 NV12` 图层寄存器（`0x9FF1` USB 读内存命令禁止访问此 MMIO 段，会返回 `0x201d`） |

---

## 三、核心 DRAM 内存池地图（Photo Mode 2 + Static）

| Pool | 物理起止地址 | 单元字节 | 单元总数 | 主要用途 |
|---:|---|---:|---:|---|
| **`0`** | `0x8A600000..0xBD20E200` | `5,223,936` | `163` | RAW 主池；12-bit LE12 占 6 单元/帧（最多 27 槽，`RAW_COUNT=25`） |
| **`8`** | `0xEF56A800..0xF6BAE800` | `41,336,832` | `3` | `MIPU` 全图 `5568×3712 NV16` 输出 |
| **`9`** | `0xF6BAE800..0xFE1F2800` | `41,336,832` | `3` | 原厂 `IIP` 输出池，与 `Pool 8` 物理无缝相邻，旁路 IIP 后可合并复用 |
| **`16`** | `0xD4E00000..0xE55E8000` | `3,459,072` | `80` | JPEG 单段环形 FIFO（本版占用 `68` 单元 = `224.3 MiB`） |
| **`28`** | `0xEEE5A800..0xEF56A800` | `1,851,392` (`0x1c4000`) | `4` | LCD `720×480 NV12` 显存，单槽内可安全容纳 `bank 0` + `bank 1` |

---

## 四、`struct state` 预览与诊断扩展偏移（供 USB 在线调试使用）

使用 `tools/read_live_state.py` 通过 PTP opcode `0x9FF1` 直接读取 `s = *(U*)0xC1832D34 + 0x450` 起的 `151,472 B`：

- **`s + 147068`**：`struct View` 起始位置（前 `25` 个 `uint32_t` 统计量 + `desc[23]` + `tone[4096]`）。
  - `desc[16]`：最近一次 `IPU 0x0d` 耗时（ticks，除以 `48000` 得毫秒）。
  - `desc[17]`：`c30_worker` 被 `view_busy` 阻塞的累计时间（正常应为 **`0.00 ms`**）。
  - `desc[18]`：`bank1_enabled`（连拍退出后必须归 **`0`**）。
  - `desc[21]` / `desc[22]`：`flipped_cnt`（调用翻页次数）/ `active_changed_cnt`（实际观测到 vsync 切换成功的次数）。
  - `v->missed` / `v->expired`：连续未锁存帧计数 / 触发粘性 `bank 0` 回退的次数。
- **`tone + 0x000`（`64 × uint32_t`）**：第 1 帧与第 4 帧的 LCD 寄存器快照，包括 `fmt_reg`、`size`、`ybank[0..3]`、`uvbank[0..3]`、`reg260`（before / after / delayed）、`job_src` / `job_dst` 描述符，以及 `tw[51]` 标志位（`bit8=can_flip`、`bit9=bank1`、`bit10=use_fast`、`bit11=fallback`）。
- **`tone + 0x100`（`10 × uint32_t`）**：启动分段计时——依次为 `tpl`、`notified_at_start`、`edge0_to_tpl_end`、`erc`、`find_slot`、`wait_f0_end`、`a_copy`、`pool_wait`、`used_pre_batch`、`batch_idx`。
- **`tone + 0x128`（`4 × uint32_t`）**：`a_copy` 内部细分——`pre_cache`、`idmac1`、`post_cache`、`drc`。
- **`tone + 0x138`（`8 × uint32_t`）**：`tail_job()` 失败现场——`i`、`rc`（`0xdead0001/0xdead0002` 表示启动前拦截）、`hw_busy1`、`sl_bits` 9 位所有权掩码、`evf_valid`、`new_photo`/`owner`、`SW`、`PHOTO_PHASE`。
- **`tone + 0x158`（`8 × uint32_t`）**：`release_foreground_core()` 失败现场——`why`、`evf_q0`、`hw0`、`hw1`、`mipu0`、`owner_q1`、`off_done`、`flags`。

---

## 五、`C3B*.BIN`（version `28`）遥测日志说明

每拍完一组连拍，补丁会在 `A:\Z30\C3B000.BIN .. C3B099.BIN` 中写出一条带末尾 IEEE CRC-32 校验的二进制日志。运行：

```powershell
python src/decode_c3b.py evidence/C3B015.BIN
```

即可导出完整的 JSON 报告，重点字段包括：

- **顶层汇总**：`status`（`3 = ST_SAVED`）、`err_detail`、`batch_idx`、`frames_done`、`a_copy_ms`、`pipe_wall_ms`、`sd_wall_ms`、`sd_mb_s`、`total_jpg_bytes`。
- **`frames[0..25]`**：前 26 帧的逐帧明细，含 `mipu_ms`、`mipu_gap_ms`、`jpg_ms`、`attempts`、`first_scale`、`final_scale`、`jpg_bytes`、`sd_open_ms / sd_write_ms / sd_close_ms`、`jpg_rc`、`sd_rc`。
- **`sustain`**：全组统计（`frames_admitted/visible/mipu/retired/jpg/sd`、`max_raw_depth`、`max_yc_depth`、`max_jpg_depth`、`fifo_wraps`）。
- **`burst`**：最多 96 帧的精确 `edge / end / size / close` 时间表，以及 `native`（交接秩序校验）、`display`（`last_ui_flags` 与 `photo_context`）、`witness`（`IRQ-stall` 分支触发与确认次数）、`bridge`（`wait_rc / resume_rc / q1_done`）和 `recovery`（异常排空结果）。
