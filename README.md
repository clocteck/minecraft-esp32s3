# 我的世界 / Minecraft · 1.1.1

《我的世界》是一款非官方、单人、离线的方块冒险。发行包沿用原应用 ID `minecraft` 和中英文显示名。地图、风冠巨龙、武器与任务为独立实现。未包含原版其他系统、联网、红石电路和流体模拟。

[安装文件](package/) · [应用介绍页](package/info.html) · [SoftGPU 开发指南](engine/README.md) · [固件 ABI](firmware/include/module_abi.h) · [测试记录](reports/performance.md) · [English](#quick-start)

![我的世界桌面渲染预览](docs/Minecraft.png)

## 安装与试玩

将本目录下 [package/](package/) 的六个文件复制到 `/sd/apps/minecraft/`。目录中可直接看到 `app.info`、`main.lua`、`foley.pcm`、`main.png`、`info.html` 和 `modules/minecraft.so`。软件模块适用于现有 ESP32-S3 HoloCubic 动态模块 ABI v3 固件和 8 MiB PSRAM。无需重刷固件。

```text
/sd/apps/minecraft/
├── app.info
├── main.lua
├── info.html
├── main.png
├── foley.pcm
└── modules/
    └── minecraft.so
```

六个安装文件共约 1,033 KiB，静态库已经链接到模块中。更新时保留 `journey2048.bin`。从 1.0.0 更新前请备份应用目录，旧地图不兼容。1.1.0 可直接沿用存档，更新后可移除旧模块。刷新启动器应用列表后打开“我的世界”。

停在启动菜单约 6 秒会进入自动演示。演示按顺序展示潮汐海湾、帆船、冰山、地下采矿、远方山林和巨龙战。按 A 返回主菜单。也可以手动选「自动演示」。演示不会写入旅程存档。

**第一次玩建议选创造模式。** 按 A 进入，按下左摇杆开启飞行，A 上升，LT 下降。按下右摇杆在工具、铁剑、晶弓、火杖间切换，按 RT 使用。沿出生地前面的弯桥飞向金色菱形，靠近 X128、Z188 的祭坛就能触发战斗。

启动时读取设备系统语言，之后约每 3.5 秒检查一次变更。系统设置为英文时使用英文，其他情况默认中文。主菜单和暂停菜单的语言项可临时切换，重启或切换系统语言后重新同步。

## Quick start

Copy the contents of [package](package/) into `/sd/apps/minecraft/` on a HoloCubic ESP32-S3 with 8 MiB PSRAM and module ABI v3. Preserve the `modules` subfolder. Keep `journey2048.bin` when upgrading from 1.1.0. Back up 1.0.0 maps before updating. They use an incompatible format. Minecraft follows the system language and supports English and Chinese.

Leave the menu idle for six seconds to see the tour. Press A to return. Choose Creative and press the left stick to fly. A climbs and LT descends. Use the right stick to look, press it to cycle weapons, and use RT to attack. X mines and B places a block. Follow the gold arrows uphill to leave the mines. Head to X128 Z188 for the dragon encounter.

## 手柄操作

| 手柄 | 用途 |
|---|---|
| 左、右摇杆 | 移动、观察 |
| A | 确认、跳跃、上浮，飞行时上升 |
| X | 挖掘或近战 |
| B | 在选中的面放置方块，或退出菜单 |
| LB / RB | 上一格、下一格 |
| Y | 打开背包，上下选配方、左右选方块，A 合成 |
| 按下右摇杆 / RT | 轮换装备、使用选中的武器 |
| LT | 进食，飞行时下降 |
| 按下左摇杆 | 创造模式开关飞行 |
| START | 暂停、查看指南、切换语言或保存返回 |
| BACK / 手柄 HOME | 请求存档并退出应用 |

机身按键可选菜单、切换自动行走和转向。双摇杆手柄才能方便地瞄准、挖掘、建造和战斗。

## 生存路线与配方

在出生点 X128、Z128 砍树，向左前方找到 X114、Z134 的矿洞入口，朝 Z 减小的方向下楼。破坏方块后会飞散碎屑和一个小方块。等它短暂弹跳后靠近约 2.5 格会自动拾取。挖石头合成石镐，再开采矿石与水晶。其他矿道入口位于 X55、Z160 和 X197、Z110。

**地下找路**　木板路连接起始岛的六座洞厅，金色箭头指向可以返回地表的方向，金色横条标出台阶边缘。上楼时也能在台阶正面看到箭头。远方独立矿洞的楼梯也使用这套标记。木板可拆除，拆掉后其上的路标会一起消失。自行开挖的通道没有预设路标。

[矿洞画面对比](docs/Minecraft-Mines.png)（左旧右新，最后一排演示镜头也已转向支洞） · [岔路与上楼视角](docs/Minecraft-Route.png)

| 成品 | 材料 |
|---|---|
| 木板 ×4 | 原木 ×1 |
| 石镐 | 木板 ×2、石块 ×3 |
| 晶弓 | 木板 ×3、水晶 ×2 |
| 矿甲 | 矿石 ×5、树叶 ×2 |
| 石砖 ×4 | 石块 ×2 |
| 食物 | 树叶 ×3 |
| 铁剑 | 矿石 ×2、木板 ×1 |
| 火杖 | 水晶 ×3、矿石 ×2 |

![木板路与上楼标记](docs/Minecraft-Route.png)

**风冠巨龙** 有 180 点生命。看到蓝紫色地面圈和倒计时后横移离开原地，范围雷击会在约 1.6 秒后落下。巨龙蓄力时会发射三颗电球，朝左右闪避，或利用柱子挡住弹道。俯冲低飞时用铁剑近战，拉开距离用带焰晶弓与火杖。击败巨龙后获得 12 枚水晶，按 A 继续探索。

## 地图与存档

三张地图都是 2048×2048×48 格，X、Z 范围 0–2047，Y 范围 0–47，海平面为 Y14。近处由 16×16×48 区块按种子实时生成，最多常驻 144 块。体素页占用 884,736 字节，近景合并面缓存占 602,112 字节。原点一侧保留了出生岛与矿道，其余区域有新的海岸、森林、雪山、洞穴和遗迹。

旅程使用一个 `journey2048.bin` 存档。开始新地图会提示再按一次 A 确认替换，未确认可返回。存档记录种子、角色、背包、装备、巨龙血量、最多 4,096 个不同方块位置的修改和 32 个未拾取掉落物。相同位置重复编辑只占一项。普通怪物会在读档后重新生成。首次自动存档约在进入游戏 6 秒后，随后每 12 秒一次，也可暂停保存。早期 256 格测试版和其他旧引擎存档格式不兼容。

## 渲染与音效

按 20 FPS 时间表运行，每帧目标间隔 50 毫秒。慢帧后优先缩短下一帧的等待时间，最多保留一帧欠时。短时间内帧间隔可以小于 50 毫秒。切换演示章节、进入新地图或读档时重置时间表。

SoftGPU 1.3.2 使用 224×168 内部渲染、320×240 原生中文或英文 HUD、双核分区、Z16 深度、分段透视贴图与 MIP。完整精度半径从 46 格起步，随负载在 36–48 格调整，远处逐级采样地表，最远约 576 格。可见地平线受雾、地形遮挡、站位和地图边界影响。地下洞穴只在近区保留完整体积。

相机近裁剪面从 0.5 格移到 0.125 格，近处面片留有极小的拼接余量。地下按地面、侧墙和洞顶分层照明，近处有随身补光。遇到地表树冠时会继续检查下方岩层。金色路标参与深度测试，洞穴材质未开启逐像素法线贴图。近景树叶按原图透明孔洞丢弃像素，透明处不写深度，远距 MIP 采用实心叶色。贴图中有 10 张来自作者指定的原项目地形材质包。

电脑端生成 16 种非音乐拟音并烘焙成 16 kHz PCM16。280 Hz 低架 +8 dB、1 kHz 钟形 −6 dB（Q=1）、4 kHz 高架 −3 dB。架式滤波器给出的增益为频带平台增益。板端只混音和输出，跟随系统音量，未对 3525 小喇叭做声学实测。

## 开发与验证

在本仓库根目录打开 PowerShell 7，使用 Xtensa ESP GCC 14.2.0 构建。默认编译器位于 PlatformIO 的 `toolchain-xtensa-esp-elf` 安装目录。需要指定路径时传入 `-Compiler`。

```powershell
./build.ps1 -OutputDir ./build/release
```

省略 `-OutputDir` 会更新 `package/modules/minecraft.so`。设备端编译所需的静态库、头文件、地形贴图、字形和音效都已带齐。构建不需要下载引擎或固件工程。

| 位置 | 用途 |
|---|---|
| [src](src/) | 游戏逻辑、动态区块、场景提交、界面、音效与宿主任务 |
| [engine](engine/README.md) | 一份适配 Minecraft 的 Xtensa 正式静态库、对应公开头文件和集成说明 |
| [firmware/include](firmware/include/) | 固件提交 `6d29cf71` 的模块 ABI 与依赖头文件 |
| [tools](tools/) | 可选的贴图、字形和拟音生成工具 |
| [tests](tests/run.ps1) | 可选的桌面玩法、寻路、存档与演示回归，另需相匹配的桌面引擎 |
| [reports](reports/performance.md) | 六段设备测试的逐场景数据与采样说明 |

素材生成均为可选步骤。修改界面文字后用 Pillow 运行 `python tools/hud_font.py --font <字体文件>`。替换贴图时运行 `python tools/import_tiles.py <材质包.zip>`，包内应有 256×256 的 `terrain.png`。修改拟音后用桌面 GCC、NumPy 和 SciPy 运行 `python tools/bake.py --cc <gcc.exe>`，同时更新 `foley.pcm` 和 `slices.h`。生成新头文件后记得重编模块。
