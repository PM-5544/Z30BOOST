# Z30 C 1.20 开发者手册

[项目首页](../README.md) · [C20 v97 源码](../c20/) · [C30 源码](../c30/) · [实验数据字典](../data/README.md) · [开发环境](development.md) · [第三方许可与致谢](../THIRD_PARTY_NOTICES.md)

## 从你手里的问题开始

| 要做什么 | 先读 | 可直接使用的材料 |
| --- | --- | --- |
| **搞懂电子快门怎么从单张解锁到 30 fps / 5 秒 100 张 20 fps** | [**电子快门完整解锁原理与演进**](electronic-shutter.md) | [A 到 T 的时序](../data/c30-v11.json) · [C20 patch.c](../c20/patch.c) |
| **跑通 5 秒 100 张真 20 fps JPEG + 防抢拍 + 菜单安全（C20 v97）** | [**C20 v89 → v97 核心架构与全链路**](c20-v89-architecture.md) | [C20 v97 源码](../c20/) · [42 帧光学时标](images/optical-c20-42.jpg) · [batch=15 数据](../data/c20-vh89-batch15.json) |
| **实现零漂移 `720×480 NV12` 取景 + 16 Hz 原子闪框与倒进度条** | [**IPU 0x0d、LFF 零漂移与 3-Bank 闪框**](c20-live-view-ipu.md) | [preview/bridge.h](../c20/preview/bridge.h) · [stream/controller.h](../c20/stream/controller.h) |
| **排查拍后进菜单卡死、`Err`、灰白画面、四边不同步、抢拍** | [**踩坑复盘与根因修复全集（14 案）**](c20-troubleshooting.md) | [phase_witness.h](../c20/phase_witness.h) |
| **查 C20 v97 固件 ABI、Pool 布局、`0x9FFB` 与 `C3B1` 偏移** | [**内存池、ABI 与遥测参考**](c20-memory-abi.md) | [decode_c3b.py](../c20/decode_c3b.py) · [后续路线图](c20-roadmap.md) |
| 复核双 JPEG 25.69 张/s、历史反馈和 3:1 并发 | [双 JPEG 实机开发记录](jpeg-bench.md) | [构建与重放](../bench/README.md) · [计时复算](../tools/bench_evidence.py) |
| 区分 H+ 和 C30 的成像时序 | [MIPU 观察与缓存限制](mipu.md) | [C3T 解析](../c30/mipu.py) · [队列实验](../tools/yc_queue.py) |
| 从内存还原 Bayer 原图、判断缓冲区是否重叠 | [RAW 句柄、内存池与缓存维护](buffers.md) | [21 个槽位与 19 次提交](../data/buffers-4594.json) · [导出 CSV](../tools/buffer_map.py) |
| 给硬件 JPEG 准备输入，核对输出和长度 | [Y/C 排列、编码字段、分条拼接](encoding.md) | [84 张 JPEG](../data/jpeg-body.json) · [故障对照](../data/c30-v111.json) |
| 估算无损压缩能多留几帧 | [Bayer 预测、码长与回退](bayer.md) | [逐帧码长](../data/strips.json) · [245 张历史条带](../data/budget.json) |
| 追踪 RAW 搬运、ISP 到 JPEG 的路径 | [RAW Transfer、MIPU、IIP、双路编码](pipeline.md) | [13 代等待](../data/vpu-body.json) · [量化反馈](../data/feedback.json) |
| 查 NEF 模糊、过曝或 RAW 错误 | [显示和裁切](preview.md) · [曝光和日志](exposure.md) | [实拍对照](../data/c30.json) · [快门扫描](../data/exposure.json) |
| 分析拍摄后相机在等什么 | [逐帧计时与缩略图](c30-timing.md) | [计时脚本](../tools/c30_timing.py) |

## 按工程版本阅读

- **C20 v97 实机（最新）**：[全链路架构](c20-v89-architecture.md) · [实时取景与 16 Hz 闪框](c20-live-view-ipu.md) · [排障全集](c20-troubleshooting.md)。单次突破 **5 秒 / 100 张**全尺寸 `5568×3712` RGB JPEG（`19.997 fps`，自由槽位 Pool 0，防原厂 `H+` 抢拍），LFF 最新帧优先消除取景延迟漂移（`age_avg ≈ 183–188 ms`），Pool 28 三缓冲 + `IDMAC1` 实现 ~16 Hz 原子白框闪烁与倒进度条，`TAIL_SLOTS = 2` + `MKDIR` 大幅加速拍后写卡，拍后进菜单/回放实机压力验证全绿（60/60 & 50/50 `ST_SAVED`）。
- **C20 v89 实机（基线）**：`batch=15` 光学验证 42/42 全尺寸 `5568×3712` JPEG（`19.997109 fps`，`FRAME 058797 → 059043` 严格每帧 `+6` 个 120 Hz 显示帧），首次跑通 `720×480 NV12` 硬件双缓冲实时取景。
- **JPEG Bench v1.0–1.2 实机**：[独立台架](jpeg-bench.md)。两份 Y/C 样本预载后重复使用，不触发拍摄。
- **C30 v11.2 实机**：[4820 的 20 帧和成像任务](mipu.md)。继承 v11.0 软件预览，独立于 v11.1 分条开发。
- **C30 v11.0 实机**：[二十帧的开发过程](c30-v11.md)。4594 是本手册的地址与时序实例。
- **C30 v10.2 实机**：[五帧架构与错误码](architecture.md)。确立曝光守恒（`A0 - 2*B8`）与 SPI 发包核验铁律。

**如何读证据**：实机记录说明当次硬件实际表现；指令回放说明给定输入下固件分支逻辑；排队模型用于估算资源预算。不同会话的时间不能直接相加。所有固件地址仅适用于 Nikon Z30 C 1.20。
