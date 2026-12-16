# 皇城竞速 · Capital Racing

单人北京开放路网驾驶原型，UE 5.9.0，Apple Silicon Mac 本地 Development 构建。12 辆可驾驶车辆、3 处集结点、3 场冲刺和 39.19 公里双向道路。已验证部分和未通过项见 [实测报告](Docs/Validation.md)。

[键位速查](Captures/Sanlitun/Controls.jpg) · [三里屯前后对照](Captures/Sanlitun/BeforeAfter.jpg) · [制动及滑移](Captures/Sanlitun/Driving.jpg) · [望京、798 和边界](Captures/Sanlitun/Places.jpg) · [样板说明](Docs/Sanlitun.md)

[冲刺 HUD](Captures/Packaged/Sprint.png) · [夜间驾驶 HUD](Captures/Packaged/NightMotion.png) · [早期游戏内录屏](Captures/JingDrive.mp4) · [E46 近景](Captures/Packaged/E46.png) · [车库图鉴](Captures/Fleet.jpg) · [带比例尺的路网](Docs/CityMap.svg)

[MX-5 NA 车身前后对照](Captures/Repair/MX5.jpg) · [三种尾灯状态](Captures/Repair/MX5-Lamps.jpg) · [车队修复对比](Captures/Repair/Bodywork.jpg) · [修复与验证说明](Docs/ModelRepair.md)

[实机夜间近光](Captures/Packaged/NightBeam.png) · [警车碰撞车损](Captures/Packaged/Dent.png) · [昼夜光照](Docs/Lighting.md) · [近光与透镜](Docs/Headlamps.md) · [虚构号牌](Docs/Plates.md) · [车损与操控](Docs/Dynamics.md#车损与操控)

## 启动和试驾

双击根目录的 **启动 皇城竞速.command** 以 1280 × 720 窗口打开独立包，或直接打开 `Release/Mac/Capital Racing.app`。这是本地签名的开发版本，未作对外发行公证。可独立运行，无需启动 Epic 或 Blender。

出车在三里屯集结区，朝北。按 **F** 参加冲刺，按 **G** 进车库，或直接开走。按 **M**，用方向键选「798 艺术区 · 刺猬咖啡」或「漂移练习场」，再按 **F** 设置导航。

## 试车

- **转向**　A / D 和左摇杆即时控制前轮。可用舵角随车速和前轴侧偏变化，松手即回正。漂移和救车时由玩家决定反打方向与时机。
- **刹车和倒车**　行驶时按住 S 制动。停稳后松开 S 与油门，再按住 S 倒车。手柄按住 LB 选择倒挡，再用 RT 给油。按 W 或松开 LB 后按 RT 可切回前进挡。仪表的 R 代表倒挡。
- **同时踩踏板**　W 和 S 可以同时使用。发动机输出驱动力，前后轮制动器同时施加制动力。
- **驾驶辅助**　运动标定的 TC 与 ABS 默认开启，ESC 默认关闭。TC 容许起步和弯中的部分驱动轮滑移。按 J、K、L 分别切换 TC、ESC、ABS。按下手柄左摇杆可以循环 TC 和 ESC 的组合。仪表绿灯表示已开启，黄灯表示正在介入。[制动曲线与实车对比](Docs/Dynamics.md#制动距离与响应曲线)
- **暂停菜单**　按 Esc 或手柄 Menu 打开，选择「继续游戏」恢复，或在菜单内选择「退出游戏」。方向键或十字键移动选项，F、Enter 或手柄 X 确认。F2 打开菜单并选中 ABS。
- **动力漂移**　在练习场选择后驱车，关闭 TC 与 ESC 后，转向入弯并给油让后轮打滑。E46 从静止按住 W+A 或 W+D 可以画甜甜圈。[练习场实机图](Captures/Packaged/Donut.png)
- **环视**　驾驶中按住 ← 或 → 查看左右车身，↓ 从车头向后看，↑ 从车尾向前看。组合两键看斜角，松开回到所选镜头。菜单里方向键负责选择。

| 操作 | 键盘 | Xbox 布局手柄 |
|---|---|---|
| 油门、刹车、转向 | W、S、A / D | RT、LT、左摇杆 |
| 倒车 | 停稳后重新按住 S | 按住 LB，再用 RT 给油 |
| 手刹 | 空格 | A |
| TC、ESC、ABS | J、K、L | 在暂停菜单切换，按左摇杆循环 TC 和 ESC |
| 车身环视 | 按住方向键 | 十字键 |
| 近跟、远跟、引擎盖 | C | Y |
| 快速回看 | 按住 Q | 按住右摇杆 |
| 地图、车库 | M 或 Tab、G | View、RB |
| 喇叭 | 按住 H | 未预设 |
| 报名、设置导航、安装并保存 | F | X |
| 撤销或返回 | X | B |
| 放弃当前比赛 | 按住 X 一秒 | 按住 B 一秒 |
| 昼夜快进、暂停或恢复时钟 | N、P | 未预设 |
| 遥测、震动、隐藏界面 | T、V、F9 | 未预设 |
| 暂停和继续 | Esc | Menu |
| 打开菜单并选中 ABS | F2 | 未预设 |
| 退出程序 | 暂停菜单 → 退出游戏 | 暂停菜单 → 退出游戏 |

## 比赛和追逐

进入集结点中心 16 米内，降至 7.2 km/h 以下可报名，降至约 2 km/h 以下可进车库。追逐时无法报名和改车。三里屯冲刺倒计时结束后先往北，在第二个路口右转。白旗旁显示已通过的检查点数，错过要自行返回。冲线后追逐会继续。

警车在 105 米内发现持续超速或明显逆行后会开始追缉。超过 100 km/h 持续 0.4 秒，或在明确的对向车道超过 45 km/h 持续 2.5 秒，都会触发警情。主动重撞巡逻车也可能触发警情，普通会车、报名和低速碰擦可以正常进行。地图打开时城市继续运行。

驾驶时，右下角的开放弧形仪表显示实际转速、车速和挡位，左下角的圆形小地图标出比赛路线和附近警车。右上角用五颗星显示追缉强度，搜索阶段的进度条显示剩余脱逃时间。[冲刺实机图](Captures/Packaged/Sprint.png) · [夜间驾驶实机图](Captures/Packaged/NightMotion.png)

撞上树干或灯杆时，车辆会受到冲量并改变速度或姿态，车况与车身保持原样。车辆和重型障碍的碰撞可使车身凹陷并降低车况。受撞部位会影响动力、冷却、转向或制动。追缉结束后，停在集结点按 **G** 进车库可免费维修。

### 按键来源

按 [《极品飞车 不羁》PC 键位表](https://www.gamepressure.com/need-for-speed-unbound/controls/zf10707)的图标核对了 WASD、方向键、空格、C、M、H。另参考 [EA 的操作与辅助说明](https://www.ea.com/able/resources/need-for-speed-unbound)。[2005 版最高通缉](https://www.3h3.com/gl/80.html)默认用方向键行驶，[2012 版](https://www.gamepressure.com/needforspeedmostwanted2012/pc/zf4470)采用 A/D 加减速，左右键转向。这里采用较新的驾驶与环视布局，保留本项目的 F 确认、X 取消，以及手柄 LB 选择倒挡。S 必须重新按下才倒车是本项目的操作约定。

首次启动后，车型和已装外观、积分、个人最佳、震动和驾驶辅助设置使用 UE SaveGame 槽 JingDrive_01。中断赛事不续跑，重新启动回到三里屯。程序包和编辑器各自存档。改键见 [DefaultInput.ini](Config/DefaultInput.ini) 的 JingDrive.Bindings，修改源配置后重建包生效。运行包也可在用户 Saved/Config/Mac/Input.ini 同一节覆盖。没有游戏内改键页。

## 构建和验证

需要本机 UE 5.9.0、Xcode 和 Metal。默认引擎目录为 `/Users/Shared/Epic Games/UE_5.9`。可用 UE_ROOT 覆盖。打开 [工程](JingDrive.uproject) 时 Entry 是空白启动图，城市由 JDMode 的 StartPlay 构造，需要点 Play。

macOS 与 Windows 应用图标使用同一张[原图](Build/ApplicationIcon.png)。运行 `python3 Scripts/app-icons.py` 可生成 Mac 的 Xcode 图标目录和 ICNS，以及 Unreal Windows 构建所读的 [Application.ico](Build/Windows/Application.ico)。

```bash
./Scripts/build.sh
./Scripts/play.sh
./Scripts/package.sh
./Scripts/check-all.sh
```

最后一条依次运行独立包测试并自动关闭测试实例。也可用 `Scripts/check-package.sh inputs` 或 `race` 单独验证。性能复验用 `smooth`、`smoothnight`、`crashperf`、`crashperfnight`，这四项关闭截图并锁定时刻。打包脚本使用 Xcode Stage 产生的带资源应用，通过资源检查和 codesign 验证后导出。旧包放在 Saved/QA。完整复验还可运行以下指令。

```bash
./Scripts/test-drive.sh
./Scripts/test-street.sh
./Scripts/test-roads.sh
./Scripts/test-fleet.sh
./Scripts/test-tyres.sh
./Scripts/test-inputs.sh
./Scripts/test-handling.sh
./Scripts/test-crash.sh
./Scripts/test-panel-crush.sh
./Scripts/test-dent-clearance.sh
./Scripts/test-clock.sh
./Scripts/test-locality.sh
./Scripts/capture.sh
./Scripts/capture.sh race
./Scripts/film.sh --packaged
python3 Scripts/gallery.py --packaged
python3 Scripts/fleet_quality.py
python3 Scripts/controls-card.py
python3 Scripts/studio-review.py
```

视频编码依赖 FFmpeg，对照图和灯区检查需要 Python Pillow 和 NumPy。游戏本身不依赖 Python，Content 内已保留烘焙前可直接使用的网格、贴图、材质和字体。源模型、许可证和编辑脚本分别放在 References、Data 和 Scripts。技术资料见 [路网](Docs/City.md)、[动力学](Docs/Dynamics.md)、[车辆分件](Docs/CarArt.md)、[照明](Docs/Lighting.md)、[车辆作者](References/Vehicles/Credits.md)、[沥青](References/Asphalt/Credits.md)。

## 工程边界

- World.cpp 配置 GameMode、光照和城市，City.cpp 实例化建筑与道路，Roads.cpp 提供可路由图。原型未引入 World Partition，城市常驻内存。
- Pilot.cpp 负责 Enhanced Input。Driver.cpp 的 Pawn 接入模拟、场景查询、相机、存档、车库和运行状态。GameState 为蓝图提供当前排名、赛车与警车状态。Dash.cpp 绘制 UMG，Mixer.cpp 合成声场。
- 独立 C++20 的 DriveSim 和 Street 可脱离 UE 测试。车模按编号从 Content/Art/Car*.jdmesh 读取。性能表、物理和赛事配置仍在 C++，未迁移为可编辑 Data Asset。当前版本没有蓝图调参层。
- Review.cpp、HandlingReview.cpp 与 InputReview.cpp 只在测试参数启用时接管输入。普通驾驶没有自动辅助跑线、补进度或地图传送。
