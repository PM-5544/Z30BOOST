# Z30BOOST

Nikon Z30 / EXPEED 6 电子快门解锁与高速连拍独立研究 · 固件 C 1.20 · Experimental Research

> **上游声明与开源许可边界（重要）**  
> 本项目是面向 **Nikon Z30（C 1.20 / EXPEED 6）** 的独立开源研究仓库，**与 Nikon 及 Wonder Lantern 官方无隶属关系，未获二者背书**。  
> - **外部上游依赖（未随本仓库打包）**：C20 / C30 补丁在本地构建与运行时依赖 [**Wonder Lantern Z30**](https://github.com/WonderLantern/wonder-lantern-z30)（采用 [**Wonder Lantern Community License 2.0 (WLCL 2.0)**](licenses/Wonder-Lantern-Community-2.0.txt)，历史基线另含旧版 Community License 与 MIT 文本）提供的驻留加载器、菜单框架、汇编构建基座，以及 [PR #153](https://github.com/WonderLantern/wonder-lantern-z30/pull/153) 的 USB 远程自动化测试协议（`0x9FF0` / `0x9FFC` / `0x9FFD`）。**本仓库不分发 `WL.PATCH`、`TEST.PAT`、原厂固件镜像或上游源码副本**；任何基于 Wonder Lantern Z30 本地组合构建出的补丁产物均**不得统一标作 MIT**，须严格遵守 WLCL 2.0 的免费分发、署名与同协议开源要求。  
> - **Z30BOOST 原创研究（[MIT License](LICENSE)）**：全尺寸电子快门连拍解锁（30 fps / 20 fps）、曝光守恒与 SPI 核验、Pool 0 自由槽位循环、双核 `MIPU pair=1` 旁路 `IIP`、硬件 `JPEG` 单遍反馈与 `Pool 16` FIFO、零漂移 `IPU 0x0d` + `Pool 28` 16 Hz 闪框实时取景、防原厂 `H+` 抢拍、菜单安全与高速目录写卡均由本项目独立逆向与实现。完整第三方清单与致谢见 [**THIRD_PARTY_NOTICES.md**](THIRD_PARTY_NOTICES.md)。

**[开发者手册](docs/README.md)** · [**C20 v97 全链路架构**](docs/c20-v89-architecture.md) · [**电子快门完整解锁原理与演进**](docs/electronic-shutter.md) · [**零漂移 16 Hz 闪框实时取景**](docs/c20-live-view-ipu.md) · [**踩坑与排障全集**](docs/c20-troubleshooting.md) · [**C20 v97 源码**](c20/) · [**C30 源码**](c30/v11/)

---

## 最新突破：C20 v97 — 5 秒 100 张真 20 fps + 零漂移 16 Hz 闪框取景 + 菜单安全 + 极速写卡

在 Nikon Z30（C 1.20）上以 **全尺寸 `5600×3728` 12-bit 电子快门连续读出 → 双核 `MIPU pair=1`（旁路 `IIP op 0`）→ 硬件 `JPEG` 单遍反馈 → `Pool 16` 70+2 单元 FIFO → 独立目录写卡**，将单次连拍突破至 **5 秒 / 100 张全尺寸 `5568×3712` RGB JPEG（`19.997 fps`，零 `Err`，零原厂 `H+` 抢拍）**，并同步实现接近高端机体验的 **零漂移 `720×480 NV12` 实时取景 + 16 Hz 原子白框闪烁 + 底部倒进度条**，以及实机验证通过的 **拍后秒进菜单安全无卡死**。

| 能力维度 | C20 v89 基线 | **C20 v97 最新实机结果** |
| --- | --- | --- |
| **最长持续连拍** | 42 张（~2.1 秒） | **100 张（5.0 秒，硬件 TG `19.997 fps`）**，Pool 0 `25` 槽自由循环回收 |
| **防原厂 `H+` 抢拍** | 需依赖松手时机 | **`0x10222508` 无调用拦截**，实测 `cap_supp_hits = 7..15, new_photo = 0`，零抢拍 |
| **实时取景延迟** | 中后段随 MIPU 排队漂移至 `500+ ms` | **LFF 最新帧优先零漂移**：整段 5 秒稳定 **`age_avg ≈ 183–188 ms`**，零累积漂移 |
| **连拍视觉反馈** | 无状态反馈 | **Pool 28 三缓冲 + `IDMAC1`（`0.35 ms`）**：1-Vsync（`16.7 ms`）**~16 Hz 原子四边齐闪白框 + 底部缓冲跑道倒进度条** |
| **拍后 `SUSTAIN` 处理速度** | `TAIL_SLOTS = 1`（~6.2 fps） | **`TAIL_SLOTS = 2` 双槽重叠（`MIPU Q1 ∥ JPEG`）提速 +52%（~9.5 fps）** |
| **SD 写卡文件系统开销** | 扁平根目录 `sd_open 10–22.7 ms` | **`MKDIR (0x102c8c27)` 按批次建 `A:\Z30\Bxxx\Jxxxx.JPG`**，`sd_open` 降至 **`5.4–6.4 ms`**，取消预扫盘 |
| **拍后进菜单 / 回放稳定性** | 后台处理中进菜单易卡死触发看门狗重启 | **已根治**：`in_live_view()` 状态门控 + `non_lv_ui_idle()`，实机中段/极早期进菜单 **60/60 & 50/50 全部 `ST_SAVED (err=0)`** |

[![C20 v89 batch=15 的 42 帧光学时标汇总图，FRAME 058797 到 059043 严格递增 6 个 120Hz 显示帧](docs/images/optical-c20-42.jpg)](docs/images/optical-c20-42.jpg)

| 想深入了解什么 | 入口 |
| --- | --- |
| 电子快门从 0 到 30 fps / 5 秒 100 张 20 fps 的四层原理 + DSH/Codex/Antigravity 踩坑演进全记录 | [**电子快门完整解锁原理与演进**](docs/electronic-shutter.md) |
| 5 线程全链路架构、自由槽位 Pool 0、双核 MIPU、`TAIL_SLOTS=2`、`MKDIR` 与 USB 自动化测试闭环 | [**C20 v89 → v97 核心架构与全链路**](docs/c20-v89-architecture.md) · [**C20 v97 源码**](c20/) |
| 14-bit IPU stride 硬件上限、LFF 零漂移算法、3-Bank + `IDMAC1` 16 Hz 原子白框闪烁与倒进度条 | [**零漂移 720×480 NV12 实时取景与 16 Hz 闪框**](docs/c20-live-view-ipu.md) |
| 拍后进菜单卡死重启、`TAIL_SLOTS=2` 竞态、4× IPU 灰白画面、四边白框不同步等 14 个根因复盘 | [**踩坑复盘与根因修复全集**](docs/c20-troubleshooting.md) · [**内存池与 ABI 手册**](docs/c20-memory-abi.md) |
| 脱敏实测数据、USB 自动化压测模板与下一步路线图 | [batch=15 汇总](data/c20-vh89-batch15-summary.json) · [完整解码 JSON](data/c20-vh89-batch15.json) · [后续路线图](docs/c20-roadmap.md) |

---

## C30 v11.0 基线：一次快门 20 张 30 fps 全尺寸无压缩 RAW

**一次快门，20 张全尺寸 RAW。** C30 v11.0 在一台 Nikon Z30 上，以 **`29.99981 fps`** 采集 20 帧 RAW12（`5600×3728` RGGB），首尾相距 **`633.337 ms`**，停拍后机身自动生成并回读 20 张无压缩 NEF（共 `792,750,592 B`）。

[![4594 组 A 至 T 的实拍时标，20 张的屏幕 FRAME 编号每次增加 2](docs/images/optical-20.jpg)](docs/images/optical-20.jpg)

从左到右、从上到下读 A–T。拍到的 60 Hz 屏幕编号从 **007020** 走到 **007058**，每张严格增加 2。点击查看原图。

| v11.0 · 4594 组 | 结果 |
| :-- | :-- |
| 采集 | 19 个间隔，单段 `33.3273–33.3397 ms`；任务和中断日志零丢失 |
| 文件 | 20 张共 `792,750,592 B`；RAW `5600×3728` RGGB，默认裁切和主预览 `5568×3712` |
| 核对 | TIFF 与 LibRaw 对 `417,536,000` 个采样解码一致；A 另与原厂同帧对照 |
| 导出 | `395.125 s`；B–T 的主预览占 `216.062 s`（`54.68%`），头部与小图等另计 |
| 硬编 | 保存后，B 的 `5568×128` 单条 JPEG 在机身上成功，同步服务窗口 `1.969 ms` |

## 独立双路硬件 JPEG 压测（Bench v1.0–1.2）

给 Z30 预装两份 `5568×3712` 的 Y/C 样本各编码两次：主路（`0x113`）连续四张需 **`207.766 ms`**；主路做三张、副路（`0x114`）做一张，两次分别为 **`155.643 ms` 和 `155.799 ms`**（内存内短批次合并约 `25.69 张/s`）。在 C20 全链路实测中进一步验证了：并发运行时 `0x114` 会与 `MIPU pair=1` 争夺 DDR 带宽，因此 C20 生产流水线采用单一主路 `0x113` + `TAIL_SLOTS=2` 策略。

| 想复现什么 | 入口 |
| --- | --- |
| 为什么一主一副反而慢，三主一副却更快？ | [三轮实机对照与量化反馈](docs/jpeg-bench.md) · [Bench 源码、构建和回放](bench/README.md) |
| 为什么提前交给副路会占住 RAW 后端？ | [原厂 H+ 与 C30 v11.2 的 MIPU 时间线](docs/mipu.md) · [可调 Y/C 队列模型](tools/yc_queue.py) |
| 没有相机、固件或照片如何验算？ | 运行 `python tools/bench_evidence.py`，从[脱敏计数器](data/bench-v12.json)重建结果 |

---

## 离线复核数据（无需相机、固件或原片）

使用 Python 3.10+，在仓库根目录运行（仅依赖标准库）：

```sh
python tools/check_evidence.py
python tools/c30_timing.py
python tools/buffer_map.py
```

第一条复算节拍、光学码、曝光行数、文件大小、模型、故障记录和三轮双 JPEG 实测；第二条输出 20 张逐阶段耗时（毫秒）；第三条核对 21 个 RAW 槽位、19 次提交和单条 JPEG 工作区。

---

## 开源致谢与社区规范

本研究的推进离不开尼康固件开源社区的长期积累，特此向以下项目及贡献者致谢（详细许可条款与零代码复制边界见 [**THIRD_PARTY_NOTICES.md**](THIRD_PARTY_NOTICES.md)）：

- **[WonderLantern/wonder-lantern-z30](https://github.com/WonderLantern/wonder-lantern-z30)**（**WLCL 2.0**）与 **[PR #153](https://github.com/WonderLantern/wonder-lantern-z30/pull/153)**：提供了 Z30 驻留加载器、菜单槽位框架、构建工具链及 USB 远程调试协议，是本实验能够在真机上安全、高频迭代的基础设施。
- **[WonderLantern/z30-qemu](https://github.com/WonderLantern/z30-qemu)**：提供了早期开发不可或缺的离线仿真与虚拟 SD 回归环境。
- **[WonderLantern/wonder-lantern-z5](https://github.com/WonderLantern/wonder-lantern-z5)**（MIT）、**[JKWTCN/z7ii-extensions](https://github.com/JKWTCN/z7ii-extensions)**（MIT）、**[XinmiaoZhao/NikonFirmwarePatch](https://github.com/XinmiaoZhao/NikonFirmwarePatch)**（GPL-3.0-only，仅只读架构对照，零代码引入）、**[A2Sumie/NijiN](https://github.com/A2Sumie/NijiN)**（GPL-3.0，仅只读对照，零代码引入）、**[horshack-dpreview/RollingShutter](https://github.com/horshack-dpreview/RollingShutter)**、**[LibRaw](https://github.com/LibRaw/LibRaw)** 与 **[libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo)**。

- [开发与复现](docs/development.md) · [数据字典](data/README.md) · [C20 源码](c20/) · [C30 源码](c30/) · [JPEG Bench](bench/) · [EXPEED 6 回放](expeed6/)
- [版本记录](CHANGELOG.md) · [参与贡献](CONTRIBUTING.md) · [风险报告](SECURITY.md) · [第三方许可与致谢](THIRD_PARTY_NOTICES.md)

> **安全提醒**：实验代码直接操作硬件 DMA 与 ISP，不当修改可能导致机身死机或丢片。本仓库仅提供研究源码、脱敏记录与时标图，**绝不提供可安装补丁（`WL.PATCH`）、固件或原片**。
