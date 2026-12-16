# 证据索引

记录来自不同会话。帧名 A–E 或 A–T 只在同一组内有效；WB011 和 WB020 的 owner 仅在各自会话内标识作业。时间默认 ms，长度为 B，MB 和 GB 按十进制。地址为研究中的固件虚拟地址。

| 文件 | 数据来源 | 能复核什么 |
| --- | --- | --- |
| [c30-v11.json](c30-v11.json) | 4594 组，v11.0 实机 | 20 帧计数器、光学读数、曝光、保存打点及单条硬编回执 |
| [preview-host.json](preview-host.json) | 4594 的 B–T，电脑实测 | 缩略图、三档 JPEG、临时文件写入及同步，单位 ns，不能换算成相机时间 |
| [c30-v111.json](c30-v111.json) | v11.1 离线模型 | 逐张大小、551 条长度、故障终态、单条替换及 B 主图加权指令数 |
| [c30.json](c30.json) | v10 两组、v10.1 对照与失败组、v10.2 首组 | 48 MHz 原始 tick、预览尺寸、光学码、峰值与触顶数、A 对照和五张文件的统计。`error_replay` 是故障注入 |
| [exposure.json](exposure.json) | Unicorn 快门回放 | `standard`、`fixed` 均为 [周期 A0, 快门 B8, 细调 BC]；每档保留一组相等性验证后的结果 |
| [faults.json](faults.json) | v10.2 ARM 代码，模拟 RTOS 及文件接口 | 29 个保护用例的最终状态；`freed` 只计测试模型分配 |
| [strips.json](strips.json) | v8.1 四组五帧 | A 比较重建字节与原厂条带；B–E 只统计主机算法位数，按帧向上取整 |
| [budget.json](budget.json) | 四组存储模型与历史 245 张 NEF 头字段 | `headers` 顺序见 `columns`；按位深分组。`copy_ms` 是停拍后 A 快照，非编码时间 |
| [jpeg-body.json](jpeg-body.json) | WB011 · 84 张 JPEG Normal | `main_ms` 是主图入口到回调，`main` 为主码流字节数；文件标识已替换。`seq` 为日志事件顺序 |
| [feedback.json](feedback.json) | WB011 离线分类 | `retry_candidate` 表示符合两轮解释，首轮长度由模型反推 |
| [vpu-body.json](vpu-body.json) | WB020 · 13 代交接 | `wait` 是外层软件等待，`launches` 为等待窗内前端命令序号 |

`LibRaw_vs_LE_DMA_mismatch: null` 表示没有独立的同帧 DMA 副本。零差异只适用于实际执行的比较。`windows_v101_replay` 来自电脑重封装样本，和 v10.2 的机内文件分列。

## 缓冲区与编码工作区

[buffers-4594.json](buffers-4594.json) 从 v11.0 的 C3T000 与 VRP000 提取，和 [c30-v11.json](c30-v11.json) 属于同一组。地址用十六进制字符串，长度为 B，计数器为 48 MHz。仅包含运行时结构和时标，无图像载荷。

| 字段 | 关联方式 |
| --- | --- |
| `leases` | 事件 223，按 index 查 0–19 的 A–T 和 20 的 A_copy。handle 是对象，backing 指向像素 |
| `queue` | 事件 225，index 为 1–19；begin_tick 到 end_tick 为 CPU 提交，cpu_store_operands 表示四个地址操作数，不证明锁存 |
| `defer_ticks` | 事件 212，元素 0 为 A 的正常停止被延后，关联 queue 中的 B；最后一个是 S → T |
| `jpeg` | 终态报告第 14–21、344–349 字（从零计），对应池余量、工作区、输入、输出与结果，见[编码字段表](../docs/encoding.md) |

[导出和复算](../docs/buffers.md)使用 Python 标准库。不要把本组地址写成分配常量。

## 二十帧数据字典

- `tick / notify / end`：TG87 边界、通知和期末候选的 48 MHz 计数。原始数字来自固化日志；`display_ms` 和 `display_frame` 来自[时标图](../docs/images/optical-20.jpg)。`green_DN` 是另一处 16 格的三行绿色 CFA 读数，已减黑电平。每行以 80、120、160、200、240 分别判位，暗为 1，最高位在左。
- `pool_units`：池 0 原厂 A 分配后、预留完成后、硬编前池 16 的余量。`start` 为各帧导出开始的 64 位计数。`low32` 依次为头部开始、主预览开始（A 为空）、头部完成、写数据完成、读数据完成。`pack_ticks` 为写与验两次重排累计时间。`probe.low32` 依次为输入准备开始与结束、缓存清理开始与结束、同步返回、后续缓存失效结束。见[明细表](../docs/c30-timing.md)。
- `preview-host` 的 offset 是缩略图字节偏移。thumb、small、medium、main 对应 160、640、1620、5568 像素宽；write 和 sync 仅计隔离的 RGB 载荷。每张各计一次。
- `band_bytes` 按 B–T 排列，每行 29 个独立 JPEG 长度，含各自的头和尾。`validation` 为电脑参考封装及解码；`cases` 记录模拟失败和成功分支；`cost` 只比较 B 主图部分 CPU 工作。

[复算脚本](../tools/check_evidence.py)只读取本目录。原片、完整日志、固件、开发机目录和设备序列号不随仓库分发。
