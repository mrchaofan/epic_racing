# 街区巡逻车

[右前视角](../Captures/Packaged/Patrol.png) · [左后视角](../Captures/Packaged/PatrolSide.png) · [追逐中亮灯](../Captures/Packaged/Siren.png) · [轮拱采样](PatrolCheck.txt)

## 车型与装配

三台巡逻车由 shindedhirendra780 的 [Honda Civic Type-R](https://sketchfab.com/3d-models/honda-civic-type-r-770a5c9b025449f59769d8cd27d915bb) 衍生，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。源文件、下载链接和哈希值见[车辆来源记录](../References/Vehicles/Credits.md)。本项目设计的车身图案、盾形标记和牌照均为虚构。

保留车库版 Car9 的独立外观。巡逻车从该车五门外壳移除高尾翼。两侧的三道门缝在减面时保留原始轮廓，车漆面按原模型的车身局部坐标保存角点法线。车身共 109,184 个三角形、15 个部件、18 个材质段和 67,148 个顶点，存于 `Content/Art/Patrol.jdmesh`。该数字不含运行时装配的轮组、牌照和灯架。载入时将车身按材质合批，轮子各自转动。[网格生成](../Scripts/patrol_mesh.py)

- 车门两侧、引擎盖和尾门采用四个独立投影区域，共用 2048 × 2048 贴图。两侧的蓝色横带在轮拱前收口。中英文标识和盾徽各留在一扇车门内，沿门缝留出底色，引擎盖标识置于中央较平整的区域。三里屯和望京巡逻车分别使用 [PT 0268](../Data/Patrol/T_JDPatrolPlate1.png) 和 [PT 0516](../Data/Patrol/T_JDPatrolPlate2.png)，西城巡逻车与车库版 Civic 共用 [DF K809](../Data/CarArt/T_JDPlate09.png)。三辆车均采用前后一致的[虚构号牌](Plates.md)。先发现玩家的车会成为领追车，`patrolUnit` 让牌照和动画状态始终跟随同一台车。
- `Patrol.inl` 负责车漆清漆层、深色反射玻璃、前灯光学纹理、顶灯座、警灯和十辐轮圈。[轮胎](TyreEffects.md#轮胎与轮圈)沿圆周分为 64 段，使用 M_JDTire 的胎面和胎侧纹理。玻璃为不透明反射材质，未制作透视座舱。灯条支脚按车顶局部高度放置，每台车用一个小范围无阴影点光源模拟红蓝光在邻近表面上的反射，追逐结束或车辆隐藏时关闭。
- `FCarArt::PatrolPose` 通过模拟速度、偏航角变化率和时间估算前轮转角、车身俯仰及侧倾。用 2.70 米轴距与 1.59 米轮距求左右前轮转角，[Street.cpp](../Source/JingDrive/Street.cpp) 按通用半径 0.33 米累计轮轴转角，显示时乘以 0.33 / 0.332 以匹配巡逻车 0.332 米的滚动半径。估算俯仰角小于 −0.003 rad 或车速低于 0.2 m/s 时点亮制动灯。动画由简化运动轨迹推算，不影响抓地、寻路或碰撞。车辆显示位置、航向和车轮转角在相邻物理步之间插值，巡逻车按 `patrolUnit` 取上一帧姿态。隐藏后重新出现或位置变化达到 1 米时直接使用新姿态。
- 可见巡逻车跟随[昼夜灯光](Headlamps.md)点亮前灯发光面、示宽灯与牌面。玩家车使用的近光投射灯与近处补光灯仅装在玩家车辆上。巡逻车的红蓝警灯单独受追缉状态控制。按 `N` 快进至昼间或夜间，`P` 暂停或恢复自然时间流逝。两键均不暂停巡逻或追逐。

## 巡逻与追逐

三台车分别从三里屯、望京和西城出发，沿各自的街区循环行驶。西城车沿四合院街区的地面道路巡逻。每次追缉最多出动两台，增援时优先派离玩家最后目击地点最近、能正常行驶的车辆。[追缉规则](Pursuit.md)同时适用于自由驾驶和比赛。游戏约每 0.1 秒对 180 米内的车辆检查视线，实际判罚要求同一辆巡逻车在小于 105 米、视线通畅时独立观察到玩家连续 0.4 秒超过 100 km/h，或连续 2.5 秒在明确的对向车道内以超过 45 km/h 逆行。练习场的 12 米宽连接路不判逆行，进入场地和漂移动作本身不会触发追逐，超速规则仍适用。

当玩家在同向直路上从后方快速接近时，追逐车辆尽量让行。横向目标受道路宽度约束，给路缘留出 1.3 米。该处理只针对相近朝向的直道，未模拟任意交叉口的车辆避碰。

追缉中只有实际参与的可见巡逻车点亮警灯。灯条按模拟时钟每秒切换八次红蓝相位，巡逻车的编号决定起始相位。车辆隐藏或追缉结束后关闭灯条和局部点光源。[Mixer.cpp](../Source/JingDrive/Mixer.cpp) 在追缉期间按最近巡逻车的距离合成双音警笛。玩家按住 `H` 鸣笛。鸣笛和普通会车均不会单独触发追逐。

## 从现有 Car9 重建

车轮共用[轮胎材质](TyreEffects.md#重建和验证)。在项目根目录执行以下命令。Blender 读取现有 `Content/Art/Car9.jdmesh`。纹理脚本使用 Python、NumPy、Pillow 及 macOS 的黑体与 DIN Alternate 字体，字体文件未打包。

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/patrol_mesh.py
python3 Scripts/patrol_textures.py
Scripts/carart-materials.sh "$PWD/Scripts/patrol-materials.py"
Scripts/test-carart.sh 9 Content/Art/Patrol.jdmesh
Scripts/test-street.sh
```

## 验证

- 在 ±0.584 rad 转向、±7.2 cm 垂直行程的保守轮胎包络内，对更新后的车身轮区采样 159,023 点，未发现穿入，最小余量 2.1 mm。[轮拱采样](PatrolCheck.txt)
- [街道检查](StreetCheck.txt)覆盖第二台与第三台车发起追逐时的编号保持与视野交换、就近增援、两车追逐上限、返回原辖区、同向超越、超速和逆行的临界条件，以及搜索、逃脱和停车被捕。
- UE 5.9 的 `Scripts/play.sh -JDPatrolTest` 使用油门和刹车输入验证[超速追逐](../Captures/Packaged/Pursuit.png)、[警灯](../Captures/Packaged/Siren.png)与[停车被捕](../Captures/Packaged/Busted.png)。[独立包复测](Packaged-JDPatrolTest.log)同时核对被捕画面暂停 5 秒后的重生位置和余额。[测试汇总](../Captures/Packaged/PatrolTest.txt)与[遥测记录](../Captures/Packaged/PatrolTest.csv)来自独立包。
- 追逐回放使用的是程序生成的玩家输入。玩家使用[四轮动力学](Dynamics.md)，巡逻车使用道路寻路与简化运动控制。此次检查覆盖单条路线，无法证明所有交叉口都能避碰，也未用实车数据校准巡逻车操控。
- `Scripts/check-package.sh patrol` 可在独立包中复测。脚本按 [CSV](../Data/Roads.csv) 核对道路总数与中心线扫掠结果，检查常规回放的 21 台合批车身中有三台载入 Patrol.jdmesh，并核对五张截图和两份行程记录的更新时间。若详细外壳缺失、退回程序化模型，检查会失败。
