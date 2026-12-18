# 离线开发与复现

从仓库根目录执行。先选需要的层级；只有构建和原厂指令回放需要外部固件。所有命令均面向电脑上的工作副本。不要把存储卡挂载点设为输出目录。

## 1 · 复算公开数据

```sh
python tools/check_evidence.py
python tools/c30_timing.py
```

Python 3.10+，不需要第三方包。预期得到五帧 29.99991 fps、二十帧 29.99981 fps、实机导出 395.124664 s、四组节省 21.85%–39.00%、历史中位节省 4.35%、WB011 同速双路历史假设 30.25 fps。后续三组 JPEG Bench 实测为非对称服务，W6 四任务 3:1 两组合计 25.687 fps。脚本会保留失败组的检查，拒绝 `python -O`。详见[数据字典](../data/README.md)。

可单独运行 <code>python tools/bench_evidence.py</code> 和 <code>python tools/yc_queue.py</code>。前者重建 H+、4820 及三个台架批次，后者按指定供图周期模拟两块与三块 Y/C 区别。自备照片生成输入、构建实验及故障注入见 [Bench 指南](../bench/README.md)。

## 2 · 自备实拍副本

### C30 v11.0、v11.2 实机与 v11.1 完整组

在电脑上另存同一组的原厂 A、C3T、FTA 至 FTT 和 V 系列检查点。用 NumPy 和 rawpy 执行下列只读验证，示例为 v11.0：

```sh
python c30/review.py /samples/Z30 /samples/DCIM/100NZ_30/DSC_4594.NEF --group 000
```

[review.py](../c30/review.py) 按 C3T 中的构建号选择布局，用 DCF 回执核对 A。检查点用长度、CRC、组号、构建号、C3T 校验字段和 DCF 键关联。VAP、VCP、VDP、VEP、VFP 对应 1、5、10、15、20 张。VBP 为首次硬编提交前，v11.0 已保存 20 张，v11.1 仅保存 A。VRP 为终态；VXP 表示中断。v11.0 的完整组还需要 VYP、VJP 单条输入和结果。v11.1 检查 551 次提交与完成，或首次提交前整组回退软件。此入口只接受完整组；失败组先用 DECODER.py 检查日志。尚无 v11.1 的实机完整组。

v11.2 使用相同的 VYP、VJP 单条检查，机内新增了四个 MIPU 任务事件和两个中断入口。对 4820 归档运行：

~~~sh
python c30/review.py /samples/Z30 /samples/DCIM/100NZ_30/DSC_4820.NEF --group 000
python c30/mipu.py /samples/Z30/C3T000.BIN
~~~

若缺少阶段、日志有丢失或 ID 无法配对，先看 notes，不从缺失事件推断空闲。持续配置流见 [MIPU 指南](mipu.md)。

**在 Linux 或 WSL 单独复测缩略图**：需 Python 3.10+ 和 GCC，使用可信的 v11.0 归档副本。在仓库根目录执行：

```sh
python3 -B tools/preview_bench.py /samples/Z30 /samples/DCIM/100NZ_30/DSC_4594.NEF --group 000
```

程序在临时目录编译 [C 计时器](../tools/preview_bench.c)，用实际 B–T 底片反排输入并调用同一份头部生成代码。只有前缀逐字节匹配、独立临时文件写入同步及读回通过才输出 JSON，时间为 ns。临时目录需允许加载本地共享库；不要将 TMPDIR 指向相机或存储卡。参阅[各阶段计时定义](c30-timing.md)。

### v10.2 五帧

可只安装 NumPy、rawpy。下面的路径为示例；先将同一组的 C3T、五张 F5 和原厂 A 复制到仓库外。组号对应 C3T 与 F5 文件名中的三位数字。

```sh
python c30/DECODER.py /samples/Z30/C3T000.BIN
python c30/review.py /samples/Z30 /samples/DCIM/100NZ_30/DSC_4593.NEF --group 000
```

[review.py](../c30/review.py) 只读核对构建号、DCF 回执、快门见证、期末和 ACK 顺序、条带范围、裁切及独立 TIFF/LibRaw 解码，输出节拍、峰值和触顶数。它拒绝日志缺失和重复底片。全尺寸预览在原始研究中还做了 JPEG 解码和 Windows 对照；本工具不替代显示兼容性、光学码或对焦测试。

## 3 · 重放 EXPEED 6 指令

建议使用独立虚拟环境，按需安装 [requirements.txt](../requirements.txt)。本次复核环境为 Python 3.12、Unicorn 2.1.4、Capstone 5.0.7、Keystone 0.9.2、NumPy 2.2.5、Pillow 11.3.0，RAW 解码用 rawpy 0.28.0 / LibRaw 0.22.2。先在仓库外准备：

| 环境变量（绝对路径） | 输入 | 用途 |
| --- | --- | --- |
| `Z30_EG` | 自备 Z30 C 1.20 原厂 EG209020.BIN，33,939,514 B | 指令回放、条带码表、构建 |
| `Z30_WL` | [Wonder Lantern 固定提交](https://github.com/WonderLantern/wonder-lantern-z30/tree/8084ccc0947abcbf7df30c7adcb9685ca7b4f7fc) 的干净 Git 工作目录，保留 src、tools 和 tests | 管线夹具、构建和 C30 回放 |
| `Z30_SAMPLES` | v8.1 归档根；下含 body-v81-01 至 body-v81-04 | 仅条带重建 |
| `Z30_RESIDENT` | 自备匹配的驻留加载器目录，含 EG209020.BIN 和 EG209020.json；ID `0x67f308e7`，init ABI 1 | 仅 C30 打包与 ARM 测试 |
| `Z30_TEST_A` | v8.1 第四组的原厂 DSC_4584.NEF | 仅 29 个故障用例，含固定元数据偏移 |

原厂 EG 和驻留加载器同名，放在不同目录。构建器校验原厂、加载器和上游提交；不匹配就停止。上游资源或指定实验样本缺失时，可以独立运行第 1 层。

```sh
python expeed6/replay.py
python expeed6/pipeline/transfer.py
python expeed6/pipeline/checks.py
python expeed6/pipeline/dual.py
python expeed6/pipeline/model.py
```

第一条只需原厂 EG 和 Python 依赖；后续回放从 WB011 脱敏记录读取地址和长度。先由 `checks.py` 生成 route.json，再运行 `model.py`。输出保存在 `expeed6/out/`，不会覆盖 data。分别检查 12 个 RAW 配置、14 个搬运场景、量化反馈与中间图路由、两路乱序和旧长度负控、全高色度及排队模型。设备状态和 IRQ 由夹具注入。

可选：`python expeed6/strips.py` 读取 EG 和 v8.1 存档。每组含 F5A 至 F5E 加三位组号和 .RAW 后缀，配对文件依次为 DSC_4580、4581、4582、4584 的 NEF。A 重建完整比特流，B–E 仅统计位数。其余场景须自行调整输入配对，勿按相邻文件号推断。

## 4 · C30 构建与回归

需要 Git、Bash、GNU Arm Embedded GCC 与 binutils。本次使用 Windows Python + WSL 内的 arm-none-eabi-gcc 10.3.1；Linux 可直接使用 PATH 中的工具链。保持 `.sh` 为 LF。不要关闭 Python 断言。使用上表的 `Z30_WL`、`Z30_EG` 和 `Z30_RESIDENT`。在同一工作副本中按顺序构建，同版本再次构建会更新输出。

### v11 · 二十帧

```sh
python c30/build.py --version v11.0
python c30/build.py --version v11.1
python c30/build.py --version v11.2
```

| 选项 | C3T 构建号 | 本次构建 | 预览路径 |
| :-- | :-- | --: | :-- |
| v11.0 | `0x20261240` | 55,520 B | 软件生成，保存完成后做一次硬编试验 |
| v11.1 | `0x20261241` | 57,972 B | 后 19 张主预览逐条硬编，机身未测 |
| v11.2 | <code>0x20261252</code> | 56,792 B | 软件预览、单条试验、MIPU 跟踪 |

[构建入口](../c30/build.py)为三个版本选择相同的 20 帧布局和曝光检查，`C30_STRIPES` 区分后端，`C30_MIPU` 仅在 v11.2 启用。中间文件位于 `c30/v11/build/`，各版结果位于 `c30/v11/output/<版本>/candidate/`。本次三个版本构建与各自研究归档逐字节一致。公开脚本可复算[验证数据](../data/c30-v111.json)，不包含用于生成全部 ARM、QEMU 和设备故障记录的私有夹具。

### v10 · 五帧

本地输出位于 `c30/build/` 和 `c30/v10.x/`。以下回放脚本限定于五帧布局。

```sh
python c30/build.py --control
python c30/verify_exposure_v102.py
python c30/verify_capture_c30.py --exposure-fix
python c30/verify_capture_c30.py
python c30/replay_error.py
```

- 默认 `python c30/build.py` 只构建 v10.2；`--control` 额外构建已知过曝的 v10.1，仅用于回放。两版在本次环境中分别为 48,484 B 和 47,676 B，均与对应实拍存档逐字节相同。大小相同不足以确认版本。
- 快门回放用 WB015 的三个时序参数，22 档 × 4 初值，另有关闭路径和拒绝对照。采集检查带 `--exposure-fix` 跑 v10.2 的 280 个指令窗口，省略时跑 v10.1 的 288 个窗口。先生成 v10.1 就绪快照，再重放一次日志竞争；预期状态 24，对照停在模拟分配器的 23。
- 有指定 `Z30_TEST_A` 且 v10.2 采集检查通过后，可执行 `python c30/verify_c30_faults.py --exposure-fix`。内存文件系统中模拟写入失败等 29 个场景，不能用任意 NEF 替换该夹具。
- 本仓库不含旧版私有 QEMU 镜像或完整 RTOS 仿真。v10.1 的全量虚拟卡回读与 v10.2 的缺回执测试属于[历史验证记录](exposure.md)，不能互换。硬件吞吐、传感器积分和缓冲安全释放需要独立的实机证据。

## 复核下一次实验

固定构图、照明、焦距、光圈、快门和 ISO，先后比较普通静帧、C30 原厂 A 与扩展 A；另用光学码核对 A–E 或 A–T。记录构建号、DCF 关联、日志丢失、原始 tick、保存及回读终点。发现错误先保留已写文件与日志，停止继续提交。禁止用菜单成功提示替代文件核对。
