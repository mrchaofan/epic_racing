# 皇城竞速 · Capital Racing 阶段验收 · 2026-12-16

本次采用 UE 5.9.0 CL 61469031、Apple M5 Pro 24 GiB、macOS 26.7.1，Mac arm64 Development 本地签名版。工程的[原始目标](Brief.md)包含完整赛车游戏的多项能力，下面按实际能玩的内容和验证范围记录。[启动与操作](../README.md) · [样板试驾](Sanlitun.md) · [08 号检查点汇总日志](Packaged.log)

## 手动反打、街具碰撞与 HUD

- 键盘与模拟手柄验证松手回正、转向方向和侧滑时的额外转向行程。在 80 km/h 已经侧滑的状态下，满反打可以迅速压低横摆，持有过久也会将车辆转向另一侧。踏板请求直接向传动与制动模型传递，换向测试中行车制动扭矩为零。[直接输入回归](Dynamics-direct-results.txt)
- TC 和 ABS 默认开，ESC 默认关，三项设置独立保存。E46 干地全油门起步的累计驱动轮纵滑由 6.896 降到 0.540 滑移率·秒，踏板请求始终为 100%。E46 前进侧滑对照中，ESC 对外侧前轮附加制动，0.5 秒横摆幅值由 58.59 降至 51.89°/s。[控制器回归](../Tests/DriveTests.cpp) · [包内开关与存档回放](Packaged-JDInputs.log) · [遥测实机图](../Captures/Packaged/DriverAssists.png)
- E46 练习场回放以全油门和满右舵完成 765.2° 连续动力侧滑，未踩制动、无碰撞。55 km/h 键盘出滑回放的反向横摆约 0.53°/s，终点侧偏约 0°。[甜甜圈](Packaged-JDDonutTest.log) · [出滑](Packaged-JDDriftTest.log)
- 树干、灯杆和其他已标记的小型街具进入原有扫掠和冲量求解。E46 以约 32 km/h 分别撞上三里屯停车场灯杆和 798 的路树。碰撞后都反弹并保持 100.00 车况，机械部件与蒙皮完整，求解后两次记录的残余重叠均为 0.000 mm。道路测试 379 段中心线全部通过。[街具回放日志](Packaged-JDCrashTestProps.log)
- 驾驶 HUD 使用半透明底和发光青柠绿。右下开放弧形仪表显示实际转速、车速和挡位，圆形小地图绘制实际比赛路线和附近警车。仪表上方的六个图标和分段条显示发动机、制动、车轮、可用动力、冷却和整体车况。警觉亮一星，追缉亮两星，增援到场和追缉满 24 秒各加一星。追缉满 36 秒或逮捕进度达到 1.5 秒时亮五星。搜索压暗星标并显示剩余脱逃时间，脱逃显示对勾，被捕亮五颗红星。星级只反映现有追缉状态。[HUD 绘制](../Source/JingDrive/Dash.cpp) · [车况指标](../Source/JingDrive/DamageUI.inl)
- 车库用图标标出车型、车漆、轮毂和尾翼四行，保留可选项的实际名称。遥测分别显示牵引力控制的限扭比例、ESC 介入的轮位与扭矩，并保留独立的踏板、转角和各轮滑移读数。[HUD 绘制](../Source/JingDrive/Dash.cpp) · [车库](../Captures/Packaged/GarageAfter.png)
- UE 5.9 的 Metal 异步场景裁剪曾在自由驾驶回放中报缓冲上传断言。把场景更新改为串行后，两次带完整截图的回放都通过了起步、改装、地图、遥测和倒车。最终 Mac 包通过平台配置加载该设定，复验通过自由驾驶、街具和警车碰撞。关闭截图的日间碰撞回放在 720p 窗口中平均为 116.58 FPS，有两帧超过 33.33 ms。[Mac 配置](../Config/Mac/MacEngine.ini) · [自由驾驶回放](Packaged-JDTest.log) · [最终碰撞回放](Packaged-JDCrashTestImpact.log)

## 阶段记录

| 阶段 | 已完成及证据 | 仍有的缺口 |
|---|---|---|
| 0 预研 | [引擎启动](Stage0.log)、[开发计划](Plan.md)、[技术取舍](Research.md)。编译、加载 Entry、创建驾驶 Pawn。 | 仅验证这一台 Mac。 |
| 1 自由驾驶 | [行车](../Captures/Packaged/Drive.png)、[倒车](../Captures/Packaged/Reverse.png)、[遥测](../Captures/Packaged/Telemetry.png)、[数据](../Captures/Packaged/Drive.csv)。[模拟回归](Dynamics-direct-results.txt)覆盖直线、定圆、绕桩、松油、反打和不同帧率回放。 | 缺少实物手柄与震动体验测试、同胎同车遥测校准。悬架及碰撞采用简化模型。 |
| 2 游戏闭环 | [冲刺](../Captures/Packaged/Sprint.csv)有效过点 9/9，第二名[冲线](../Captures/Packaged/Finish.png)，奖励 600 CR。单独完成[超速追逐及被捕](Packaged-JDPatrolTest.log)。[街道测试](StreetCheck.txt)验证三场赛事可放弃、重报、漏点、结算防重、搜索与逃脱。 | 逃脱仅以控制视野的独立测试验证。仍有交通接触、避让与路口规则的简化。没有完整信号系统。 |
| 3 车身与街区 | [前后对比](../Captures/Sanlitun/BeforeAfter.jpg)、[车头](../Captures/Packaged/Nose.png)、[街区全景](../Captures/Packaged/District.png)、[改装前](../Captures/Packaged/GarageBefore.png)、[改装后](../Captures/Packaged/GarageAfter.png)、[竞赛界面](../Captures/Packaged/Countdown.png)。 | E46 以普通 M3 社区模型加装外观套件，动力参照 GTR 公路版。多数车窗仍为不透明材质，街区外沿有重复楼体和植被，声音采用合成方案。尚未达到全面 AAA 或实拍效果。 |
| 4 扩展 | [12 款车](../Captures/Fleet.jpg)、3 处集结点和 3 场点到点冲刺、798 艺术区、练习场。路网中心线长 39.1884 km，[比例尺图](CityMap.svg)和[游戏地图](../Captures/Packaged/Map.png)。 | 三里屯到望京西线仅做图检查及碰撞扫掠。另两场只验证赛事状态和 AI 路线。地图经过压缩，缺真实地下层、立交和分层匝道，未完成绕圈、山路计时和多路线比赛。 |
| 5 打包 | 本地签名的 `Release/Mac/Capital Racing.app`可独立启动。17 种运行模式完成回归，覆盖昼夜、警车碰撞和关闭截图的性能测试。 | 待做跨机长期稳定性、流送和分级画质验收。 |

## 输入与车辆

- 58 项按键、摇杆与扳机检查由 PlayerController 注入，覆盖报名、弃赛、改车保存、制动、重新按 S 倒车、W 切回前进、W+S 同时输入、方向键环视、地图菜单、LT 与环视同时使用，以及暂停、恢复、辅助切换和菜单内退出。手柄倒车分别检查 LB 选挡和 LB+RT 模拟油门，左摇杆按下检查辅助状态切换。[输入回放脚本](../Source/JingDrive/InputReview.cpp) · [独立包输入日志](Packaged-JDInputs.log)
- 每辆车在独立起步测试前重新初始化，采集 36 张车身图和 3 张 MX-5 NA 灯组特写。图鉴的 E46 采用自由驾驶静态机位，避开上个烧胎测试的残留烟雾。左右灯区在[制动](../Captures/Packaged/MiataBrake.png)和[倒车](../Captures/Packaged/MiataReverse.png)时均有明确的[像素变化](OpticCheck.txt)。这不构成所有车型全速完赛测试。
- E46 干燥铺装、120 Hz 模拟。从静止到 100.090 km/h 用 5.858 秒，松油并全力制动后用 2.567 秒、35.05 米停住，前轮各记录 34.7 米胶痕。速度高于 3 m/s 时未检测到锁死。[独立包制动测试](Packaged-JDBrakeTest.log)
- 驾驶回放覆盖手动反打、全油门起步时的后轮烟痕和土路扬尘。起步回放只施加油门，并检查车辆移动期间的后轮滑移、胎烟与两条后轮轨迹。[驾驶回放脚本](../Source/JingDrive/HandlingReview.cpp) · [漂移日志](Packaged-JDDriftTest.log) · [起步日志](Packaged-JDBurnTest.log) · [土路日志](Packaged-JDDirtTest.log)

## 道路、警情和性能

本轮独立 C++ 复验覆盖碰撞、钣金变形、驾驶动力学、昼夜时钟、交通与追缉、路网、轮胎，以及原始和受损车身的轮胎间隙。13 种车身轮廓通过 169 组高速扫掠配对、338 组擦边、338 组近失和 2,028 组旋转碰撞。镜像偏撞共 8,619 组，最大横摆角速度残差约 1.22 × 10⁻¹³ rad/s。持续推挤测试运行 600 个物理步，结束时车体间距为 0.400 mm，车况为 100。[碰撞记录](CrashCheck.txt)

测试以 25 m/s 的法向速度变化驱动 13 种车身的 5 处局部变形，车轮转角扫过 ±0.584 rad，悬架扫过 ±7.2 cm。约 1,750 万采样点中轮胎包络未被侵入，最小间隙为 2.0 mm。此项对应给定撞点、冲击强度与轮胎行程，运行 `Scripts/test-dent-clearance.sh` 可复查。[分件与凹陷](CarArt.md)

独立包碰撞回放从练习场起步，与一辆警车斜撞，停车维修后再撞混凝土障碍。偏撞后玩家车况降至 71.18，警车降至 76.92。玩家扭矩倍率约为 78%，警车发生横摆。维修恢复 100 车况和全部 21 个受损网格段。两次接触在求解后均未测得残余车体重叠。跟车镜头在已知门柱前回收 304.5 cm，贴近警车时立即抬高 50.0 cm 以避开车顶。[日间回放日志](Packaged-JDCrashTestImpact.log) · [夜间回放日志](Packaged-JDCrashTestImpactNight.log)

车身区段较大时，顶点变形分批并行计算，再由游戏线程按原顺序提交网格。用同一个可执行文件在 14:21 复跑，E46 首次撞击的变形处理从单线程的 28.75 ms 降至 23.83 ms，撞墙从 25.21 ms 降至 19.26 ms。两次对照的变形顶点数、位移峰值、灯具状态和车况一致。最终包复测的对应时间为 17.60 ms 与 16.86 ms。处理耗时只覆盖同步的游戏线程工作，整帧耗时还包括其他游戏和渲染工作。

[拓扑](CityCheck.txt)共 278 个节点，77,284 个有序点对均可通行。独立包每次先命中已知护栏，再用 4.26 × 1.82 × 1.12 米的车体沿 379 段中心线扫掠，0 段静态受阻。此检查不覆盖全车道宽度和所有转弯组合。每次还核对了 20 辆合批车身，其中两台为单独的 Patrol.jdmesh，并排查缺失车模或材质回退。

[冲刺](Packaged-JDRaceTest.log)完成 9/9 检查点，以第二名结算 600 CR。回放的最高目标车速约 96 km/h。[798 自由驾驶](Packaged-JDRouteTest.log)依次通过 13 个路径点，在模拟第 109.94 秒停在[刺猬咖啡门前](../Captures/Packaged/CafeArrival.png)。途中记录两次与巡逻车接触，警情保持为零。[独立警情测试](Packaged-JDPatrolTest.log)中，超速后警车追上停止的车辆，在模拟第 16.52 秒触发抓捕。普通会车、遮挡、逆行、超速及主动冲撞各有[独立用例](StreetCheck.txt)。

本机 1280 × 720 窗口，画质档 3，TAA、SSR、传统阴影、关闭 Lumen，帧率上限 120。串行启动，按 Tick 间墙钟时间计算，包含截图、渲染和系统调度，不包含启动阶段。内存为进程峰值物理内存。冲刺从倒计时结束计时，其他行程的性能采样从模拟第 11.4 秒开始。

| 场景 | 采样时长 | 帧数 | 平均 FPS | P99 帧时 | 最慢一帧 | 超过 50 ms | 峰值内存 |
|---|---:|---:|---:|---:|---:|---:|---:|
| [三里屯试车](../Captures/Packaged/Drive.txt) | 14.88 s | 1,446 | 97.21 | 24.88 ms | 242.45 ms | 6 | 4,373 MiB |
| [望京冲刺](../Captures/Packaged/Sprint.txt) | 75.38 s | 5,496 | 72.91 | 59.57 ms | 248.94 ms | 76 | 4,424 MiB |
| [798 自由驾驶](../Captures/Packaged/ArtTour.txt) | 98.78 s | 5,911 | 59.84 | 17.81 ms | 175.05 ms | 2 | 4,369 MiB |

08 号检查点的签名包复跑了以下四项。全部采用 720p 窗口、开启声音、关闭截图、固定时刻。冲刺从报名倒计时结束开始采样，碰撞从模拟第 1.65 秒开始。夜间冲刺另启用 UE CSV Profiler。

| 场景 | 平均 FPS | P99 帧时 | 最慢一帧 | 超过 33.33 ms |
|---|---:|---:|---:|---:|
| [日间望京冲刺](../Captures/Packaged/Smooth/Smooth.txt) | 113.84 | 12.22 ms | 71.27 ms | 5 / 8,488 |
| [夜间望京冲刺](../Captures/Packaged/SmoothNight/Smooth.txt) | 78.74 | 18.79 ms | 1,018.22 ms | 8 / 5,943 |
| 日间警车碰撞 | 59.94 | 18.19 ms | 39.63 ms | 2 / 952 |
| [夜间警车碰撞](../Captures/Packaged/ImpactNight/Crash.txt) | 60.00 | 17.85 ms | 30.05 ms | 0 / 953 |

冲刺两次均通过 9/9 个检查点。日夜冲刺平均超过 60 FPS，部分帧仍低于 30 FPS 底线。夜间最长一帧的 Slate 渲染记录为 1,010.19 ms，GPU 记录为 9.89 ms，游戏线程实际工作为 1.29 ms。该次采样计到的是窗口渲染阶段的等待，具体触发点仍待确认。强制全屏并指定 720p 的附加试验停在启动阶段，窗口模式已完成验收。[夜间逐帧数据](NightFrameTrace.csv)

[早期 15 秒视频](../Captures/JingDrive.mp4)使用同一条路线的独立录制，用固定 30 Hz 采集 450 帧并静音编码。该次起步触发警情，画面停在警车拦截处。
