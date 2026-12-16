# Z30 C 1.20 开发者手册

[项目首页](../README.md) · [源代码](../c30/) · [实验数据字典](../data/README.md) · [开发环境](development.md)

## 从你手里的问题开始

| 要做什么 | 先读 | 可直接使用的材料 |
| --- | --- | --- |
| 让照片模式连续读出全尺寸 RAW | [电子快门：从单拍到 30 fps](electronic-shutter.md) | [A 到 T 的时序](../data/c30-v11.json) |
| 从内存还原 Bayer 原图、判断缓冲区是否重叠 | [RAW 句柄、内存池与缓存维护](buffers.md) | [21 个槽位与 19 次提交](../data/buffers-4594.json) · [导出 CSV](../tools/buffer_map.py) |
| 给硬件 JPEG 准备输入，核对输出和长度 | [Y/C 排列、编码字段、分条拼接](encoding.md) | [84 张 JPEG](../data/jpeg-body.json) · [故障对照](../data/c30-v111.json) |
| 估算无损压缩能多留几帧 | [Bayer 预测、码长与回退](bayer.md) | [逐帧码长](../data/strips.json) · [245 张历史条带](../data/budget.json) |
| 追踪 RAW 搬运、ISP 到 JPEG 的路径 | [RAW Transfer、MIPU、IIP、双路编码](pipeline.md) | [13 代等待](../data/vpu-body.json) · [量化反馈](../data/feedback.json) |
| 查 NEF 模糊、过曝或 RAW 错误 | [显示和裁切](preview.md) · [曝光和日志](exposure.md) | [实拍对照](../data/c30.json) · [快门扫描](../data/exposure.json) |
| 分析拍摄后相机在等什么 | [逐帧计时与缩略图](c30-timing.md) | [计时脚本](../tools/c30_timing.py) |

## 按工程版本阅读

- **v11.0 实机**：[二十帧的开发过程](c30-v11.md)。4594 是本手册的地址与时序实例。每次开机限一组。
- **v11.1 回放**：[分条编码](encoding.md)。整组 551 条来自模型。实机证据只有 v11.0 保存结束后的一条独立试验。
- **v10.2 实机**：[五帧架构与错误码](architecture.md)。此版的文件名、日志容量及部分状态码只适用于五帧路径。

**如何读证据**：实机记录能说明当次观察到了什么；指令回放能说明给定输入下固件走哪个分支；排队模型用于估算资源需求。不同会话的时间不能直接相加。运行时地址只用于读懂记录，迁移时要重新获取。
