# 03. 踩坑复盘与根因修复全集（R50 → v89 → v97）

做相机底层固件开发，真正花时间的往往不是写出第一版代码，而是排查那些只在真机上、只在特定操作时机才会冒出来的硬件限制与状态机竞态。这篇文档按「**当时看到了什么 → 怎么定位的 → 真正原因是什么 → 最终怎么修的**」的顺序，汇总了从 `R50` 到 `c20_v97` 全部关键故障复盘。

---

## 一、原厂交接、菜单/回放切换与死机重启类问题

### 1.1 拍完进菜单提示“后台处理中”，然后卡死并自动重启（`v96` 真机手测 → `v97` 根治）
- **现象**：手测连拍结束后按 `MENU` 进入自定义菜单，屏幕正常显示 `C20 V96 旗舰  后台处理中`，等后台快写完时相机突然彻底卡死，数秒后看门狗触发自动重启。
- **定位**：用自动化测试脚本复现「3 秒连拍 → `ST_FLUSHING` 中途发 `0x9FFC MENU` → 每 250 ms 轮询寄存器」，精准抓到了崩溃前的全部现场：
  ```text
  进菜单前 (Live View): EVF_Q0=1  SW_Q0=1  HW0=1  ui(0xC181F6FC)=2  cam_ph(0xC18A6300)=0x20208
  进菜单后 (Menu/PB):   EVF_Q0=0  SW_Q0=1  HW0=0  ui(0xC181F6FC)=4  cam_ph(0xC18A6300)=0x10201
  +7828ms: ctl=61/61/61/61 (其实全部 61 张已经 100% 解码编码写卡完毕！)
  +8812ms: (正好 1.2 秒后) CAMERA LOST -> 看门狗自动重启！
  ```
- **根因**：进入菜单或回放时，原厂固件会主动关停 Live View（`EVF_Q0 = 0, HW0 = 0, ui = 4, cam_ph & 0xFF = 0x01`），但 `software_idle()` 仍返回 `1`。此时后台全部照片其实已经写完，`c30_worker` 却在 `display_receipt()` 里死等 `EVF_Q0 == 1`，1.2 秒超时后误判为取景故障（`ST_DISPLAY_WAIT`），接着调 `recover_evf_clean()` **在菜单界面下强行执行 `EVF_CFG + EVF_RESUME`**，直接把原厂显示/ISP 状态机打死锁并触发看门狗重启！
- **二次边界坑（松手 250ms 极速进菜单 + `TAIL_SLOTS = 2`）**：初版修完后我们加测了“松开快门 250 ms 内立刻进菜单（此时 `evf_valid = 0`）”，虽然零重启，却触发了 `ST_JPEG_ERR (0x39030005)`。排查发现是 `non_lv_ui_idle()` 多查了一项 `!*ADDR_HW_BUSY1`——在 `TAIL_SLOTS = 2` 下，`tail_job (MIPU Q1)` 正在和 `run_jpeg_job` 并行跑，`HW_BUSY1 == 1` 是**我们自己占用的**，结果把自己的 `JPEG` 线程给拦死了！
- **最终修复（`v97`）**：
  1. 定义 `in_live_view()`（`ui ∈ {1,2} && (cam_ph & 0xFF) == 0x08`）与 `non_lv_ui_idle()`（`!in_live_view() && !*ADDR_EVF_Q0 && !*ADDR_HW_BUSY0`，**不查 `HW_BUSY1`**）；
  2. `recover_evf_clean()` 入口加硬护栏 `if (!in_live_view()) return;`，绝不在菜单/回放调 `EVF_CFG / EVF_RESUME`；
  3. `give_camera_back_core()`、`stock_live_post()`、`display_receipt()` 均承认 `non_lv_ui_idle()` 为合法后台态。实机验证“后台处理中进菜单（60/60）”与“松手 250ms 极速进菜单（50/50, `ev=0`）”均 100% `ST_SAVED`，零卡死零重启。

### 1.2 `R50/R51` 松快门黑屏后报 `Err`
- **现象**：照片全存完，但松快门后屏幕黑屏一段时间弹 `Err`。
- **原因**：原厂 `EVF WAIT / RESUME`、`Q0 / Q1` 队列所有权和 `Pool 0/8/9/16` 释放顺序未闭合；或 `after_tg_off (0x101172FC)` 阻塞原厂任务导致 Group0 卡在 `[0xd40, 0xd40, 1, 1]`。
- **修复**：`after_tg_off()` 严格非阻塞，把 `finish_native()` 移入 `c30_worker`；按 `off_done → stop_ack → view_disarm → release_foreground_core → EVF_RESUME → tail_job (Q1) → release_p16/raw/yc` 严格闭环。

### 1.3 报“图像引擎忙” `ST_EVF_BUSY (0x29020000)`（`vh84`）
- **原因**：`release_foreground_core()` 和 `recover_published()` 对 `HW_BUSY0/1 / MIPU0_BUSY / 0xC236C488` 做的是无等待一次性判断，恰好撞上 `view_disarm()` 之后的瞬时硬件忙脉冲。
- **修复**：加上最多 `200 × 2 ms = 400 ms` 有界空闲等待，彻底消除偶发误报。

### 1.4 尾段反复报 `ST_MIPU_ERR (0x5101xxxx)`（`vh82/86/87`）
- **原因**：抓现场 `tw_tj` 发现 `rc = 0, hw_busy1 = 0, sl_bits = 0x17f`，唯独 bit 7（`*ADDR_EVF_Q0`）是 `0`。原来 `*ADDR_EVF_Q0` 在原厂 EVF 两帧间隙本来就会短暂归零，并非失权。
- **修复**：新增 `stock_live_post()`（不再要求 `*ADDR_EVF_Q0 == 1`），并在 `tail_job()` 启动前加 `100 × 2 ms` 有界等 `Q1` 空闲。

### 1.5 拍后取景恢复卡顿与异常残留 `bank 1/2`（`vh82/83`）
- **修复**：把 `while (LOAD(s->view_busy)) SLEEP(1u); view_disarm(s);` 提前到 `give_camera_back_core()` 最开头（原厂 `EVF_RESUME` 之前）清回 bank 0，并在 `export_only` 路径留无条件兜底调用。

---

## 二、`ST_TIMING`、原厂 `H+` 抢拍与 USB 遥控触发

### 2.1 `ST_TIMING (0x140020)` 与“好像被 H+ 抢了”
- **排查**：抓 `vh88` 时间戳发现 `TG87` 晚了 `31.67 µs`、`pre_gap` 从 `87 µs` 缩到 `31.71 µs`，但硬件 `DMA END` 误差仅 **`+1.50 µs`**——传感器根本没漂，只是 RTOS 关中断把软件记录推迟了；而在 C20 提前退出后因为手指还按着快门，原厂 `H+` 顺势接管。
- **修复**：
  1. [`phase_witness.h`](../c20/phase_witness.h) 保持 `EDGE_TOLERANCE = 20 µs` 与 `END_TOL = 20 µs` 不变，新增 `≤ 250 µs` 三点硬件交叉校验 `IRQ-stall` 分支（覆盖 5 秒长连拍 SD 擦除尖峰），且每帧最终必须通过 `confirm_end()` 核验自身硬件 `DMA END ±20 µs`；
  2. `v92+` 新增 `cap_is_cont (0x10222508)` 钩子，在 `stage >= TWOF_ALLOCATED` 时返回 `0`，把原厂 `H+/CH/CL` 续拍彻底封锁（实测 `cap_supp_hits = 7..15, np = 0`）。

### 2.2 USB `0x9207` 遥控触发报 `ST_DMA_A (0xC0002)`（`v90`）
- **原因**：`irq_asm` 汇编跳板只有在 `s->session != 0` 或物理快门位 `SW & 0xC0000000 != 0` 时才写入 `tg_ring / g0_ring`；通过 USB `0x9207` 遥控触发时没按物理快门，`s->session` 为 `0`，导致硬件中断记录全部被跳过。
- **修复**：在 `twof_on_alloc_a()` 和 `usb_cmd(2)` 中自动兜底 `if (!s->session) s->session = 1u;`。

---

## 三、实时预览、闪框同步与硬件加速陷阱

| 问题 | 当时的实机现象与根因 | 最终解法 |
|---|---|---|
| **`4× / 3×` IPU 跳行画面泛白发灰（`v80`, `v91`）** | `IPU 0x0d` 跨度寄存器是 **14-bit（`≤ 16383`）**，`3× (16704)` 和 `4× (22272)` 均发生硬件高位截断导致色度错行泛白 | **永久锁定 `2×` 跳行（`ys = cs = 11136 ≤ 16383`）**，清晰锐利、`41–44 ms` |
| **四边白框闪烁不同步 & 仅 ~8 Hz（`v93`, `v94`）** | 未等上一帧 `0x20144260` 翻页在 vsync 锁存就被 `IPU` 覆盖；且 2-Bank 隔帧闪只有一半频率 | 等 `cur_req == cur_act`（最多 `20 ms`）+ 开辟 **`Pool 28` Bank 2 独立 1-Vsync（16.7 ms）闪框银行**，实现 `~16 Hz` 四边 100% 原子同步 |
| **白框绘制拖慢 `20 ms` + 整屏拷贝拖慢 `15 ms`（`v94`, `v95`）** | 循环 480 行逐行调 `INVALIDATE/CLEAN`（1,824 次屏障 `~20 ms`）；用 CPU `MEMCPY` 搬 `540 KB NV12`（`~15 ms`）导致 `stall_tot = 52.9 ms` | 改为整屏批量 `cache_op_ci`（`< 0.8 ms`）+ 硬件 **`IDMAC1 (0x101f4b19)` 0.35 ms** 克隆到 Bank 2，`stall_tot` 归零 |
| **双路 JPEG `0x114` 采集期并发拖慢取景（`v91`）** | 采集期同时跑 `TG + MIPU×2 + IPU + 0x113 + 0x114 + SD` 触发 DDR 总线争用，`ipu_pk` 从 `50 ms` 飙至 `203 ms` | 默认模式 `dual_jpg_mode = 0` 将 `0x114` 门控至**拍后 `BARRIER` 阶段**运行，采集期零争用 |
| **5 秒连拍后等待时间长达 ~10.7 s（`v96`）** | `TAIL_SLOTS = 1` 串行尾段仅 `6 fps`；扁平目录 `A:\Z30\` 堆积数千文件致 `sd_open 10–22.7 ms`；每帧冗余 `exists_file 7.5 ms`；保存后 104 次预扫描耗时 `720 ms` | `v97` 改为 **`TAIL_SLOTS = 2`（9.5 fps）+ `MKDIR` 每批独立子目录 `B000`（`sd_open 5.4 ms`）+ 去每帧 `exists_file` + 3 次快速查槽（`< 20 ms`）**，5 秒 100 张提速 ~2 s、3 秒 60 张提速 >2 s |
| **`vh79` `a_copy` 耗时 `72.65 ms`** | 3 次冗余 `31.3 MB` D-Cache 刷洗吃掉 `49.44 ms`（占 71%），真实 `IDMAC1` 仅 `20 ms` | `Pool 0` 为纯 DMA 通路，去掉冗余 `cache_op` 后稳定 `~20–25 ms` |
| **`c30_r2r3` 早期成片黑白 8 列竖纹** | 漏克隆 `*(p+0x360)` 的 `0x3a0c B` ISP LUT / 89 使能标志与 `*(p+0x364)` 的 `8 B` | 克隆到 64B 对齐私有缓冲并 `CLEAN`，立刻恢复全彩 |
| **旧钩子窗被直跳审计拦截（`v92`）** | 初期试图直接挂 `0x10457DBE` 与 `0x102224FE`，被 `card.py` 返回落点审计和 `edges.py` 直跳审计拦截 | 移至无调用基本块 **`0x1045A7F8` (8 B)** 与 **`0x10222508` (26 B)**，全项静态审计零告警 |
| **推送新版后运行仍是旧逻辑** | Wonder Lantern 仅在开机时将 `WL.PATCH` 载入 RAM，热覆盖不会自动重载 | 每次更新 `WL.PATCH` 后必须彻底重启（或用 PR #153 `0x9FF0` 软重启），并核对菜单版本号（如 `C20 V97 旗舰`）与 `BUILD` 字段 |
