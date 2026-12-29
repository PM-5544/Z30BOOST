# Z30BOOST

Nikon Z30 / EXPEED 6 Firmware Extensions · C 1.20 · Experimental research

**一次快门，20 张全尺寸 RAW。** C30 v11.0 在一台 Nikon Z30 上，以 **29.99981 fps** 采集 20 帧 RAW12。停拍后，机身自动生成并回读 20 张无压缩 NEF。首尾相距 **633.337 毫秒**，整组导出约 **6 分 35 秒**。

**[开发者手册](docs/README.md)** · [C20 v89 全链路](docs/c20-v89-architecture.md) · [电子快门如何跑到 30 fps](docs/electronic-shutter.md) · [RAW 缓冲池与缓存](docs/buffers.md) · [硬件编码接口](docs/encoding.md) · [C20 源码](c20/) · [C30 源码](c30/v11/)

## 新突破：C20 v89 — 真 20 fps 全尺寸 JPEG + 原机级 720×480 实时取景

在 Nikon Z30（C 1.20）上通过 **双核 `MIPU pair=1`（旁路 `IIP op 0`）+ `JPEG` 单遍反馈 + `Pool 16` 单段 FIFO + `IPU 0x0d`（`2×` 跳行）+ `Pool 28` 硬件双缓冲翻页**，完整跑通连续 **42 张 `5568×3712` RGB JPEG**（`batch=15`，硬件 TG **`19.997109 fps`**，120 Hz 光学时标 **`FRAME 058797 → 059043`**，41 个相邻间隔**全部严格 `+6` 显示帧 = `50.00 ms/帧`**，零丢帧零重复），同时保持 **`720×480 NV12 @ 16.06–16.84 fps`** 实时取景（首帧延迟 **`144.89–151.64 ms`**，`a_copy` 降至 **`25.24 ms`**）。

[![C20 v89 batch=15 的 42 帧光学时标汇总图，FRAME 058797 到 059043 严格递增 6 个 120Hz 显示帧](docs/images/optical-c20-42.jpg)](docs/images/optical-c20-42.jpg)

| 想深入了解什么 | 入口 |
|---|---|
| 电子快门、RAW/ISP LUT 克隆、双核 MIPU、JPEG FIFO 与 D-Cache 优化 | [C20 v89 核心架构与全链路流水线](docs/c20-v89-architecture.md) · [C20 v89 源码](c20/) |
| 为什么不用 CPU 软解，如何用 `IPU 0x0d` + `Pool 28` 双缓冲做出原机级取景 | [原机级 720×480 NV12 实时取景](docs/c20-live-view-ipu.md) · [H+ vs S 黑屏分析](docs/c20-live-view-ipu.md#5-为什么-h-模式预览完美而-s单张模式会黑屏) |
| `Err`、`ST_EVF_BUSY`、`ST_MIPU_ERR`、`ST_TIMING` 都是怎么修好的 | [踩坑复盘与根因修复全集](docs/c20-troubleshooting.md) · [内存与 ABI 手册](docs/c20-memory-abi.md) |
| 脱敏实测数据与光学拼图工具 | [batch=15 汇总](data/c20-vh89-batch15-summary.json) · [完整解码 JSON](data/c20-vh89-batch15.json) · [后续路线图](docs/c20-roadmap.md) |

## 新实测：四个全尺寸 JPEG 作业，约 156 ms

给 Z30 预装两份 5568 × 3712 的 Y/C 样本，各编码两次。匹配历史时，主路连续四张需 **207.766 ms**；主路做三张、副路做一张，两次分别为 **155.643 和 155.799 ms**，合并约 **25.69 张/s**。这是内存内的编码短批次。上面的 30 fps 是曝光节拍；两者均不包含持续写卡能力。

|想复现什么|入口|
|---|---|
|为什么一主一副反而慢，三主一副却更快？|[三轮实机对照与量化反馈](docs/jpeg-bench.md) · [Bench 源码、构建和回放](bench/README.md)|
|为什么提前交给副路会占住 RAW 后端？|[原厂 H+ 与 C30 v11.2 的 MIPU 时间线](docs/mipu.md) · [可调 Y/C 队列模型](tools/yc_queue.py)|
|没有相机、固件或照片如何验算？|运行 <code>python tools/bench_evidence.py</code>，从[脱敏计数器](data/bench-v12.json)重建结果|

## C30 光学验证

[![4594 组 A 至 T 的实拍时标，20 张的屏幕 FRAME 编号每次增加 2](docs/images/optical-20.jpg)](docs/images/optical-20.jpg)

从左到右、从上到下读 A–T。拍到的屏幕编号从 **007020** 走到 **007058**，每张增加 2。每格上方是相机时钟给出的相对时间。点击查看原图。

## C30 v11.0 基线

| v11.0 · 4594 组 | 结果 |
| :-- | :-- |
| 采集 | 19 个间隔，单段 33.3273–33.3397 ms；任务和中断日志零丢失 |
| 文件 | 20 张共 792,750,592 B；RAW 5600 × 3728 RGGB，默认裁切和主预览 5568 × 3712 |
| 核对 | TIFF 与 LibRaw 对 417,536,000 个采样解码一致；A 另与原厂同帧对照 |
| 导出 | 395.125 s；B–T 的主预览占 216.062 s（54.68%），头部与小图等另计 |
| 硬编 | 保存后，B 的 5568 × 128 单条 JPEG 在机身上成功，同步服务窗口 1.969 ms |

[v11.2 的 4820 组](docs/mipu.md)再次获得 20 个不同光学状态（29.999773 fps），新增 MIPU 观察点。 当前每次开机限一组。v11.1 将后 19 张主预览拆成 551 次串行硬编，已通过电脑回放，整组机身用时待测。逐帧 AF-C、独立测光、连续多组、原厂级显影和机身回放兼容性仍待验证。

## 开发者可以直接用哪些数据？

- [电子快门](docs/electronic-shutter.md)：跟着 A、B 两帧看 4898 行周期、178 行曝光、下一帧目标提交和正常停止的先后关系。
- [内存与 DMA](docs/buffers.md)：查 RAW 句柄偏移、12 位字节序、池 0/8/9/16 和缓存维护。可将[实机分配记录](data/buffers-4594.json)导出为 CSV。
- [编码](docs/encoding.md)：查 4:2:2 输入平面、JPEG 工作区、结果字与实际码长。另有 84 张原厂 JPEG、245 张 NEF 条带和 13 次图像处理等待的[数据索引](data/README.md)。

## 开发中解决了哪些问题？

| 问题 | 结论与证据 |
| :-- | :-- |
| 为什么能打开却看不清？ | v10 的最大预览仅 768 × 512。分开检查 [RAW、裁切与预览](docs/preview.md) 后恢复全尺寸主图。 |
| 同参数为何过曝，为什么报 RAW 错误？ | 4589 的过曝已进入原厂 RAW；4590 则有日志争用。用[快门回放和故障注入](docs/exposure.md)分开定位。 |
| 每张都有独立曝光吗？ | [20 张时标、码格和缓冲记录](docs/c30-v11.md)互相印证。另保留 [v10.2 五帧状态机](docs/architecture.md)。 |
| 能否更快保存？ | 先看[机身逐项耗时和电脑缩略图实验](docs/c30-timing.md)，再看 [EXPEED 6 管线](docs/pipeline.md)与 [Bayer 无损压缩研究](docs/bayer.md)。目前 C30 仍写无压缩 RAW。 |

<details>
<summary>上一组实机基线：v10.2 五帧</summary>

| v10.2 实测 · 4593 | 结果 |
| --- | --- |
| 采集 | A 到 E 共 133.334 ms，四个间隔对应 29.99991 fps |
| 光学变化 | 屏幕码 6076 → 6078 → 6080 → 6082 → 6084 |
| 文件 | 5600 × 3728 RGGB，默认裁切与主预览均为 5568 × 3712 |
| 像素核对 | TIFF 解包与 LibRaw 共 104,384,000 个采样零差异；A 另与原厂同帧逐像素一致 |
| 保存 | 五张共 193,702,144 B；A、E 文件修改时间相差约 82 秒 |

</details>

## 先复核数据

使用 Python 3.10+，在仓库根目录运行。只用标准库，无需相机、固件或照片。

```sh
python tools/check_evidence.py
python tools/c30_timing.py
python tools/buffer_map.py
```

第一条复算节拍、光学码、曝光行数、文件大小、模型、故障记录和三轮双 JPEG 实测；第二条输出 20 张逐阶段耗时（毫秒）；第三条核对 21 个 RAW 槽位、19 次提交和单条 JPEG 工作区。重新解码和测试缩略图需要自备同组文件。

- [开发与复现](docs/development.md) · [采集状态、文件格式和错误码](docs/architecture.md)
- [数据字典](data/README.md) · [C30 源码](c30/) · [JPEG Bench](bench/) · [EXPEED 6 回放](expeed6/)
- [版本记录](CHANGELOG.md) · [参与贡献](CONTRIBUTING.md) · [风险报告](SECURITY.md)

实验代码可能导致死机或丢片。仓库只提供研究源码、脱敏记录和时标图，不提供可安装补丁、固件或原片。

独立研究项目，与 Nikon 和 Wonder Lantern 官方无隶属关系。原创部分采用 [MIT](LICENSE)；外部框架、菜单等组件另有条款，见[第三方声明](THIRD_PARTY_NOTICES.md)。
