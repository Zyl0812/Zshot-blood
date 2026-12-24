<div align="center">

<img src="assets/logo/LOGO.png" width="120" alt="Zshot-blood Logo">

# Zshot-blood

**Zshot 的 [Blood](https://github.com/anomalyco/blood) 原生重写版（Windows 10/11 x64）**

主程序 **`1.25 MB`** · 4K HDR 热呼出覆盖层 **`7.8 ms`** · 压测私有内存 **`162 MiB`**

[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-0078D6?style=flat-square&logo=windows)](../../releases)
[![Language](https://img.shields.io/badge/language-Blood%20v0.0.21-E0242B?style=flat-square)](https://github.com/anomalyco/blood)

[原版仓库（Rust）](https://github.com/Zyl0812/Zshot) · [与 GPUI 版对比](#与-gpui-版的性能体积与内存对比) · [设计还是语言](#提升来自设计还是语言) · [架构差异](#核心架构差异为什么更小更快) · [构建与运行](#构建与运行)

</div>

---

> **完整功能说明、快捷键与使用指南请移步原版仓库：[Zyl0812/Zshot](https://github.com/Zyl0812/Zshot)**。
>
> `Zshot-blood` 是 [Zyl0812/Zshot](https://github.com/Zyl0812/Zshot) 的 **Blood 原生重写版**，在保持 1:1 功能对齐（单 HWND 冻结覆盖层、HDR scRGB 色调映射、窗口自动吸附、5 种标注工具与 CJK IME 输入、PixPin 风格可拼接/可标注贴图、最高 16,384 px 滚动长截图、离线 PP-OCRv6 Small/Tiny 文字识别、OpenAI 兼容流式翻译与 `PasswordVault` 密钥存储、4 页独立设置窗）的前提下，彻底去除了 GPUI 与静态 ONNX Runtime/DirectML 依赖，专注于极致体积、更低延迟与更低内存占用。
>
> 原版从 [v0.4.0](https://github.com/Zyl0812/Zshot/releases/tag/v0.4.0) 起也改用了这套设计，仍以 Rust 发布。下文的「GPUI 版」指 v0.3.x。

---

## 与 GPUI 版的性能、体积与内存对比

以下数据在同一台无负载的 Windows 11 4K HDR 工作站（`3840×2160` @ 240 Hz，Ryzen 7 9850X3D，RTX 5090，隔离 `LOCALAPPDATA`）上实测得到，对比对象是原版 v0.3.x（Rust / GPUI）。**这些差距来自整套架构重写，不等于 Blood 与 Rust 的语言差距**，两者的拆分见[下一节](#提升来自设计还是语言)。

| 指标 | GPUI 版（Rust，v0.3.x） | Blood 原生版（`Zshot-blood`） | 差距 |
| --- | ---: | ---: | --- |
| **主程序 `Zshot.exe`（含多分辨率图标）** | `28.34 MB`（`28,338,688 B`） | **`1.25 MB`**（`1,247,744 B`） | **缩小 `22.7×`**；GPUI 版内含约 `19.9 MB` 静态链接的 ONNX Runtime，两边都计入时约 `2.4×` |
| **运行时 DLL** | `18.53 MB`（`DirectML.dll`，实际未启用） | **`10.76 MB`**（官方 CPU 版 `onnxruntime.dll`，按需懒加载） | **缩小 `1.72×`（`-41.9%`）** |
| **代码 + 运行时 DLL 小计** | `46.87 MB` | **`12.01 MB`** | **缩小 `3.90×`（`-74.4%`）** |
| **便携版未压缩体积（含全部 6 个模型）** | `84.40 MB` | **`49.55 MB`**（仅 Tiny 模型 `18.29 MB`） | **缩小 `1.70×`**（Tiny 版 **`4.61×`**） |
| **便携版 `.zip`（含全部 6 个模型）** | `51.87 MB` | **`37.13 MB`**（不含模型仅 `4.78 MB`） | **缩小 `1.40×`（`-28.4%`）** |
| **首次呼出覆盖层（`--bench-overlay --mode first`，4K HDR `T2→T7`）** | `p50=62 ms, p95=67 ms` | **`p50=17–19 ms, p95=18–21 ms`** | **提速 `3.26×–3.46×`** |
| **热呼出覆盖层（`--bench-overlay --mode warm`，4K HDR `T2→T7`）** | `p50=25–26 ms, p95=36–66 ms` | **`p50=7.8 ms, p95=8.2 ms`** | **p50 提速 `3.2×–3.3×`**，绘制内容不同，见说明 |
| **4K 热截屏 + 回读 + PNG 编码（`--bench-once`）** | 无对应测试 | **`p50=8.16 ms`**（最快 **`6.92 ms`**） | — |
| **4K HDR 冷截屏落盘（`--once-capture`，含约 `100 ms` D3D11 驱动冷初始化）** | `297.7 ms` | **`149.8 ms`**（驱动就绪后仅 `~25 ms`） | **提速 `1.99×`** |
| **4K 覆盖层循环压测内存（`--stress-overlay`）** | 10 轮 `647.2 MiB` Priv（峰值 `863.4 MiB`） | **100 轮 `162.0 → 162.4 MiB` Priv**（WS `58.2 → 58.9 MiB`） | **私有内存低 `4.0×`（峰值低 `5.3×`），100 轮增量 `+0.39 MiB`** |
| **离线 OCR `1200×600` 中英混排（Small / Tiny）** | 冷 `271.0 / 129.8 ms` | 冷 `299.5 / 143.7 ms`，**热 `182.6 / 79.8 ms`** | 60s 空闲自动卸载，空闲时 ORT 占用 `0 MB` |

> **说明**：`12.01 MB` 代码与运行时小计中，有 `10.76 MB`（`89.6%`）为微软官方预编译 CPU 版 `onnxruntime.dll`，主程序 `Zshot.exe` 自身仅 `1.25 MB`；日常常驻托盘与截图标注不会加载 `onnxruntime.dll`，仅在首次触发 OCR 时动态加载并在空闲 60 秒后自动释放。
>
> 覆盖层测试中，GPUI 版绘制真实界面，本仓库绘制模拟界面，且热呼出会先跑一轮不计时的预热，所以延迟差距会略微高估。

---

## 提升来自设计还是语言

为了区分两者，把本仓库的 Blood 代码机械翻译成了 Rust：设计和算法不变，C++ 层完全相同，不用第三方 crate。三版在同一台笔记本上对比（i7-12700H，32 GB，双屏共 `5240×1920`，Blood `0.0.21`，Rust `1.98.1`，取中位数），机器与上一节不同，绝对值不能互相比较：

| 指标 | GPUI 版（Rust） | 同设计 Rust 版 | Blood 版 |
| --- | ---: | ---: | ---: |
| 主程序体积（后两版未加图标，约 `0.1 MB`） | `28.32 MB` | **`0.64 MB`** | `1.15 MB` |
| 热呼出覆盖层 | `131 ms` | `37 ms` | `35 ms` |
| 完整自检（`--self-test`） | `172 ms` | `99 ms` | `99 ms` |
| 开关覆盖层 100 次后的私有内存 | `443 MiB` | `169 MiB` | `171 MiB` |
| 全量构建（含 C++，LTO） | `275 s`（只测 1 次） | **`7.9 s`** | `14.9 s` |
| 改底层代码后检查 | — | `0.50 s` | **`0.09 s`** |

- **体积、延迟和内存的提升几乎都来自设计**：去掉 GPUI、把 ONNX Runtime 移到外部 DLL、常驻 DXGI 捕获。同样的设计用 Rust 写，延迟和内存与 Blood 版相差不到 10%，体积更小。
- **Blood 的优势是底层改动后的反馈速度**：改 `core` 里一个函数体后检查全项目，比 Rust 快 5 倍以上；默认 release 模式的全量构建（不含 C++）也快约 1.4×（`2.65 s` 对 `3.66 s`）。
- **精简体积模式下 Blood 的计算更快**：8 项微基准平均用时少 27%；两边都用 `-O3` 加 LTO 时打平。
- **标准库更全**：JSON、压缩、SIMD 和并行任务自带，业务代码不用写 `unsafe`。

> 早期版本的 README 写过「冷启动提速 29×」和「构建提速 34.6×」，现已撤下：前者测到的是已有实例在运行时的提前退出，后者比较的是编译整个 GPUI 与编译一个专用程序，都不能说明语言快慢。

---

## 核心架构差异（为什么更小更快）

| 模块 | GPUI 版（Rust，v0.3.x） | Blood 原生版（`Zshot-blood`） |
| --- | --- | --- |
| **UI 与合成渲染** | 内嵌 `gpui` + `resvg` + `rustybuzz` + `taffy`（约 `6.9 MB`），运行时依赖 `d3dcompiler_47` 编译着色器 | 直连 **Win32 + DirectComposition（双 Visual 树）+ Direct2D1 + DirectWrite**，薄型零 STL C++20 FFI（`render_dcomp.cpp` `.text` 仅 `38.9 KB`），27 个内置矢量图标，无任何第三方 GUI 框架 |
| **屏幕捕获与 HDR** | 每次截屏启动 WinRT WGC 会话（热 `T2→T3` 约 `18 ms`） | **常驻热 DXGI Desktop Duplication**（`DuplicateOutput1` FP16 HDR / `DuplicateOutput` BGRA8 SDR，热 `T2→T3` 仅 `0.2–0.3 ms`）+ 预编译 SM 5.0 DXBC 着色器（`shaders_dxbc.h`），独占全屏 / 跨 GPU 自动回退 WinRT WGC |
| **PNG 编码** | 单线程 `png` crate（4K 约 `29 ms`） | 纯 Blood **AVX2/SIMD BGRA→RGB/RGBA Sub 过滤 + 多核分条并行 LZ77/Deflate**（`core.png_codec.encode_bgra_png_par` + `adler32_combine`，4K 仅 `5.6–7.9 ms`） |
| **离线 OCR 推理** | 静态链接 `libort_sys.rlib`（`19.91 MB`）并随包携带未启用的 `DirectML.dll`（`18.53 MB`） | **按需 `LoadLibraryW("onnxruntime.dll")`**（CPU 版 `10.76 MB`，零 `DirectML.dll` / `d3d12.dll`），DBNet 与 SVTR/CTC 前后处理以纯 Blood 实现，空闲 60s 自动卸载会话与内存池 |
| **网络与凭据** | WinHTTP + `windows` crate | 系统内置 **WinHTTP**（SSE 流式翻译 + 自动代理）+ 纯 COM ABI **WinRT `PasswordVault`**（`native_ai` `.text` 仅 `10.2 KB`） |
| **运行时依赖** | 静态 Rust/GPUI + `DirectML.dll` | 主程序**零** `msvcp140.dll`、**零** `DirectML.dll`、**零** `d3dcompiler_47.dll`、**零** `d3d12.dll`，仅依赖 Windows 系统库、UCRT 与 `VCRUNTIME140.dll`；OCR 用的 `onnxruntime.dll` 另需 VC++ 2015–2022 运行库 |

### 7 包工作区结构

```text
core/           配置、快捷键、几何、HDR/黑帧判定、性能统计、AVX2 并行 PNG 编解码
editor/         标注文档、撤销/重做、像素级光栅化、工具栏布局、贴图吸附拼接、长截图拼接
native_sys/     Win32 托盘/钩子/剪贴板/对话框 + 常驻 DXGI/WGC 捕获与预编译 DXBC 着色器
native_render/  单 HWND 双 Visual DComp 覆盖层、D2D1/DirectWrite 渲染器、贴图窗与设置窗
native_ai/      WinHTTP SSE 客户端、WinRT PasswordVault、动态 ONNX Runtime C API 桥接
ai/             PP-OCRv6 Small/Tiny 引擎、DBNet/SVTR 前后处理、OpenAI 翻译与 GitHub 更新检查
app/            常驻托盘主循环、覆盖层/贴图/设置控制器、CLI 与基准测试工具
```

---

## 构建与运行

### 环境要求（Windows 10/11 x64）
- **[Blood](https://github.com/anomalyco/blood)**（`v0.0.21+`，位于 `PATH` 或 `%LOCALAPPDATA%\Programs\Blood\bin\blood.exe`）
- **LLVM / Clang**（`clang++` + `lld-link`）+ **Windows 10/11 SDK** 与 **MSVC Build Tools**
- **`dist\onnxruntime.dll`**（微软官方 CPU 版 ONNX Runtime `1.18.1` x64）：仅离线 OCR 需要，其余截图/标注/贴图功能无需该 DLL

### 检查、测试、Lint 与构建

```powershell
# 全工作区检查 + 200 项单元/集成测试 + 0 告警 Lint + 全量 LTO 体积构建 + 写入资源管理器图标
.\build.ps1 -Check -Test -Lint -Mode size -StampIcon
```

输出可执行文件：`dist\Zshot.exe`（约 `1.25 MB`）。

### 常用 CLI 与基准测试命令

```powershell
.\dist\Zshot.exe                                         # 启动常驻托盘程序
.\dist\Zshot.exe --version                               # 打印版本
.\dist\Zshot.exe --self-test                             # 检查单实例、钩子、托盘、捕获、渲染与 ORT
.\dist\Zshot.exe --once-capture shot.png                 # 截取屏幕并保存 PNG
.\dist\Zshot.exe --bench-once --n 5                      # 4K 热截屏 + 回读 + 并行 PNG 基准
.\dist\Zshot.exe --bench-overlay --mode first --n 5      # 首次冷启动覆盖层 T2→T7 基准
.\dist\Zshot.exe --bench-overlay --mode warm --n 20      # 热覆盖层 T2→T7 基准
.\dist\Zshot.exe --stress-overlay 100                    # 100 轮覆盖层内存与延迟压测
.\dist\Zshot.exe --ocr-check path\to\image.png [--fast]  # 离线 PP-OCRv6 Small（或 --fast Tiny）验证
```

## License

MIT — 详见 [LICENSE](LICENSE)。
