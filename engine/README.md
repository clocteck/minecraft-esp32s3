# Minecraft 的 SoftGPU 1.3.2 开发指南

**HoloCubic ESP32-S3 · Xtensa ESP GCC 14.2.0 · 224×168 RGB565 / Z16 · 原生 320×240 HUD**

安装游戏时只需要 [package](../package/) 内的六个文件。设备直接加载 `modules/minecraft.so`，其中已经包含渲染代码。本文供修改游戏、重新编译模块和核对设备内存时使用。

## 1. 库与头文件

| 路径 | 内容 |
|---|---|
| [lib/libsoftgpu.a](lib/libsoftgpu.a) | 237,602 字节，Xtensa ESP32-S3，PIC，正式版，静态网格布局 |
| [include/s3r.h](include/s3r.h) | 分辨率、渲染目标、材质、相机、光照与显示缩放 |
| [include/softgpu.h](include/softgpu.h) | 视图、批次、顶点、面与 `s3r_chunk_bounds` 投影接口 |
| [include/raster.h](include/raster.h) | 共享数组容量与活动分辨率。其余类型和声明见 [include](include/) |
| [固件 ABI](../firmware/include/module_abi.h) | 固件 `6d29cf71`，模块 SDK `0x00030000`，引导 ABI 1。随附 7 个 BLE 和网络依赖头文件 |

这份库针对方块场景配置了 **32,768 个顶点、20,480 个提交三角形、0.125 格近裁剪面**。近景叶片使用材质槽 6，透明像素跳过颜色和深度写入。32×32 贴图使用分段透视修正，远景采用预生成的 MIP。

构建使用 `S3R_RENDER_ONLY`，保留应用自己的帧耗时统计。请配套更新静态库和头文件。卡丁车的分块库用指针访问网格，本版的 `verts` 和 `faces` 为静态数组。只替换库或定义 `S3R_SPLIT_MESH` 都会破坏布局。

## 2. 从干净检出构建

从仓库根目录在 PowerShell 7 中执行。默认编译器路径见 [build.ps1](../build.ps1)。

```powershell
./build.ps1 -OutputDir ./build/release
Get-FileHash ./build/release/minecraft.so, ./package/modules/minecraft.so
```

- `-Compiler` 可以指定本地 `xtensa-esp32s3-elf-gcc.exe`。默认从仓库读取 ABI，如需联调，`-HostRoot` 可指定包含 `src/dynmod/module_abi.h` 的固件目录。
- `-Scratch` 控制临时 ELF 和编译器中间文件的目录。省略 `-OutputDir` 将更新游戏目录中的正式模块。
- 链接时启用 PIC、long calls 和段回收。脚本在剥离 ELF 前检查未解析符号和四个宿主入口。发布目录内无需调试库、引擎实现或固件工程。

| 文件 | 发布时 SHA-256 |
|---|---|
| `engine/lib/libsoftgpu.a` | `7ca05f3d6e98cb0572f21cc1f62690ac953454489f391920dad8aaabe5c515a8` |
| `package/modules/minecraft.so` | `b790ab6adc6cc1a7ce520b718a9b8408f7a3dc741e6f08a88ba28a0dfded4c0f` |

## 3. 一帧怎样画出来

1. [paging.c](../src/paging.c) 按需生成 16×16×48 区块。地表远景按距离降低采样密度。[scene.c](../src/scene.c) 合并近景共面方块，用 `s3r_chunk_bounds` 计算相机空间包围盒在屏幕上的保守边界。只提交通过可见性检查的区域。
2. 主任务在 Core 1 准备可见区域，Core 0 同步生成天空和光照表。地下按地面、墙体和洞顶分配不同亮度。箭头与踏步边线使用参与深度测试的几何体。
3. [module.c](../src/module.c) 调用 `prepare_stream`，两核分别执行 `stream_draw(0)` 和 `stream_draw(1)`。等待两侧完成后调用 `finish_counts`。分界线每次移动 4 列，参考两侧耗时和整机利用率，以便 Core 0 兼顾 LCD 和系统服务。
4. Core 0 逐条放大上一帧、合成 HUD 并提交 LCD。Core 1 可同步制作下一帧。[loop.inc](../src/loop.inc) 按 50 毫秒时间表限帧，超时后缩短下一周期的等待，进入地图或切换章节后重置时钟。

## 4. 内存预算

| 缓冲 | 大小（字节） | 位置 |
|---|---:|---|
| 两张 RGB565 颜色帧 | 150,528 | PSRAM |
| 七条 Z16 深度带 | 75,264 | 每条 10,752，按可用内部 RAM 分配 |
| 两个渲染工作区 | 9,728 | 优先内部 RAM |
| 两块 LCD DMA 预留区 | 38,400 | 内部 RAM，各包含 10 行 LCD、1 条深度带和 1 张热点贴图 |
| 16 槽贴图图集 | 32,768 | PSRAM |
| 144 个体素页 | 884,736 | PSRAM |
| 合并面缓存 | 602,112 | PSRAM |
| 拟音采样 | 274,816 | PSRAM |

两条深度带已经算在 DMA 预留区中，计算总量时要扣除重叠。表中未计入模块静态区、任务栈和宿主开销。本版应用的深度带和 DMA 布局固定为 224×168，改变分辨率时要同步修改 `allocate_depth` 和显示缓冲规划。

## 5. 验证与排查

- **加载失败**　检查上述 ABI、8 MiB PSRAM、最大连续可用块和串口的 `MINECRAFT memory`。静态库文件大小不能代表运行时占用。
- **局部缺面**　先看日志的 `overflow`，再检查网格容量和分块缓存。近景叶片异常时核对贴图槽和库的校验值。
- **性能波动**　查看 [六段板测记录](../reports/performance.md)。按章统计的 FPS 包含正常显示与限帧等待，排除切换地图时的生成时间。桌面预览无法代替双核设备测试。
- **桌面回归**　可选的 [tests/run.ps1](../tests/run.ps1) 需要桌面 GCC 和外部 SoftGPU 1.3.2 的 Minecraft 配置源码树，包含匹配的网格容量、近裁剪面和叶片处理。运行 `./tests/run.ps1 -EngineRoot <匹配的引擎目录> -Compiler <gcc.exe>`。测试覆盖三张地图、矿道连通性、碰撞、存档、战斗与完整自动演示。设备构建无需这一步。
