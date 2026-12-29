# C20 v89 源码（真 20 fps 全尺寸 JPEG 连拍 + 原机级 720×480 双缓冲预览）

本目录是实机验证版本 `c20_vh89`（Build ID `0x2612287e`，Resident ID `0x6926a9df`，Wonder Lantern v0.9.0 / Loader v2.5）的完整研究源码快照。按照仓库规范，这里**不提交**可安装的 `WL.PATCH`、固件镜像或原始照片/日志二进制。

## 主要文件

- `patch.c` — 主补丁：电子快门与 `twof` 采集状态机、`IDMAC1` Frame 0 拷贝、ISP LUT/元数据克隆、双核 `MIPU`（`Q0 pair=1`）、尾段 `tail_job`（`Q1 pair=0` + `stock_live_post`）、`JPEG` 单遍反馈编码与异步 `sd_worker` 写盘。
- `phase_witness.h` — 严格硬件时序校验与有限 `IRQ-stall`（`≤ 120 µs`）三点交叉校验分支（保持 `EDGE_TOLERANCE=20 µs`、`PRE_OBS_TOL=10 µs`、`END_TOL=20 µs` 不变）。
- `stream/controller.h` — 单所有权事件调度器（`FAST → BARRIER → WAIT_ACK → SUSTAIN`）。
- `jpeg_fifo.h` — `Pool 16` 单段连续 `68` 单元环形 FIFO 与预留/发布/回收原语。
- `preview/bridge.h`、`preview/frame.h` — 基于 `IPU 0x0d`（`2×` 跳行）与 `Pool 28` 硬件双缓冲翻页（`0x20144214/224/260`）的 `720×480 NV12` 实时取景实现，含粘性 `bank 0` 回退与 `EVF_RESUME` 前反初始化。
- `build.sh`、`make.py`、`loader25.py`、`c30_r2r3_menu.py` — 交叉编译（WSL `arm-none-eabi-gcc`）、重定位审计与菜单打包脚本。
- `verify_loader.py`、`test_paths.py`、`mode2.py`、`test_sustain.py` — 加载器校验与 Unicorn 全流程仿真回归套件。
- `decode_c3b.py` — `C3B*.BIN`（version `28`）遥测日志解码器。
- `usb_ctl.py` — USB `WL.DEV` 实时遥测客户端（需自行连接调试环境）。

## 相关文档与实测数据

- [核心架构与全链路流水线](../docs/c20-v89-architecture.md)
- [原机级 720×480 NV12 实时取景](../docs/c20-live-view-ipu.md)
- [踩坑复盘与根因修复全集](../docs/c20-troubleshooting.md)
- [内存池、固件 ABI 与遥测参考](../docs/c20-memory-abi.md)
- [后续研发路线图](../docs/c20-roadmap.md)
- [42 帧光学时标验证图](../docs/images/optical-c20-42.jpg) · [batch=15 脱敏遥测 JSON](../data/c20-vh89-batch15.json) · [汇总摘要](../data/c20-vh89-batch15-summary.json)

> 编译前请按本机路径调整 `build.sh`（链接脚本 `observer.ld`）与 `make.py`（只读固件 `EG209020.BIN`）。仅适用于 Nikon Z30 固件 C 1.20。
