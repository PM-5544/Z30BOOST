# C20 v97 源码（5 秒 100 张真 20 fps 全尺寸 JPEG + 零漂移 16 Hz 闪框实时取景 + 菜单安全）

本目录是实机验证版本 **`c20_v97`**（Build ID `0x26123097`，Resident ID `0x6926a9df`，基于外部依赖 Wonder Lantern v0.9.0 / Loader v2.5）的完整研究源码快照。按照仓库安全与开源许可规范，这里**绝不提交**可安装的 `WL.PATCH`、`TEST.PAT`、固件镜像或原始照片/日志二进制。

> **开源许可说明**：本目录内原创源码采用 [MIT License](../LICENSE)；但使用外部 [Wonder Lantern Z30](https://github.com/WonderLantern/wonder-lantern-z30) 工具链/菜单框架组合编译生成的补丁产物须遵守 [**Wonder Lantern Community License 2.0 (WLCL 2.0)**](../licenses/Wonder-Lantern-Community-2.0.txt)，详见 [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)。

## 主要文件

- `patch.c` — 主补丁：电子快门与 `twof` 采集状态机（含 `0x10222508` 防原厂 `H+` 抢拍与 `0x1045A7F8` 释放模式查询）、`IDMAC1` Frame 0 拷贝、ISP LUT/元数据克隆、双核 `MIPU`（`Q0 pair=1`）、`TAIL_SLOTS = 2` 双槽重叠尾段排空（`Q1 pair=0 ∥ JPEG`）、`in_live_view()` 菜单/回放安全门控、`MKDIR (0x102c8c27)` 分批次目录写卡与 `0x9FFB` 远程控制接口。
- `stream/controller.h` — 单所有权事件调度器（`FAST → BARRIER → WAIT_ACK → SUSTAIN`），实现 **Pool 0 自由槽位分配器（25 槽循环承载 100+ 帧）**、**LFF 最新帧优先零漂移调度**、4-slot YC 环与双 JPEG 状态机。
- `preview/bridge.h`、`preview/frame.h` — 基于 `IPU 0x0d`（遵守 14-bit stride 硬件上限的 `2×` 跳行）与 **Pool 28 三缓冲（3-Bank）+ `IDMAC1`（`0.35 ms`）** 的 `720×480 NV12` 实时取景，支持 1-Vsync（`16.7 ms`）**~16 Hz 原子白框闪烁**与底部缓冲跑道倒进度条，并在非取景界面自动抑制显存写入。
- `phase_witness.h` — 严格硬件时序校验与有限 `IRQ-stall`（`≤ 250 µs`）三点交叉校验分支（保持 `EDGE_TOLERANCE = 20 µs`、`END_TOL = 20 µs` 硬件底线不变）。
- `jpeg_fifo.h` — `Pool 16` 单段连续 `70` 单元环形 FIFO 与预留/发布/回收原语。
- `sim_v91.c` — 主机端全链路状态机确定性仿真测试（验证自由槽位回收、LFF 零漂移、早/晚停机与双槽排空）。
- `build.sh`、`make.py`、`loader25.py`、`c30_r2r3_menu.py` — 交叉编译（WSL `arm-none-eabi-gcc`）、分支安全重定位审计与菜单打包脚本。
- `verify_loader.py`、`test_paths.py`、`mode2.py`、`test_sustain.py`、`body15.py`、`body16.py`、`exposure.py`、`review.py`、`tail_check.py` — 加载器校验与 Unicorn 离线仿真回归套件。
- `decode_c3b.py` — `C3B*.BIN`（version `28`）遥测日志解码器。
- `usb_ctl.py` — USB 远程遥测控制客户端（需配合外部调试环境）。

## 相关文档

- [电子快门完整解锁原理与演进](../docs/electronic-shutter.md)
- [C20 v89 → v97 核心架构与全链路流水线](../docs/c20-v89-architecture.md)
- [零漂移 720×480 NV12 实时取景与 16 Hz 原子闪框](../docs/c20-live-view-ipu.md)
- [踩坑复盘与根因修复全集](../docs/c20-troubleshooting.md)
- [内存池、固件 ABI 与遥测参考](../docs/c20-memory-abi.md)
- [后续研发路线图](../docs/c20-roadmap.md)

> 编译前请按本机路径配置外部只读固件 `EG209020.BIN` 与 Wonder Lantern Z30 工作目录。仅适用于 Nikon Z30 固件 C 1.20。
