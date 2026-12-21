# Minecraft / 我的世界 · 1.1.1

[English](#english) · [简体中文](#简体中文)

## English

**Minecraft · 1.1.1 · HoloCubic ESP32-S3**

This unofficial, single-player block adventure runs offline. The release keeps the original app ID `minecraft` and its Chinese and English display names. The maps, Storm Crown dragon, weapons and quests are independent implementations. The game omits multiplayer, redstone circuits, fluid simulation and other systems from the original game.

[Installation files](package/) · [App overview](package/info.html) · [SoftGPU developer guide](engine/README.md) · [Firmware ABI](firmware/include/module_abi.h) · [Test results](reports/performance.md)

![Desktop rendering preview of Minecraft on HoloCubic](docs/Minecraft.png)

### Quick start

Use a HoloCubic ESP32-S3 with 8 MiB of PSRAM and firmware that supports dynamic module ABI v3. With compatible firmware, you can install the app without reflashing. Copy all six files from [package/](package/) to the SD card, keeping the folder structure shown below.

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

The six files total about 1,033 KiB. The module already includes the linked static library. **Keep `journey2048.bin` when upgrading.** Version 1.1.1 can load your 1.1.0 save directly. You can remove the old module after updating. Refresh the launcher’s app list and open **Minecraft**.

**Take the tour.** Leave the opening menu idle for about six seconds or select **Auto tour**. The tour takes you through Tidal Bay, the sailing ship, icebergs, underground mining, distant mountain forests and the dragon battle. Press A to return to the main menu. The tour leaves your save untouched.

**For your first flight, select New Creative and press A.** Click the left stick to fly. Hold A to climb or LT to descend. Click the right stick to cycle through the tool, iron sword, crystal bow and ember staff. Press RT to use the selected item. Follow the curved bridge ahead of spawn toward the gold diamond. Approach the altar at **X128, Z188** to start the dragon battle.

The game reads the system language at launch and checks for changes about every 3.5 seconds. It uses English when the system is set to English and Chinese otherwise. You can temporarily switch languages from the main or pause menu. Restarting the game or changing the system language restores synchronization.

### Gamepad controls

| Control | Action |
|---|---|
| Left / right stick | Move / look around |
| A | Confirm, jump, swim up or ascend in flight |
| X | Mine or perform a melee attack |
| B | Place a block on the selected face or back out of a menu |
| LB / RB | Select the previous / next slot |
| Y | Open the inventory. Use Up and Down to select a recipe, Left and Right to select a block, and A to craft. |
| Right stick click / RT | Cycle equipment / use the selected weapon |
| LT | Eat or descend in flight |
| Left stick click | Toggle flight in Creative mode |
| START | Pause to open the Field Guide, switch languages or save and return to the menu |
| BACK / gamepad HOME | Request a save and exit the app |

The device buttons support menu selection, toggling auto-walk and turning. A dual-stick gamepad makes aiming, mining, building and combat easier.

### Survival route and crafting

Chop trees at spawn (**X128, Z128**). Head diagonally left to the mine entrance at **X114, Z134** and descend the stairs toward decreasing Z. Breaking a block scatters debris and drops a small cube. Let it bounce briefly, then move within about 2.5 blocks to pick it up automatically. Mine stone to craft a pickaxe, then gather ore and crystals. Other entrances are at X55, Z160 and X197, Z110.

**Finding your way out.** Plank paths connect six chambers beneath the starting island. Follow the gold arrows toward the surface. Gold bars mark step edges, and arrows on the stair risers guide you uphill. Stairs in outlying mines use the same markings. Removing a plank also removes its signs. Tunnels you dig yourself have no preset signs.

[Mine comparison](docs/Minecraft-Mines.png) (before on the left, after on the right, with the tour camera facing a side tunnel in the last row) · [Junctions and stairs](docs/Minecraft-Route.png)

| Result | Ingredients |
|---|---|
| 4 planks | 1 log |
| Stone pickaxe | 2 planks, 3 stone |
| Crystal bow | 3 planks, 2 crystals |
| Armor | 5 ore, 2 leaves |
| 4 stone bricks | 2 stone |
| Food | 3 leaves |
| Iron sword | 2 ore, 1 plank |
| Ember staff | 3 crystals, 2 ore |

![Plank paths and gold arrows marking the stairs back to the surface](docs/Minecraft-Route.png)

**Storm Crown** has 180 HP. When a blue-violet circle and countdown appear on the ground, strafe out of the circle. Lightning strikes the area about 1.6 seconds later. When the dragon charges up, it fires three electric orbs. Dodge sideways or take cover behind a pillar. Strike with the iron sword during low dives and use the crystal bow’s flaming shots or the ember staff at range. Victory awards 12 crystals. Press A to keep exploring.

### Maps and saves

Each of the three maps measures 2048×2048×48 blocks. X and Z range from 0 to 2047, Y from 0 to 47, and sea level is Y14. The game generates nearby 16×16×48 chunks from the seed on demand and keeps up to 144 in memory. Voxel pages use 884,736 bytes and the nearby merged-face cache uses 602,112 bytes. The starting island and mines remain near the origin. Beyond them are new coastlines, forests, snowy mountains, caves and ruins.

**All maps share one save file, `journey2048.bin`.** When starting a new map, press A a second time to confirm replacement or go back to cancel. The save stores the seed, player state, inventory, equipment, dragon health, edits at up to 4,096 distinct block positions and up to 32 uncollected drops. Repeated edits at one position count as a single entry. Regular enemies respawn after loading.

The first autosave occurs about six seconds into play, then every 12 seconds. You can also save from the pause menu. Saves from the early 256-block test build and other legacy engine formats are incompatible.

### Rendering and audio

The game targets 20 FPS with a 50 ms frame interval. After a slow frame, the scheduler shortens the next wait and carries over at most one frame of delay. Intervals can briefly fall below 50 ms. The schedule resets when the tour changes chapters, a new map starts or a save loads.

SoftGPU 1.3.2 renders at 224×168 with a native 320×240 Chinese or English HUD. It splits rendering across two cores and uses Z16 depth, segmented perspective texture mapping and mipmaps. The full-detail radius starts at 46 blocks and adjusts between 36 and 48 under load. Beyond that, the renderer samples the surface at progressively lower detail out to roughly 576 blocks. Fog, terrain, viewpoint and map boundaries affect the visible horizon. Only nearby caves retain full volume.

The camera’s near clipping plane moved from 0.5 to 0.125 blocks. Nearby faces overlap slightly to prevent seams. Cave floors, walls and ceilings have separate lighting, with extra light near the player. When the surface scan encounters a tree canopy, it continues looking for rock below. Gold signs use depth testing. Cave materials omit per-pixel normal mapping. Transparent gaps in nearby leaves write neither color nor depth. Distant mipmaps use solid foliage colors. Ten textures come from the original project’s terrain pack specified by the author.

The desktop tools generate 16 non-musical Foley effects and bake them to 16 kHz PCM16. Equalization uses a 280 Hz low shelf at +8 dB, a 1 kHz bell at −6 dB (Q = 1) and a 4 kHz high shelf at −3 dB. Shelf gains refer to the plateau of each band. The device only mixes and plays the audio at the system volume. No acoustic measurements were taken on the 3525 miniature speaker.

### Development and verification

Open PowerShell 7 at the repository root and build with Xtensa ESP GCC 14.2.0. The script looks in PlatformIO’s `toolchain-xtensa-esp-elf` installation by default. Pass `-Compiler` to specify another compiler path.

```powershell
./build.ps1 -OutputDir ./build/release
```

Omitting `-OutputDir` updates `package/modules/minecraft.so` directly. The repository includes the static library, headers, terrain textures, glyphs and sound effects required for device builds. No separate engine or firmware checkout is needed.

| Path | Contents |
|---|---|
| [src](src/) | Gameplay, dynamic chunks, scene submission, UI, audio and host tasks |
| [engine](engine/README.md) | Xtensa release library tailored to Minecraft, matching public headers and integration notes |
| [firmware/include](firmware/include/) | Module ABI and supporting headers from firmware commit `6d29cf71` |
| [tools](tools/) | Optional texture, glyph and Foley generators |
| [tests](tests/run.ps1) | Optional desktop regression tests for gameplay, navigation, saves and the tour. Requires a matching desktop engine. |
| [reports](reports/performance.md) | Per-scene data and sampling notes from six device test segments |

Asset generation is optional. Rebuild the module after generating new headers.

- **UI text** — Install Pillow and run `python tools/hud_font.py --font <font-file>`.
- **Textures** — Run `python tools/import_tiles.py <texture-pack.zip>` with a pack containing a 256×256 `terrain.png`.
- **Foley** — Use desktop GCC, NumPy and SciPy to run `python tools/bake.py --cc <gcc.exe>`. Update `foley.pcm` and `slices.h` together.

---

## 简体中文

《我的世界》是一款非官方、单人、离线的方块冒险。发行包沿用原应用 ID `minecraft` 和中英文显示名。地图、风冠巨龙、武器与任务为独立实现。未包含原版其他系统、联网、红石电路和流体模拟。

[安装文件](package/) · [应用介绍页](package/info.html) · [SoftGPU 开发指南](engine/README.md) · [固件 ABI](firmware/include/module_abi.h) · [测试记录](reports/performance.md)

![我的世界桌面渲染预览](docs/Minecraft.png)

### 安装与试玩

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

六个安装文件共约 1,033 KiB，静态库已经链接到模块中。更新时保留 `journey2048.bin`。1.1.0 可直接沿用存档，更新后可移除旧模块。刷新启动器应用列表后打开“我的世界”。

停在启动菜单约 6 秒会进入自动演示。演示按顺序展示潮汐海湾、帆船、冰山、地下采矿、远方山林和巨龙战。按 A 返回主菜单。也可以手动选「自动演示」。演示不会写入旅程存档。

**第一次玩建议选创造模式。** 按 A 进入，按下左摇杆开启飞行，A 上升，LT 下降。按下右摇杆在工具、铁剑、晶弓、火杖间切换，按 RT 使用。沿出生地前面的弯桥飞向金色菱形，靠近 X128、Z188 的祭坛就能触发战斗。

启动时读取设备系统语言，之后约每 3.5 秒检查一次变更。系统设置为英文时使用英文，其他情况默认中文。主菜单和暂停菜单的语言项可临时切换，重启或切换系统语言后重新同步。

### 手柄操作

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

### 生存路线与配方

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

### 地图与存档

三张地图都是 2048×2048×48 格，X、Z 范围 0–2047，Y 范围 0–47，海平面为 Y14。近处由 16×16×48 区块按种子实时生成，最多常驻 144 块。体素页占用 884,736 字节，近景合并面缓存占 602,112 字节。原点一侧保留了出生岛与矿道，其余区域有新的海岸、森林、雪山、洞穴和遗迹。

旅程使用一个 `journey2048.bin` 存档。开始新地图会提示再按一次 A 确认替换，未确认可返回。存档记录种子、角色、背包、装备、巨龙血量、最多 4,096 个不同方块位置的修改和 32 个未拾取掉落物。相同位置重复编辑只占一项。普通怪物会在读档后重新生成。首次自动存档约在进入游戏 6 秒后，随后每 12 秒一次，也可暂停保存。早期 256 格测试版和其他旧引擎存档格式不兼容。

### 渲染与音效

按 20 FPS 时间表运行，每帧目标间隔 50 毫秒。慢帧后优先缩短下一帧的等待时间，最多保留一帧欠时。短时间内帧间隔可以小于 50 毫秒。切换演示章节、进入新地图或读档时重置时间表。

SoftGPU 1.3.2 使用 224×168 内部渲染、320×240 原生中文或英文 HUD、双核分区、Z16 深度、分段透视贴图与 MIP。完整精度半径从 46 格起步，随负载在 36–48 格调整，远处逐级采样地表，最远约 576 格。可见地平线受雾、地形遮挡、站位和地图边界影响。地下洞穴只在近区保留完整体积。

相机近裁剪面从 0.5 格移到 0.125 格，近处面片留有极小的拼接余量。地下按地面、侧墙和洞顶分层照明，近处有随身补光。遇到地表树冠时会继续检查下方岩层。金色路标参与深度测试，洞穴材质未开启逐像素法线贴图。近景树叶按原图透明孔洞丢弃像素，透明处不写深度，远距 MIP 采用实心叶色。贴图中有 10 张来自作者指定的原项目地形材质包。

电脑端生成 16 种非音乐拟音并烘焙成 16 kHz PCM16。280 Hz 低架 +8 dB、1 kHz 钟形 −6 dB（Q=1）、4 kHz 高架 −3 dB。架式滤波器给出的增益为频带平台增益。板端只混音和输出，跟随系统音量，未对 3525 小喇叭做声学实测。

### 开发与验证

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

[Back to English](#english)
