# JPEG Bench 开发与复现

[实机数据与设计结论](../docs/jpeg-bench.md) · [上游 MIPU](../docs/mipu.md) · [许可与外部依赖](../THIRD_PARTY_NOTICES.md)

这里的 **Bench v1.2** 是独立、一次性的测量程序。**C30 v11.2** 是另一条拍摄分支。Bench 从两个已准备好的 Y/C 输入开始，不启动拍摄，不接管原厂 MIPU 工作区。各版是实机用过的独立 C 源码快照，构建器共享菜单、编译及版本检查。历史补丁和原始测试数据不随仓库分发。

|目录|输入文件|输出前缀|主要实验|只读解析|
|---|---|---|---|---|
|[v10](v10/bench.c)|E6S0、E6S1，5568×128|E6|固定表，主副单独及成对运行|[review](v10/review.py)|
|[v11](v11/bench.c)|F6S0、F6S1，5568×3712|F6|Normal 冷启动、两张连续与 1:1|[review](v11/review.py)|
|[v12](v12/bench.c)|复用 F6S0、F6S1|W6|匹配、错配及 3:1，18 个请求|[review](v12/review.py)|

## 没有机身或私有素材

在仓库根目录运行。标准库即可，不会生成装机文件。

~~~sh
python tools/bench_evidence.py
python tools/yc_queue.py --period 104.333 56.938 33.333
~~~

## 本地构建和 ARM 回放

需要 [开发环境](../docs/development.md) 中的 Z30_EG、Z30_WL、Z30_RESIDENT、固定工具链及 Python 依赖。不设样本参数时沿用历史输入的校验值，只用于复核历史版本。v10 还依赖原有机内参考输出的 CRC。程序只写入本地 bench/build/版本/，再次构建会更新该目录。

~~~sh
python bench/build.py v10
python bench/build.py v11
python bench/build.py v12
~~~

实机归档的三个构建分别为 22,352、22,792、24,668 B。不同工具链可能改变结果，长度不能代替身份检查。

### 使用自备图像

选两张内容明显不同的 5568×3712 横向照片。输入要先按需要完成白平衡、显影和裁切。工具不做旋转或插值。Y 连续存储 20,668,416 B，紧随等长色度平面，每行每相邻两列取 Cb、Cr 平均，交错存放；每文件 41,336,832 B。

~~~sh
python bench/prepare.py /photos/A.jpg /photos/B.jpg /samples/pair
python bench/build.py v12 --samples /samples/pair
python bench/v12/replay.py /samples/pair
~~~

[prepare.py](prepare.py) 要求新建目标目录。自备输入的 CRC 由构建器写入本地 inputs.h 与 build-report.json；只有 v11、v12 接受自备样本。自定义构建与实机归档有区别，应保留自己的报告。不要将私人图像、输出或本地构建放进 Git。

[replay.py](v12/replay.py) 运行编译出的 ARM 代码、原厂构造与两路同步服务。锁、任务调度、分配、缓存、IRQ、文件和像素输出由夹具控制，主机按实际量化表编码，双路案例让副路先返回。14 个场景包括单路、双路、错误输入、旧文件、保护区、重叠、超时、源变化与降级。只对历史输入要求原来的尝试次数；若新场景超出任何一次请求的模拟容量，将停止测试，不要调大限制来掩盖溢出。结果写入 bench/build/v12/tests.json。回放不能证明机内安全性、速度或认定用户素材适用于机身。

## 解析已有归档

在电脑上的只读副本操作，文件保留在同一 Z30 目录。历史样本省略 --report。v10 直接使用其目录下的解析器。每次用与实验对应的版本。

~~~sh
python bench/v12/review.py /archive/Z30 --report bench/build/v12/build-report.json
~~~

W6 完整组应有 W6P0～8.BIN（各 3,212 B）、W6J0～7.JPG、F6S0/1.BIN。P0 记录池和设备，P1 是输入就绪，P2/3 是主副冷启动，P4 是四张主路，P5/6 是两组分流，P7 是错配，P8 是最终审计。每个 P 文件包含到该阶段的累计数据。缺终态时可以读已完成阶段，程序会标出 incomplete 并返回非零。仅主路模式有 8 个请求，跳过 P3/5/6 和 J4/5。资源不足降级时会明确标出缺少双路数据。

|JPEG 文件后缀|保留内容|
|---|---|
|0、1|主路无历史 A、B|
|2、3|主路匹配 A、B|
|4、5|副路匹配 B、A|
|6、7|主路错配 A、B|

解析器按已知样本检查亮度归属、色度误差、源 CRC、租约与输出边界。两个场景若亮度相似，亮度判别可能无效，需要进一步检查像素。CRC 只能检查一致性，不能用作 DMA 已退出的证据。

## 机身边界

仅覆盖 Nikon Z30 C 1.20 和指定 Wonder Lantern 驻留版本。实验代码可能使相机死机、丢失文件或触发重启。W6 完整模式要求池 16 初始余量为 80 个单元，使用 68 个；输入各 12 个单元，冷、匹配、错配每份输出分别 3、2、4 个单元。独立工作区持有到关机，不能在原厂拍摄、录像、回放或传输期间复用。失败后不要重复提交或清除旧记录，不在写入中断电。对不可恢复的风险请遵循[风险报告流程](../SECURITY.md)。
