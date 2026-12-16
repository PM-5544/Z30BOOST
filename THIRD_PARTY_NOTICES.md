# 来源与许可范围

[MIT License](LICENSE) 适用于 Z30BOOST 的原创代码与文档。固件、第三方软件、商标和外部资源各自保留原有权利。本项目独立开发，未获 Nikon 或 Wonder Lantern 官方背书。

## Wonder Lantern Z30

构建和回放依赖 [Wonder Lantern Z30 · 8084ccc](https://github.com/WonderLantern/wonder-lantern-z30/tree/8084ccc0947abcbf7df30c7adcb9685ca7b4f7fc)。本仓库通过外部工作目录导入其菜单、汇编、加载器和原生回放接口，未打包该项目源码、字形资源、驻留镜像或组合补丁。

- Copyright (c) 2026 Wonder Lantern Z30 contributors. [上游 MIT 文本](licenses/Wonder-Lantern-MIT.txt)
- Copyright © 2026 Wonder Lantern contributors. [Wonder Lantern Community License](licenses/Wonder-Lantern-Community.txt)
- 固定提交的 [THIRD_PARTY_NOTICES.md](https://github.com/WonderLantern/wonder-lantern-z30/blob/8084ccc0947abcbf7df30c7adcb9685ca7b4f7fc/THIRD_PARTY_NOTICES.md) 比顶层 LICENSE 的概述列出更多例外，包括本项目导入的菜单框架、槽位、文本、UI 与 cmos_dump。Community License 限制收费分发，并要求公开分发的修改版提供相同许可下的源代码。分发含这些组件的组合产物前，须核对上游逐文件声明、字形及其余第三方条款。不得将组合产物统一标作 MIT。

## 数据与工具

- 原厂 EG、加载器及照片由研究者自行准备。源码包含机型专用地址和短指令匹配值，供版本校验与离线研究。数据目录提供测量统计，不附固件或相机原片。
- [二十帧时标图](docs/images/optical-20.jpg)为本次获准公开的实拍局部合图。其余原片、预览和完整日志不分发。[JPEG 头部常量](c30/v11/jpeg_header.h)来自本次硬件试验输出，只含表与几何等控制信息，不含图像扫描数据。
- Bayer 预测关系参考 [LibRaw Nikon 解码实现](https://github.com/LibRaw/LibRaw/blob/master/src/decoders/decoders_dcraw.cpp)；条带重建使用本项目的 Python 实现。JPEG 采样解释参考 [libjpeg-turbo 文档](https://github.com/libjpeg-turbo/libjpeg-turbo/blob/main/doc/libjpeg.txt)。
- [Python 依赖](requirements.txt)、GNU Arm Embedded 工具链及历史实验使用的 QEMU、ExifTool 均不随本仓库分发。
