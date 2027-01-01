# 01. C20 核心架构与全链路流水线详解（v89 → v97 旗舰版）

这篇文档按照**真实的时间顺序**——从按下快门的那一刻开始，到 5 秒 100 张全尺寸 JPEG 满速连拍、零漂移 16 Hz 闪框实时取景，再到松手后台极速写卡（支持随时进菜单/回放不死机）并把相机干净还给原厂——完整讲清楚 `c20_v97`（由 `v89` 持续迭代演进）的底层架构与设计思路（对应源码：[`../c20/`](../c20/)）。

---

## 1. 全景架构：五线程异步流水线

在原厂单张拍摄流程里，一帧照片走「RAW → `MIPU_1` 单核（`105.4 ms`）→ `IIP op 0` 后处理（`80.3 ms`）→ `JPEG` 编码」串行长链，仅 `MIPU + IIP` 就要 **`188 ms`**。

`c20_v97` 重构了整条 EXPEED 6 硬件通路，以单所有权事件调度器 [`../c20/stream/controller.h`](../c20/stream/controller.h) 为中枢，驱动 **5 个独立工作线程**协同运转：

```mermaid
flowchart LR
    TG["Sensor TG<br/>7348 行 × 490 clk @ 72 MHz<br/>= 50.007 ms (19.997 fps)"] -->|"DMA Bank 0"| P0["Pool 0 自由槽位 RAW 环<br/>RAW_COUNT=25, RAW_LIMIT=23<br/>5600×3728 LE12 (31.3 MB)"]
    P0 -->|"Frame 0: HW DMA END 直检<br/>+ IDMAC1 ~20 ms"| AC["backing_a_copy<br/>(隔离原厂 Frame A)"]
    P0 -->|"LFF 最新帧优先<br/>Q0 pair=1 (54.8 ms)"| MIPU["MIPU_0 + MIPU_1 双核<br/>(松手后 Q1 pair=0, TAIL_SLOTS=2)"]
    AC --> MIPU
    MIPU --> YC["4 槽 YC 环 (FAST)<br/>Pool 8×2 + Pool 9×2<br/>5568×3712 NV16 (41.34 MB)"]
    YC -->|"并行只读 (view_worker)"| IPU["IPU 0x0d (锁定 2× 跳行)<br/>~41–44 ms → Pool 28 3-Bank<br/>+ IDMAC1 0.35ms 1-Vsync 闪框"]
    YC -->|"主路 JPEG_SYNC 0x113 (~52 ms)"| JPG["主路 jpg_worker<br/>单遍 scale 反馈 (~5.0 MB)"]
    YC -.->|"拍后 BARRIER 按需门控<br/>JPEG_ENC 0x114 (lane 1)"| JPG2["副路 jpg2_worker<br/>2-unit Pool 16 中转"]
    JPG --> P16["Pool 16 单段环形 FIFO<br/>70 × 3.46 MB = 242.1 MB<br/>(wraps=2 轻松撑满 100 张)"]
    JPG2 -.-> P16
    P16 -->|"异步 sd_worker<br/>独立 MKDIR 子目录 (~48 MB/s)"| SD["SD 卡<br/>A:\Z30\B000\J0000.JPG"]
```

采集侧与五个独立工作线程的分工与严格所有权边界：
- **采集侧（IRQ 86/87/94/96 + `twof` 状态机）**：通过自由槽位分配器 `alloc_free_raw_slot()` 喂给传感器下一个空闲 RAW 槽，同时做四重硬件 Pre-ACK 采样与 `250 µs` 硬件交叉校验（[`phase_witness.h`](../c20/phase_witness.h)）。
- **`c30_worker`（主调度 + MIPU 线程）**：并行完成池申请与早期 ISP 模板预建、硬件直检 Frame 0 DMA END 并用 `IDMAC1` 隔离拷贝 Frame 0、执行 `MIPU`（`FAST` 阶段 `Q0 pair=1` 约 `54.8 ms`；交还原厂后 `SUSTAIN` 阶段 `Q1 pair=0` 约 `105.3 ms`），并负责无死锁原厂交接与资源释放。
- **`jpg_worker`（主路 JPEG 编码线程）**：驱动 `JPEG_CODEC (0x113)` 单遍缩放反馈编码（`~52 ms/帧`），直接发布进 `Pool 16` 单段 FIFO。
- **`jpg2_worker`（副路硬件 `JPEG_ENC 0x114` 线程）**：持有独立的 2 单元 `Pool 16` 中转区，默认门控在**拍后 `BARRIER` 阶段**开启，避免连拍期抢占 IPU/MIPU 的 DDR 总线带宽；如遇异常自动零感知回退主路 `0x113`。
- **`sd_worker`（极速写卡线程）**：在 `FAST`、`BARRIER`、`SUSTAIN` 三阶段持续将已密封的 JPEG 零拷贝大块写入按批次自动创建的干净子目录 `A:\Z30\B000\J0000.JPG`。
- **`view_worker`（旗舰实时取景线程）**：独立驱动 `IPU 0x0d`（锁定 `2×` 跳行）+ `Pool 28` 3-Bank 硬件翻页 + `IDMAC1`（`0.35 ms`）1-Vsync 原子白框闪烁与底部彩色缓存条（详见[文档 02](c20-live-view-ipu.md)）。

---

## 2. 从 `v89` 到 `v97` 的六大架构级演进

| 演进维度 | `c20_v89` 基线 | **`c20_v97` 旗舰版（实机验证）** | 核心工程手段 |
| --- | --- | --- | --- |
| **持续连拍长度** | 42 张（2.1 秒） | **99–100 张（整整 5.0 秒，19.997 fps）** | Pool 0 25 槽自由分配 + Pool 16 扩容至 70 单元（242 MB, `wraps=2`）+ 反压让 Pool 0 吸收尾部 23 帧溢出 |
| **长连拍预览延迟** | 1.5s 漂移至 510 ms；5s 漂移超 **1200+ ms** | **全程零漂移：`age_avg 183–188 ms`，`age_last 186–200 ms`** | **自由槽位 Pool 0 + Latest-Frame-First（LFF）** 调度，允许 `MIPU` 优先取最新采集帧，历史旧帧留给后台补完 |
| **首帧出图延迟 (`first-e0`)** | `144.9–151.6 ms` | **`103.7 ms`**（最快，降 **~45 ms**） | 与 Frame 0 曝光并行执行池申请 + 早期 ISP 模板预建，并直接硬件轮询 Frame 0 `DMA END (~26.8 ms)` 启动 `IDMAC1` |
| **取景视觉与同步** | 2-Bank 仅清画面，无连拍提示 | **3-Bank + `IDMAC1 0.35ms` 1-Vsync（16.7ms）~16 Hz 原子白框闪烁 + 彩色缓存条** | `bank 0/1` 干净双缓冲 + `bank 2` 独立闪框银行 + `20 ms` vsync 等待 + `CLEAN_INVALIDATE`，四边 100% 同步 |
| **防原厂 `H+` 抢拍** | 提前退出若未松手会被 `H+` 接管 | **`cap_supp_hits = 7..15, np = 0`（零抢拍）** | 挂钩 `cap_is_cont (0x10222508)` 在 C20 接管后封锁原厂续拍状态机 |
| **后台处理速度与菜单安全** | 尾段 `TAIL_SLOTS=1` 串行（6 fps）；扁平目录 `sd_open 22ms`；进菜单死机重启 | **`TAIL_SLOTS=2`（9.5 fps, +52%）；独立 `MKDIR` 子目录（`sd_open 5.4ms`）；5s 拍后提速 ~2s；进菜单/回放 100% 安全** | 2 槽流水并行 + `MKDIR (0x102c8c27)` + 去每帧 `exists_file` + 去 104 次后扫描 + `in_live_view()` 护栏禁在菜单调 `EVF_CFG` |

---

## 3. 关键核心设计深入拆解

### 3.1 自由槽位 Pool 0 + Latest-Frame-First（LFF）零漂移调度
在 `v89` 里，Pool 0 是严格 FIFO 环形队列（`slot = gen % 25`），`MIPU` 必须按 `0, 1, 2, ...` 顺序处理。由于 `MIPU pair=1` 单帧约 `54.8 ms` 略慢于 `20 fps`（`50.0 ms`），5 秒连拍到第 90 帧时，队列里已经积压了 15–20 帧旧 RAW，导致实时取景滞后 **1 秒以上**！

`v90–v97` 在 [`stream/controller.h`](../c20/stream/controller.h) 中彻底解耦了“物理槽位”与“帧编号”：
- 每个 RAW 槽位独立维护状态机 `raw_state[25] ∈ {FREE, CAP, READY, MIPU}` 与帧号 `raw_gen[25]`，采集侧通过 `alloc_free_raw_slot()` 任取空闲槽；
- **`FAST` 连拍期启用 `prefer_latest = 1`**：只要 `MIPU` 空闲，就在全部 `RSLOT_READY` 槽里挑选 **`raw_gen` 最大（刚刚拍完 < 50 ms）的那一帧**优先处理并立刻送往 `view_worker` 上屏（5 秒连拍触发 `lff_picks = 69..76` 次）；
- 被跳过的中间旧帧安全留在 Pool 0 中，**一张都不会丢**：每当 `Ticket` 发布进 Pool 16 时携带真实的 `frame_gen`，`sd_worker` 按原帧号写出 `J0000.JPG .. J0099.JPG`；松开快门进入 `SUSTAIN` 后 `prefer_latest` 切回 `0`，按序把 Pool 0 里剩余的 10–22 张旧 RAW 全部补完编码并存盘！

### 3.2 4 槽 YC 环与首帧 `103.7 ms` 极速启动
- **4 槽 YC 环（`FAST` 阶段：`Pool 8 × 2 + Pool 9 × 2`）**：解决第 0 帧 2-pass JPEG（`~105 ms`）卡住 `MIPU` 造成气泡的问题，并在 `give_camera_back_core()` 前调用 `shrink_yc_ring_for_handoff()` 归还 `yc_ring[2..3]` 与副路 `parts[1]`，确保交还原厂时 `REMAIN(8) >= 2, REMAIN(9) >= 2, REMAIN(16) >= 8`。
- **首帧延迟从 `151 ms` 压至 `103.7 ms`**：
  1. `c30_worker` 唤醒后不等 Frame 0 读完，立刻在 `t = 1..26 ms` 与传感器曝光读出**完全重叠地**完成 `Pool 8/9/16` 申请与 `build_early_isp_tpl()`（~12 ms）；
  2. 不再等第 1 帧到达（`~51 ms`），而是直接通过 `burst_find_end(s, 0, cntpct())` 捕获 Frame 0 的**硬件 `DMA END`（`~26.8 ms`）**，第一时间启动 `IDMAC1`（`~20 ms`）拷贝 Frame 0 并送入 `MIPU`（`~55 ms`），把首帧上屏时间一路压到 **`103.7 ms`**！

### 3.3 双路硬件 JPEG（`0x113` + `0x114`）实测结论与门控策略
我们在 `v91` 完整接入了 EXPEED 6 的第二颗硬件 JPEG 引擎 **`JPEG_ENC (0x114)`（lane=1, `0x10125caf`）**，配合独立的 2 单元 `Pool 16` 中转区（`s->parts[1]`）与 `jpg2_worker` 线程：
- **硬件验证**：实机成功跑通并发双编（`j2_done = 5, j2_fb = 0, j2_rc = 0x0`），编码结果 `SOI/EOI` 与单遍反馈均完全正确。
- **DDR 带宽实测发现**：在 `FAST` 采集期同时开启 `TG DMA + MIPU pair=1 + IPU 0x0d + JPEG 0x113 + JPEG 0x114 + SD DMA` 会触及 EXPEED 6 约 `3.1 GB/s` 的总线天花板，导致 `ipu_pk` 从 `50 ms` 尖峰飙升到 **`203 ms`**、画面掉帧。
- **最优门控（`dual_jpg_mode = 0`）**：连拍采集期关闭 `0x114` 保证取景丝滑（`ipu_pk ~48–55 ms`），进入拍后 `BARRIER`（`s->stop && ready_cnt >= 1`）时自动唤醒 `0x114` 协助排空 4 槽 YC 环；并且任何单帧异常都会自动归还 YC 槽给 `0x113` 并关闭 `0x114`，绝不拖垮整组连拍。

### 3.4 后台极速排空（`TAIL_SLOTS = 2`）与接近物理极限的 SD 写卡
实机剖析 `C3BLog` 逐帧耗时后，`v97` 精准消除了 4 个隐形时间黑洞：
1. **`TAIL_SLOTS = 2u`**：`SUSTAIN` 阶段我们本来就持有 2 个 YC 槽（`yc_ring[0..1]`），原版 `TAIL_SLOTS=1` 硬把 `MIPU Q1 (105 ms)` 和 `JPEG 0x113 (53 ms)` 串行成 `158 ms/张 (6.3 fps)`；改为 `2` 后完全流水重叠，提速 **+52%** 至 **`105 ms/张 (9.5 fps)`**，松手后 20 张剩余 RAW 在 2–3 秒内全部解算完毕，**MIPU/JPEG 彻底不再是瓶颈**。
2. **`MKDIR (0x102c8c27)` 独立批次目录**：每组连拍自动创建干净目录 `A:\Z30\B000\ .. B999\`，把 exFAT / FAT32 `sd_open` 耗时从扁平目录（数千文件）时的 **`10–22.7 ms`** 压到 **`5.4–6.4 ms`**。
3. **移除每帧冗余 `exists_file()` 查重与保存后 104 次预扫描**：写卡每张再省 **`~7.5 ms`**（100 张省 `750 ms`），保存完成后锁占用从 **`720 ms`** 压到 **`< 20 ms`**。
4. **`BARRIER` 阶段保持 SD 持续写入 + 取消日常调试断点文件（`C3D/C3E/C3G/C3H`）**：整机 5 秒 99/100 张（~505 MB `NORM L`）在 UHS-I 卡（~48 MB/s）上松手后仅需 **8.9 s** 完成全部落盘与资源回收，已紧贴 SD 卡物理写盘下限。

### 3.5 菜单/回放全生命周期安全（根治“后台处理中进菜单死机重启”）
尼康 Z30 进入菜单或回放时，原厂固件会主动停掉 Live View 并把寄存器置为 **`ui (0xC181F6FC) = 4`、`cam_ph (0xC18A6300) & 0xFF = 0x01`、`EVF_Q0 = 0`、`HW0 = 0`**（而 Live View 时为 `ui ∈ {1,2}`、`cam_ph & 0xFF = 0x08`、`EVF_Q0 = 1`）。

`c20_v97` 在 [patch.c](../c20/patch.c#L2222-L2247) 引入 `in_live_view()` 与 `non_lv_ui_idle()`：
- **`recover_evf_clean()` 硬护栏**：只要 `!in_live_view()`，绝对禁止调用 `EVF_CFG / EVF_RESUME`；
- **`give_camera_back_core()`、`stock_live_post()` 与 `display_receipt()`**：明确识别“用户主动切去菜单/回放（`non_lv_ui_idle()`）”是合法的后台运行态（实机证明在 `ui=4, EVF_Q0=0` 下 `MIPU Q1`、`JPEG 0x113`、`SD WRITE` 全部 100% 正常工作），既不误报 `ST_DISPLAY_WAIT`，也不触发危险的 EVF 重启，后台静默完成全部存盘并将菜单状态刷新为“连拍JPG已保存”。

---

## 4. 自动化 USB 实机闭环迭代体系

配合 [Wonder Lantern PR #153](https://github.com/WonderLantern/wonder-lantern-z30/pull/153) 的 `TEST.PAT` 与补丁内置的 `0x9FFB` 调试扩展（客户端参考 [`../c20/usb_ctl.py`](../c20/usb_ctl.py)），我们在 Z30 上建立了**全自动 10 秒热部署 + 实机压力测试闭环**：
1. **自动编译 + 离线仿真**：WSL `arm-none-eabi-gcc` 编译、`make.py` 重定位与直跳审计、`sim_v91.c` 多场景 C 调度器仿真；
2. **USB 自动推送 + SHA-256 回读校验 + `0x9FF0` 软重启**：无需插拔 SD 卡和手拧电源开关，约 **10 秒**完成重启上线；
3. **双扩展链式挂载**：把 `WL.PATCH` 的 `0x9FFB` 查找表写入 `DEBUG_STATE_CELL + 0x60`，再热加载 `TEST.PAT` 链式挂接 `0x9FF0`（软重启）/ `0x9FFC`（按键注入）/ `0x9FFD`（LCD 截屏）/ `0x9FFF`（触控注入）；
4. **虚拟快门（`0x9FFB cmd 2` + `0x9207`）与全量遥测（`cmd 5..19`）**：精确复现 5 秒 100 张连拍、后台进菜单压力测试与逐帧微秒级计时分析。
