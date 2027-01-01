# 第三方来源、开源协议与致谢声明（Third-Party Notices & Acknowledgments）

**[MIT License](LICENSE)** 仅适用于 **Z30BOOST 独立原创**的源码、脚本与文档。所有第三方项目、外部依赖框架、固件、商标、公开测试数据与工具各自保留原有版权与许可条款。

本项目为独立研究仓库，**与 Nikon 及 Wonder Lantern 官方无隶属关系，未获二者背书**。仓库仅托管研究源码、脱敏遥测数据与光学验证拼图，**不分发任何原厂固件镜像、可安装补丁包（`WL.PATCH` / `TEST.PAT`）、第三方源码副本或相机原片**。

---

## 一、直接外部构建与调试依赖（未随本仓库打包）

以下项目属于本仓库研究代码在本地构建、加载、仿真或联调时的外部依赖。本仓库仅通过外部工作目录、公开 ABI 或协议交互，**未直接打包其源码、字形资源、驻留加载器或组合二进制补丁**。

### 1. Wonder Lantern Z30（含 v0.5.0、v0.9.0 与 PR #153 USB 远程测试协议）

- **项目地址**：<https://github.com/WonderLantern/wonder-lantern-z30>
- **历史引用基线**：
  - `8084ccc0947abcbf7df30c7adcb9685ca7b4f7fc`（C30 v10–v11 阶段菜单、加载器与回放接口）
  - v0.9.0 / Loader v2.5（C20 v89–v97 阶段驻留框架与菜单槽位）
  - [PR #153](https://github.com/WonderLantern/wonder-lantern-z30/pull/153)（USB 自动化闭环测试协议 `0x9FF0` / `0x9FFC` / `0x9FFD`、`TEST.PAT` 与 `wpd_bridge` 调试链路思路）
- **版权声明**：
  - `Copyright (c) 2026 Wonder Lantern Z30 contributors`
  - `Copyright © 2026 Wonder Lantern contributors`
- **开源协议**：
  - **Wonder Lantern Community License 2.0 (`WLCL 2.0`, `LicenseRef-Wonder-Lantern-Community-2.0`)** — 项目现行默认许可，完整文本已保留于 [`licenses/Wonder-Lantern-Community-2.0.txt`](licenses/Wonder-Lantern-Community-2.0.txt)
  - 历史遗留授权文本同时保留于 [`licenses/Wonder-Lantern-Community.txt`](licenses/Wonder-Lantern-Community.txt)（旧版 Community License）与 [`licenses/Wonder-Lantern-MIT.txt`](licenses/Wonder-Lantern-MIT.txt)（早期 MIT 文本）
- **必须遵守的合规要求**：
  1. **不得将基于 Wonder Lantern Z30 组合构建出的产物（如本地编译得到的 `WL.PATCH`）统一标作 MIT**；组合产物整体须遵循 WLCL 2.0 及上游 `THIRD_PARTY_NOTICES.md` 的逐文件条款。
  2. **免费分发与同协议开源**：WLCL 2.0 要求相关作品及其公开分发的修改版必须**免费分发**，并提供匹配的可编辑源代码。
  3. **显著署名与贡献边界**：公开衍生或依赖项目须在醒目位置标注上游链接、声明非官方性质，并清晰区分继承自上游的能力（加载器、菜单框架、构建器、USB 远程测试基座）与本项目原创研究（电子快门解锁、双核 MIPU / JPEG FIFO / 零漂移 16 Hz 闪框实时取景 / 菜单安全 / 极速写卡）。

### 2. Wonder Lantern `z30-qemu`

- **项目地址**：<https://github.com/WonderLantern/z30-qemu>
- **开源协议**：上游 QEMU 采用 **GPL-2.0-only**（部分组件适用各自兼容许可），Wonder Lantern 机型覆盖层遵循上游仓库条款。
- **使用范围**：仅在开发早期作为本机离线仿真与菜单/虚拟 SD 回归验证环境使用；**未随本仓库打包任何 QEMU 源码或二进制**。

---

## 二、只读对照研究与开源社区参考（零代码复制）

在方案调研、架构对比与排障验证过程中，我们以**只读查阅文档、技术原理或公开测试数据**的方式参考了以下开源项目与社区资料。以下项目均**零代码导入或衍生**，仅在此按开源社区共识规范如实标注与致谢：

| 项目 / 来源 | 许可协议 | 版权 / 作者 | 参考内容与边界说明 |
| --- | --- | --- | --- |
| [WonderLantern/wonder-lantern-z5](https://github.com/WonderLantern/wonder-lantern-z5) | **MIT License** | `Copyright (c) 2026 Z5 Extensions contributors` | 仅对照阅读 `BURST_SPEED.md`（验证 Z5 清除 LV 掩码方案会锁死 AF/AE 且不适用于 Z30），**零代码复制**。 |
| [JKWTCN/z7ii-extensions](https://github.com/JKWTCN/z7ii-extensions) | **MIT License** | `Copyright (c) 2026 JKWTCN` | 仅对照阅读 `pre_capture` 架构与接口思路，**零代码复制**。 |
| [XinmiaoZhao/NikonFirmwarePatch](https://github.com/XinmiaoZhao/NikonFirmwarePatch) | **GPL-3.0-only** | `Copyright (C) 2026 Xinmiao Zhao and contributors` | 仅作 Z8 C 3.11（AArch64）跨机型固件架构对照阅读，**零代码导入、零衍生**（保持本仓库 MIT 许可纯净）。 |
| [A2Sumie/NijiN](https://github.com/A2Sumie/NijiN) | **GPL-3.0** | A2Sumie & contributors | 仅作 Z8 固件逆向方法交叉对照阅读，**零代码导入、零衍生**。 |
| [youyli03/z5mod](https://github.com/youyli03/z5mod) · [WonderLantern/nikon-fw-key-tool](https://github.com/WonderLantern/nikon-fw-key-tool) | 各自上游许可 | 原项目作者与贡献者 | 早期尼康固件扩展生态与加载器调研参考，**零代码复制**。 |
| [horshack-dpreview/RollingShutter](https://github.com/horshack-dpreview/RollingShutter) | 公开测试数据 | Horshack (DPReview 社区) | 参考其公开的 Z30 卷帘快门光学实测（区分 12-bit RAW/JPEG ~25 ms 与 14-bit RAW ~46 ms），确立全窗 12-bit 路线。 |
| [LibRaw](https://github.com/LibRaw/LibRaw) | **LGPL-2.1 / CDDL** | LibRaw LLC & contributors | 参考 Nikon Bayer 预测解码算法说明（`decoders_dcraw.cpp`）；本仓库条带分析使用独立 Python 实现，**零代码复制**。 |
| [libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo) | **BSD / IJG / zlib** | libjpeg-turbo contributors | 参考 `libjpeg.txt` 中的 4:2:2 / YCbCr 采样与量化规范解释，**零代码复制**。 |

---

## 三、数据、工具链与非分发声明

- **原厂固件与测试素材**：原厂 Nikon Z30 C 1.20 固件镜像（`EG209020.BIN`）、驻留加载器及测试原片均须由研究者自行合法准备。本仓库源码仅保留机型专用的固件地址符号与极短指令指纹校验值，供版本匹配与离线研究使用。
- **公开验证素材**：[C30 20 帧光学时标图](docs/images/optical-20.jpg) 与 [C20 42 帧光学时标图](docs/images/optical-c20-42.jpg) 为研究者自拍并脱敏裁剪的屏幕时标合图；[`c30/v11/jpeg_header.h`](c30/v11/jpeg_header.h) 仅包含量化表与几何控制头常量，不含任何图像扫描数据。
- **外部工具链**：[Python 依赖](requirements.txt)、GNU Arm Embedded 工具链（`arm-none-eabi-gcc`）、Unicorn Engine、QEMU 与 ExifTool 等均不随本仓库分发，请按各自上游许可自行安装。
