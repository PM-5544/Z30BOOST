# 证据索引

记录来自不同会话。帧名 A–E 只在同一组内有效；WB011 和 WB020 的 owner 仅在各自会话内标识作业。时间默认 ms，长度为 B，MB 和 GB 按十进制。地址为研究中的固件虚拟地址。

| 文件 | 数据来源 | 能复核什么 |
| --- | --- | --- |
| [c30.json](c30.json) | v10 两组、v10.1 对照与失败组、v10.2 首组 | 48 MHz 原始 tick、预览尺寸、光学码、峰值与触顶数、A 对照和五张文件的统计。`error_replay` 是故障注入 |
| [exposure.json](exposure.json) | Unicorn 快门回放 | `standard`、`fixed` 均为 [周期 A0, 快门 B8, 细调 BC]；每档保留一组相等性验证后的结果 |
| [faults.json](faults.json) | v10.2 ARM 代码，模拟 RTOS 及文件接口 | 29 个保护用例的最终状态；`freed` 只计测试模型分配 |
| [strips.json](strips.json) | v8.1 四组五帧 | A 比较重建字节与原厂条带；B–E 只统计主机算法位数，按帧向上取整 |
| [budget.json](budget.json) | 四组存储模型与历史 245 张 NEF 头字段 | `headers` 顺序见 `columns`；按位深分组。`copy_ms` 是停拍后 A 快照，非编码时间 |
| [jpeg-body.json](jpeg-body.json) | WB011 · 84 张 JPEG Normal | `main_ms` 是主图入口到回调，`main` 为主码流字节数；文件标识已替换。`seq` 为日志事件顺序 |
| [feedback.json](feedback.json) | WB011 离线分类 | `retry_candidate` 表示符合两轮解释，首轮长度由模型反推 |
| [vpu-body.json](vpu-body.json) | WB020 · 13 代交接 | `wait` 是外层软件等待，`launches` 为等待窗内前端命令序号 |

`LibRaw_vs_LE_DMA_mismatch: null` 表示没有独立的同帧 DMA 副本。零差异只适用于实际执行的比较。`windows_v101_replay` 来自电脑重封装样本，和 v10.2 的机内文件分列。

[复算脚本](../tools/check_evidence.py)只读取本目录。原片、完整日志、固件、开发机目录和设备序列号不随仓库分发。
