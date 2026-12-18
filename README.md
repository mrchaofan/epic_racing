# 皇城竞速 · Capital Racing

单人北京开放路网驾驶原型，UE 5.9.0，支持搭载 Apple 芯片的 Mac。12 辆可驾驶车辆、6 处赛事入口、4 场冲刺、2 场双圈立交赛和约 42.95 公里双向道路。已验证部分和未通过项见 [实测报告](Docs/Validation.md)。

[键位速查](Captures/Sanlitun/Controls.jpg) · [三里屯前后对照](Captures/Sanlitun/BeforeAfter.jpg) · [制动及滑移](Captures/Sanlitun/Driving.jpg) · [望京、798 和边界](Captures/Sanlitun/Places.jpg) · [样板说明](Docs/Sanlitun.md)

[冲刺 HUD](Captures/Packaged/Sprint.png) · [夜间驾驶 HUD](Captures/Packaged/NightMotion.png) · [早期游戏内录屏](Captures/JingDrive.mp4) · [E46 近景](Captures/Packaged/E46.png) · [车库图鉴](Captures/Fleet.jpg) · [带比例尺的路网](Docs/CityMap.svg)

[MX-5 NA 车身前后对照](Captures/Repair/MX5.jpg) · [三种尾灯状态](Captures/Repair/MX5-Lamps.jpg) · [车队修复对比](Captures/Repair/Bodywork.jpg) · [修复与验证说明](Docs/ModelRepair.md)

[实机夜间近光](Captures/Packaged/NightBeam.png) · [警车碰撞车损](Captures/Packaged/Dent.png) · [昼夜光照](Docs/Lighting.md) · [近光与透镜](Docs/Headlamps.md) · [虚构号牌](Docs/Plates.md) · [车损与操控](Docs/Dynamics.md#车损与操控)

## 启动和试驾

从 [GitHub Releases](https://github.com/mrchaofan/epic_racing/releases/latest) 下载 macOS arm64 磁盘映像，将 **Capital Racing** 拖入「应用程序」。需要 macOS 14 或更新版本，无需安装引擎。应用采用本地签名，未经 Apple 公证，系统可能会提示无法验证开发者。详见[运行说明](Release/Run.md)。

在本地工程中双击 **启动 皇城竞速.command** 可以 1280 × 720 窗口运行。脚本依次查找正式版、开发版和编辑器。

[开场画面](Docs/Title.jpg)循环播放视频时，按任意键盘键、手柄按钮或单击鼠标进入。画面下方显示 **PRESS ANY BUTTON TO CONTINUE**。进入城市后视频关闭，刚才的按键只用于继续。

出车在三里屯集结区，朝北。按 **F** 参加冲刺，按 **G** 进车库，或直接开走。按 **M**，用方向键选「西城立交 · 北环」「西城立交 · 南环」、冲刺入口或带扳手图标的维修点，再按 **F** 设置导航。

## 试车

- **转向**　高速微调时短按 A / D 或轻推左摇杆。过弯时按住 A 或 D，或加大摇杆行程，可获得更大的舵角。A、D 同按时后按的方向优先，松开后恢复仍按住的方向。侧滑较大时左右可用舵角同时增大，反打由你控制。
- **油门**　前进时按 W，油门立即上升，按住约 0.2 秒到满油。松开后立即回落，连续点按能维持部分动力。松开 W 同时踩刹车或拉手刹，会立即清掉余量。手柄 RT 保留原始行程。
- **刹车和倒车**　松开 W，按住 S 刹停后自动倒车。倒车时松开 S，按住 W 会逐渐刹停再前进。两种换向都无需重新按键。仪表的 R 代表倒挡。全力制动时主缸约 40 毫秒建压。E46 在干地开启 ABS 从 100 km/h 等速滚动刹停，距离约 31.2 米。
- **同时踩踏板**　W 和 S 可以同时使用。发动机输出驱动力，前后轮制动器同时施加制动力。
- **驾驶辅助**　TC 与 ABS 默认开启，ESC 默认关闭。TC 通过限扭和单轮制动抑制驱动轮空转。开着 TC 带油过中低速弯时，驱动轮允许小幅打滑，后驱车的车尾会更容易向外滑。想稳住走线，入弯前松油，回正方向时再逐渐加速。按 J、K、L 分别切换 TC、ESC、ABS。按下手柄左摇杆可以循环 TC 和 ESC 的组合。仪表绿灯表示已开启，黄灯表示正在介入。[带油转弯对比](Docs/PoweredBends.png) · [起步限扭对比](Docs/Traction-launch.png) · [制动曲线与实车对比](Docs/Braking-data.md)
- **暂停菜单**　按 Esc 或手柄 Menu 打开，选择「继续游戏」恢复，或在菜单内选择「退出游戏」。方向键或十字键移动选项，F、Enter 或手柄 X 确认。F2 打开菜单并选中 ABS。
- **返回集结中心**　在暂停菜单内选「返回集结中心」或直接按 Home，回到三里屯。当前比赛、导航和追缉会结束，车身与机械损伤修复，保留积分、改装及个人纪录。
- **甜甜圈**　用 E46 关闭 TC 和 ESC，在空地从静止按住 W+A 或 W+D 即可。[练习场实机图](Captures/Packaged/Donut.png)
- **镜头**　默认追车视角，车速升高时镜头逐步拉远，视场变宽。按 C 或手柄 Y 可切换远跟和车头视角。
- **环视**　驾驶中按住 ← 或 → 查看左右车身，↓ 从车头向后看，↑ 从车尾向前看。组合两键看斜角，松开回到所选镜头。菜单里方向键负责选择。

| 操作 | 键盘 | Xbox 布局手柄 |
|---|---|---|
| 油门、刹车、转向 | W、S、A / D | RT、LT、左摇杆 |
| 换向 | 按住 S 刹停后倒车，按住 W 刹停后前进 | 按住 LB 并用 RT 倒车，松开 LB 后按 RT 前进 |
| 手刹 | 空格 | A |
| TC、ESC、ABS | J、K、L | 在暂停菜单切换，按左摇杆循环 TC 和 ESC |
| 车身环视 | 按住方向键 | 十字键 |
| 近跟、远跟、车头 | C | Y |
| 快速回看 | 按住 Q | 按住右摇杆 |
| 地图、车库 | M 或 Tab、G | View、RB |
| 喇叭 | 按住 H | 未预设 |
| 报名、设置导航、安装并保存 | F | X |
| 撤销或返回 | X | B |
| 放弃当前比赛 | 按住 X 一秒 | 按住 B 一秒 |
| 昼夜快进、暂停或恢复时钟 | N、P | 未预设 |
| 震动、隐藏界面 | V、F9 | 未预设 |
| 暂停和继续 | Esc | Menu |
| 打开菜单并选中 ABS | F2 | 未预设 |
| 返回三里屯 | 暂停菜单内按 Home | 暂停菜单 → 返回集结中心 |
| 退出程序 | 暂停菜单 → 退出游戏 | 暂停菜单 → 退出游戏 |

## 在同一个弯练漂移和走线

在三里屯按 **G** 选 E46。按 **M** 选「漂移练习场」，按 **F** 导航。先沿外侧白色虚线跑一圈，熟悉半径，再练动力漂移。开发版可按 **T** 查看油门、舵角和轮胎滑移。

- **抓地走线**　保持 TC 开启，入弯前松油，沿半径 54 米的白圈以约 72 km/h 入弯，再轻给油稳住车速。入弯过快仍会超出轮胎抓地极限。
- **手柄漂移**　关掉 TC 和 ESC，沿白圈在二挡约 70 km/h 入弯，油门约 45%。车尾甩开后把摇杆推向反方向约七成，稳定后将油门慢慢收至约三分之一。车尾开始回正时跟着减小反打。如果已经升到三挡，起漂需要再多给些油。
- **开 TC 起漂**　E46 以约 44 km/h 沿西侧黄圈切线入弯。右弯保持 W，按 D 约 0.23 秒，开始转向时同时轻点空格约 0.1 秒。松开手刹和方向，车尾甩开后点 A 反打。左弯互换 A 和 D。
- **关 TC 起漂**　按 J 关闭 TC，保持 ESC 关闭。约 44 km/h 时按住 W，向弯内打约 0.3 秒方向，等车尾滑出后反打，省去手刹。
- **低速控车**　关 TC 后从静止按住 W 和 A 或 D 可以画甜甜圈。漂移时短按反方向键微调，保持 W 让车尾继续转，松 W 让后轮恢复抓地。想收住车尾，松油时配合短暂反打，旋转放慢后松方向。
- **直角弯救车**　车尾甩得太快时，松油、松手刹并朝弯外反打。右弯按 A，左弯按 D。车头旋转明显放慢时回正，等车身跟上出弯方向再给油。
- **维持定圆**　车尾开始滑动后，试着每秒点 W 四次，每次约 0.1 秒，反方向键约每秒点一次，每次约 0.15 秒。车尾甩得快就提早反打并收油，车身回正时减少反打。要缩小圈，缩短给油时间并用更短、更频繁的反打。要放大圈，增加给油时间并配合更长的反打。

[开 TC 的键盘定圆实机图](Docs/KeyCircle.jpg) · [漂移与走线实机对照](Docs/CircleComparison.jpg) · [双圈测试与限制](Docs/Validation.md#动力漂移与抓地走线) · [固定节奏输入测试](Docs/HeldCircleCheck.txt)

## 比赛和追逐

进入集结点中心 16 米内，降至 7.2 km/h 以下可报名，降至约 2 km/h 以下可进车库。追逐时无法报名和改车。三里屯冲刺倒计时结束后先往北，在第二个路口右转。白旗旁显示已通过的检查点数，错过要自行返回。冲线后追逐会继续。

**西城立交环赛**　从西环大道驶上北侧或南侧匝道，在四合院上方的棋格门架按 **F** 或手柄 **X** 报名。起点卡片右下角箭头指示起跑方向。北环向南发车，每圈约 1,107 米、39 个检查点。南环向北发车，每圈约 1,139 米、40 个检查点。两场均跑两圈，按顺序通过各检查点，再沿比赛方向过线。桥下的胡同可照常通行。自由驾驶和比赛时都有普通车辆。

**东环高架冲刺**　从 798 艺术区东侧的南口向东开，驶到棋格门架前减速，按 **F** 或手柄 **X** 报名。沿匝道爬升到 7.8 米高的桥面，连续左转后向西下桥，冲线后可直行返回园区。全程约 531 米，共 15 个检查点。比赛期间照常通车，注意桥上的对向车和下桥路口的横向来车。[路线说明](Docs/City.md#东环高架冲刺)

三里屯、望京和西城各有一辆巡逻车，最多两辆同时追捕。警车在 105 米内发现持续超速或明显逆行后会开始追缉。超过 100 km/h 持续 0.4 秒，或在明确的对向车道超过 45 km/h 持续 2.5 秒，都会触发警情。主动重撞巡逻车也可能触发警情，普通会车、报名和低速碰擦可以正常进行。地图打开时城市继续运行。被捕后游戏暂停，显示 **BUSTED** 全屏原画，扣除至多 300 CR。5 秒后车辆在三里屯集结中心满血重生，游戏自动继续。

驾驶时，右下角的开放弧形仪表显示实际转速、车速和挡位，左下角的圆形小地图标出比赛路线和附近警车。右上角用五颗星显示追缉强度，搜索阶段的进度条显示剩余脱逃时间。[冲刺实机图](Captures/Packaged/Sprint.png) · [夜间驾驶实机图](Captures/Packaged/NightMotion.png)

玩家、警车、对手、普通车辆和停放车辆各有 100 点独立血量。玩家承担原碰撞伤害的 33%，碰撞冲量不变。玩家血条常驻右下角。其他车辆受撞后在车顶显示血条，保持 3 秒，再用 0.5 秒淡出。再次碰撞会重新计时。追缉警车在右上角的血条同步显示和淡出。车身凹陷和机械损伤取决于撞击位置与强度。

**自动维修**　驶入任一集结区或穿过 8 处路边维修门架，车辆会在行驶中免费修复。比赛、追缉期间也有效。停留在区内不会反复修车，离开再进入可再次触发。桥下经过不会触发桥上的维修区。

**撞毁重生**　玩家血量归零时游戏暂停并显示 **WRECKED** 全屏原画。和被捕时一样，进度条按真实时间走满 5 秒，随后在三里屯满血重生，结束当前比赛、追缉和导航。撞毁不扣积分。致命碰撞和驶入维修区同时发生时，优先判定撞毁。

### 按键来源

按 [《极品飞车 不羁》PC 键位表](https://www.gamepressure.com/need-for-speed-unbound/controls/zf10707)的图标核对了 WASD、方向键、空格、C、M、H。另参考 [EA 的操作与辅助说明](https://www.ea.com/able/resources/need-for-speed-unbound)。[2005 版最高通缉](https://www.3h3.com/gl/80.html)默认用方向键行驶，[2012 版](https://www.gamepressure.com/needforspeedmostwanted2012/pc/zf4470)采用 A/D 加减速，左右键转向。这里采用较新的驾驶与环视布局，保留本项目的 F 确认、X 取消，以及手柄 LB 选择倒挡。

首次启动后，车型和已装外观、积分、个人最佳、震动和驾驶辅助设置使用 UE SaveGame 槽 JingDrive_01。中断赛事不续跑，重新启动回到三里屯。程序包和编辑器各自存档。改键见 [DefaultInput.ini](Config/DefaultInput.ini) 的 JingDrive.Bindings，修改源配置后重建包生效。运行包也可在用户 Saved/Config/Mac/Input.ini 同一节覆盖。没有游戏内改键页。

## 构建和验证

需要本机 UE 5.9.0、Xcode 和 Metal。默认引擎目录为 `/Users/Shared/Epic Games/UE_5.9`。可用 UE_ROOT 覆盖。打开 [工程](JingDrive.uproject) 时 Entry 是空白启动图，城市由 JDMode 的 StartPlay 构造，需要点 Play。

macOS 与 Windows 应用图标使用同一张[原图](Build/ApplicationIcon.png)。运行 `python3 Scripts/app-icons.py` 可生成 Mac 的 Xcode 图标目录和 ICNS，以及 Unreal Windows 构建所读的 [Application.ico](Build/Windows/Application.ico)。Mac 图标在 1024 像素透明画布中使用 824 像素的圆角内容区，霓虹图案填满该区域。

在项目根目录运行以下命令，构建 Apple Silicon 正式版并生成压缩磁盘映像与 SHA-256 校验文件。版本号取自 [DefaultGame.ini](Config/DefaultGame.ini) 的 `ProjectVersion`。

```bash
./Scripts/build.sh
./Scripts/package.sh --shipping
```

正式版位于 `Release/Shipping/Mac/Capital Racing.app`，磁盘映像位于 `Release/Shipping/`。导出时移除本地符号、Intel 架构和调试权限，并自动运行 `Scripts/check-shipping.sh` 检查资源、签名和测试入口。Shipping 不包含遥测面板和自动测试回放。

开发与回归测试使用以下命令，开发包会单独导出到 `Release/Mac/Capital Racing.app`。

```bash
./Scripts/build.sh
./Scripts/play.sh
./Scripts/package.sh
./Scripts/check-all.sh
```

最后一条依次运行独立包测试并自动关闭测试实例。也可用 `Scripts/check-package.sh` 加参数单独验证。用 `highway` 测起步限扭和 200 km/h 直路左右微调，`crash` 测警车碰撞、血条和维修，`inputs` 测转向输入和暂停菜单，`patrol` 测抓捕重生，`race` 测三里屯冲刺。`bridge` 和 `bridgenight` 关闭普通车流，分别验证白天和夜间的高架冲刺及两个接驳口。`west` 检查桥下通行及两条匝道，`northloop` 和 `southloop` 各跑两圈，`service` 验证驶过修车区和撞毁重生。`bridgeflow` 单独验证桥面会车，`traffic` 验证车辆碰撞。性能复验用 `smooth`、`smoothnight`、`crashperf`、`crashperfnight`，这四项关闭截图并锁定时刻。打包脚本使用 Xcode Stage 产生的带资源应用，通过资源检查和 codesign 验证后导出。旧包放在 Saved/QA。完整复验还可运行以下指令。

```bash
./Scripts/test-drive.sh
./Scripts/test-parking.sh
./Scripts/test-keyboard-drive.sh
./Scripts/test-high-speed.sh
./Scripts/test-corner.sh
./Scripts/test-drift-control.sh
./Scripts/test-power-circle.sh
./Scripts/test-held-circle.sh
./Scripts/test-street-brake.sh
./Scripts/check-package.sh corner
./Scripts/check-package.sh keycircle
./Scripts/check-package.sh donutsport
./Scripts/check-package.sh powercircle
./Scripts/check-package.sh gripcircle
./Scripts/check-package.sh title
python3 Scripts/test-title.py
./Scripts/test-street.sh
./Scripts/test-service.sh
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
- Review.cpp、HandlingReview.cpp 与 InputReview.cpp 只在测试参数启用时接管输入。普通驾驶由玩家决定跑线，按顺序过点。暂停菜单可传送回三里屯。
