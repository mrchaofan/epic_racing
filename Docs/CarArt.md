# 车辆美术和装配

[独立包前脸与双圆透镜](../Captures/Packaged/Nose.png) · [轮组近景](../Captures/Packaged/Rim.png) · [车尾及侧围](../Captures/Packaged/E46.png)

## 首车与素材

以 [BMW M GmbH 的 2001 M3 GTR Strassenversion 档案](https://www.bmw-m.com/en/topics/magazine-article-pool/bmw-m3-gtr-strassenversion.html)为动力基准。四升 V8、258 kW、365 N·m、整备质量 1,350 kg。造型设定为公路版基础上的宽体改装车，加入侧排气和架高尾翼。性能曲线和赛道外观均含设计假设，不能作为原车复原或厂商认证。

基础壳体来自 [Márcio Meireles（MMC Works）的 BMW M3 E46](https://sketchfab.com/3d-models/bmw-m3-e46-f1b00ff37d504629b10031da32bc7497)，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。全车库的作者、模型版本、下载链接、校验值、修改说明见 [Credits.md](../References/Vehicles/Credits.md)，分发衍生数据时应一并提供。

Blender 离线脚本重设了车身尺度、轮拱、轮罩和侧围，重组几何与材质。双条偏心蓝色拉花、切面侧图形、风道百叶、尾翼、前唇、侧出排气、扩散器、虚构车牌、尾灯压纹、后窗加热线和胎肩为项目制作。默认轮圈、卡钳和制动盘从同一份 E46 授权网格重新拆分、调整轴心和尺寸。车身未使用模型自带的贴图。车身圆标和车型标作本地车型辨识，使用脚本绘制，商标权属于原权利人，不属于模型的 CC BY 授权。[号牌](Plates.md)使用虚构字母数字、褪色印字和积尘纹理。外壳上的百叶为造型件，未模拟穿透气流。已用 UE 运行检查基本装配与动态改装，离线建模检查不作为游戏画面验收。

## 坐标、分件和改装

- 引擎单位为厘米。车体原点在前后轴中心之间的地面投影，+X 朝前，+Y 朝右，+Z 朝上。E46 轮轴位置 X 为 ±136.55 cm、Y 为 ±80 cm、Z 为 33.1 cm。其他车从对应动力学配置读取轴距、轮距和轮半径。
- 详细车身按同一原点对齐，装配时按部件名分为独立的可替换组件。E46 的 28 组外壳与内饰包含 Unibody、Doors、Bonnet、Decklid、Fenders、FrontBumper、RearBumper、Glass、FrontOptics、RearOptics、Interior、Sills 等，两侧车门在同一组，尚未制作单侧开启铰链。GT_Wing 包含翼片、端板和底座，拆装会整体生效。
- 四个 Upright 枢轴以 FL、FR、RL、RR 排列。前轮和物理模型共用[转向几何](../Source/JingDrive/SteeringGeometry.h)。前轮中心转角在 33.46° 以内时采用阿克曼几何，内轮转角更大。此后两轮转角差逐渐减小，到 50° 时两轮平行。Demon 的大尺寸前轮更接近轮拱内衬，转角上限为 50°，其他车型为 52.5°。卡钳跟随转向，轮胎、轮圈和刹车盘跟随 RollingHub 的轴转角。车身跟随悬架俯仰和侧倾，平路轮轴落地，暂未实现逐轮路面起伏求解。车体外观禁用物理碰撞，行驶接触由驾驶代码的车体扫掠处理。
- 兼容性由导出数据中的部件和材质槽决定。目前 12 款车型中，编号 00、01、02、03、04、08、09、10 的 8 款有 GT_Wing 分组，支持独立拆装尾翼。Paint 槽可换银灰、红橙、青绿三种底色。三套轮圈分别为银色双辐、石墨六辐和铜色多辐。E46 的默认轮圈使用重新装配的独立铸造轮组，另两组保留改装造型。MX-5 NA 将第一套替换成八辐四孔设计。制动、悬架、轮胎与动力参数属于物理配置，视觉更改不会修改抓地或下压力。
- 全车读入详细外壳，玩家与对手保留独立组件，停放车辆、社会车和警车按材质合批。两台[巡逻车](Patrol.md)使用独立的五门车身、顶灯和十辐轮组。启动参数 `-JDProcedural` 可测试缺失详细文件时的降级路径。当前缺少分距离自动 LOD，全车库尚未普及专用轮组、透明玻璃和细部内饰。

## 重建和检查

项目附带预生成网格。修改源模型时在项目根目录执行以下命令。需要安装 Blender 5.2，并保留授权的 GLB 源文件。如果只解压了里程碑快照，可按 Credits.md 的链接取回对应版本。

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/carart_e46.py
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/export_fleet.py
Scripts/test-carart.sh
```

`carart_e46.py` 同时导出车身、轮组和局部遮蔽数据。`export_fleet.py` 处理编号 01 至 11，内部会分别调用 `miata_fix.py` 和 `audi_fix.py` 处理 MX-5 与 R8。

`Scripts/carart_mesh.py` 将同一部件同一材质的三角形合并为一个 section。文件 `Content/Art/Car0.jdmesh` 使用 JD01 小端格式，含 28 组部件、57 个材质段、407,834 个顶点和 398,822 个三角面，不含运行时轮组。运行时在 `Source/JingDrive/CarArt.cpp` 检查段名、材质索引、数组长度、顶点值和索引边界。车身和轮圈的基本参数为颜色、粗糙度、金属度和自发光强度。制动时改变 Stop 槽亮度。

### 漆面与反射

E46 保留银灰底色与偏心蓝色拉花。车漆使用 M_JDE46Panel，反射杯、透镜、尾灯和内饰使用 M_JDE46Finish。清漆与底漆分别控制粗糙度，脚本导出金属颗粒、漆面微法线、制动盘车削纹、胎肩字模、转向灯棱镜和尾灯反射单元。表面贴图的 R、G、B 通道分别控制线性反射率、粗糙度变化和相对发光强度。制动和倒挡分别点亮原车弧形灯组上的红色与白色区域。M_JDE46Glass 分别控制车窗、透明灯罩，保留内饰和后排座椅。

前灯取消了额外绘制的白色发光环和实心盖，改用模型内的凹面反射杯、曲面透镜和圆角金属压圈。雾灯的外罩与主灯外罩共用半透明材质，日间雾灯与远光灯关闭。外侧转向灯使用纵纹棱镜和低饱和琥珀色。主灯 11,282 个内部顶点沿车身纵向与外罩相交测试，最小净距约 2.16 厘米。该测试只检查装配位置。

玩家、对手、交通车、停放车辆和巡逻车的车漆共用车身局部尘层。灰尘聚在轮拱、侧裙与前后包围下沿，轮后飞溅逐渐淡入车门。顶点色 G 控制积尘位置，R 保留 E46 的局部遮蔽。1.25 米平铺掩模区分浮灰和较深的泥点，改变车漆颜色、粗糙度和反射强度。巡逻车的尘层较淡，尘纹跨过涂装拼接处连续投影。车身尘土目前是静态细节。

`Car0.jdao` 对漆面和拉花顶点烘焙近场遮蔽，每点采样 24 条半球射线，最大距离 21 厘米。文件含 JD01 车身校验码，车身更换后若不匹配会自动停用该层。`E46Wheel.jdmesh` 每轮包含五个材质段、68,382 个三角面，按同源授权进行重组及转轴修正。轮组与车身分开导出。刹车卡钳只随转向节摆动。两侧轮罩补回底板缩窄后露出的内衬。

[Driver.cpp](../Source/JingDrive/Driver.cpp) 中的 `ReflectStreet` 只为玩家驾驶的 E46 采集街景。场景刚载入时使用 modern_evening_street 环境。模拟时间达到 0.6 秒后，在车辆原点上方 121 厘米采集每面 256 × 256 的 HDR 立方体贴图。2026-12-16 的 UE 日志记录 E46 有 14 个材质实例接收这张贴图。

初次采集或重置后，纵向速度绝对值超过 8.5 m/s 时推迟更新。低速时，X 的绝对值小于 80 米且 Y 的绝对值小于 540 米的街区内，每离开上次采集位置至少 24 米更新一次，其他地区的阈值为 55 米。采集时排除本车、透明层、动态阴影、后处理、屏幕空间反射、环境光遮蔽和动态模糊。主视图仍有屏幕空间反射。高速经过橱窗或转角时，屏幕外景物的倒影可能滞后。

其余车型的漆面使用 M_JDFleetPanel，其他部件沿用 M_JDHero 或各自专用材质，M_JDCar 提供基础备选。

### 轮胎和轮圈

[轮胎断面](../Source/JingDrive/TireProfile.h)的最大橡胶半宽为 13.10 厘米，MX-5 横向缩放至 0.784 倍。四道纵向排水沟由几何向内凹进 5.18 毫米，细小横槽、胎肩字样和压纹由法线表现。玩家和对手的轮胎周向各分 112 段，巡逻车为 64 段，停放车辆和普通交通车为 36 段。E46 默认轮圈保留独立网格，其他通用轮圈采用带圆角的弧面轮辐。

M_JDTire 使用两张 4096 × 1024 图集，颜色图的 Alpha 保存粗糙度，法线图使用 BC5 压缩。胎侧和沟槽中的尘土随轮胎转动，属于预设磨耗。车漆薄尘、轮胎磨耗和滑移时产生的[轮下烟尘](TyreEffects.md)各自独立。[轮胎测试](TyreCheck.txt)覆盖 12 款车型、两种精度的轮胎断面及不同地表下的发烟条件。

### 材质重建

先导入场景照明资产。共享贴图和材质由 `python3 Scripts/carart-textures.py`、`Scripts/carart-materials.sh` 生成。E46 专用源图位于 [Data/CarArt](../Data/CarArt)，使用 NumPy、Pillow 和本地 macOS 字体生成，未打包字体文件。以下命令重建 E46 基础材质、前灯纹理、全车库漆面和轮胎材质。

```sh
python3 Scripts/e46-textures.py
Scripts/carart-materials.sh "$PWD/Scripts/e46-materials.py"
python3 Scripts/carbody-textures.py
Scripts/carart-materials.sh "$PWD/Scripts/carbody-materials.py"
python3 Scripts/tire-textures.py
Scripts/carart-materials.sh "$PWD/Scripts/tire-materials.py"
Scripts/test-tyres.sh
```

### 轮拱间隙检查

`Scripts/test-carart.sh` 默认检测 E46，也可传入车型索引。[检查程序](../Scripts/audit-carart.cpp)对外壳三角形作重心插值采样，网格步长不超过 2 cm。前轮从左满舵到右满舵等距取 129 个转角值，另加两侧的阿克曼过渡起点及平行转向起点，共 133 个。Demon 在平行转向起点已达到限位，去重后为 131 个。轮胎按半宽 13.6 cm 的圆柱包络计算，较窄的 MX-5 NA 使用 10.7 cm。悬架垂直运动在 ±72 mm 区间取最近点。

完整的 12 款车和巡逻车共检查 3,476,421 个轮区采样点，未发现侵入。E46 的 268,768 个采样点中，最小余量约 2.3 mm。`Scripts/test-dent-clearance.sh` 另对每种车壳施加 5 个不同位置、法向速度变化 25 m/s 的单次撞击。65 组变形车壳共检查 17,487,831 个采样点，也未发现侵入。完整和变形车壳的最小采样间隙均约 0.8 mm。

可对照 [E46 日志](CarArtCheck.txt)、[车队日志](Dynamics-fleet-clearance.txt)与[巡逻车日志](PatrolCheck.txt)。上述检查属于静态抽样，未覆盖悬架行程与台阶、俯仰叠加的所有姿态或连续撞击后的变形。

### 实机复核

[UE 游戏模式](Inputs.log)和 [Mac 独立包输入检查](Packaged-JDInputs.log)均记录 84 项通过，包括车库预览、撤销、漆面、轮圈和尾翼的保存重载，以及全部 12 款车的起步。可对照起步时的[前脸](../Captures/Packaged/Front00.png)、[侧围](../Captures/Packaged/Side00.png)及[车尾](../Captures/Packaged/Fleet00.png)。起步画面里的烟尘会遮住部分侧围，灯具和轮组请以页首的静态近景为准。高光和抗锯齿仍会影响远处的车牌和字标。MX-5 NA 有独立挡风玻璃和尾灯材质，可对照[常态](../Captures/Packaged/MiataLens.png)、[刹车](../Captures/Packaged/MiataBrake.png)和[倒车](../Captures/Packaged/MiataReverse.png)。[早期模型修复报告](ModelRepair.md)保留历史画面和修复原因。
