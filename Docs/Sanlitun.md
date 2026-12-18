# 皇城竞速 · 三里屯与 E46 试驾

[键盘操作图](../Captures/Sanlitun/Controls.jpg) · [起步路口](../Captures/Packaged/Arrival.png) · [日间街景](../Captures/Packaged/Street.png) · [夜间街景](../Captures/Packaged/Night/Street.png) · [车尾](../Captures/Packaged/E46.png) · [车头](../Captures/Packaged/Nose.png)

## 试驾路线

打开 本地打包后的 `Release/Mac/Capital Racing.app`，在三里屯集结点停车按 **G** 进车库。第一行选 BMW M3 GTR E46，按 **F** 安装并保存。按住方向键环视车身，松开恢复原镜头。按 **C** 切换跟车距离与引擎盖视角，按 **F9** 隐藏或恢复界面。

1. 停在起点，观察[前轮与侧裙](../Captures/Packaged/Rim.png)。按 **N** 从白天快进至夜晚，待天色稳定后按 **P** 锁时。转向[斜前方](../Captures/Packaged/NightFront.png)查看透镜亮芯与外罩高光。
2. 沿主街向北开，高速时短按 **A / D** 或轻推左摇杆微调。第二个路口右转，按住 **D** 或加大摇杆行程可获得更大的舵角。开着 TC 带油过慢弯时，后轮仍能轻微打滑。想稳住走线，入弯前松油，出弯再加速。用[引擎盖视角](../Captures/Packaged/NightBeam.png)观察灯光扫过沥青颗粒、接缝和标线。换回[跟车视角](../Captures/Packaged/NightMotion.png)，观察车尾在路灯下的反光。按 **N** 可再快进至白天。
3. 松开 W，按住 **S** 刹停后自动倒车。松开 S，按住 **W** 逐渐刹停再前进。两种换向都无需重新按键。手柄按住 **LB** 选择倒挡后用 **RT** 给油，松开 **LB** 后按 **RT** 恢复前进。比较夜间示宽灯、制动增亮和单独的白色倒车灯。按 **P** 可恢复时间流逝。

自由驾驶时按 **M** 或 **Tab** 打开地图，用方向键选择目的地，按 **F** 确认。

| 去处 | 操作和观察点 |
|---|---|
| [漂移练习场](../Captures/Packaged/PowerSlide.png) | 从集结点经南墙开口进场，路程约 581 米。选 E46 等后驱车测试动力侧滑，观察车尾和[胎印](../Captures/Packaged/DriftTracks.png)。 |
| [望京](../Captures/Packaged/Wangjing.png) | 沿东线驶入三塔和[科技园](../Captures/Packaged/Campus.png)之间的主干道。夜间可观察[办公楼窗光](../Captures/Packaged/Night/Wangjing.png)。也可回三里屯集结点按 F 报名冲刺赛。 |
| [798 艺术区](798.md) | 选择「798 艺术区 · 刺猬咖啡」。三处入口相通，可绕行到锯齿厂房、管廊和火车广场。咖啡店设有局部实体陈设，不能下车进店。 |
| [长城观景台](../Captures/Packaged/North.png) | 北望山体和城墙，掉头[南望城区](../Captures/Packaged/South.png)。离开山道铺装后抓地力降低，轮下出现尘土。 |
| [狗头墙绘](../Captures/Packaged/Wall.png) | 沿 X 约 495 米的道路向南至尽头。墙绘由原创喷绘、旧水泥、雨锈和纸张叠加。此处没有独立导航选项。 |

## 样板内容与局限

- [E46](CarArt.md) 使用社区普通 M3 外壳改装，动力参照 GTR 公路版。近光透镜、反射杯和透明罩分别着色。尾灯内芯沿车尾曲面铺设纹理。轮胎主沟槽采用实际几何，胎侧压纹和细沟由法线表现。车漆有清漆高光、细微粗糙度变化和预制积尘。碰撞会留下局部凹痕与擦伤，未模拟长期积污和洗车。
- [街面和楼体](City.md)包括扫描沥青、修补层、磨损标线、井盖、路缘、沿街橱窗和树冠。白天停车稳定后，E46 会采集周围街景辅助[车漆反射](Lighting.md)。[夜间](CityLights.md)用近处点光源、远处路面光斑和店面自发光组合照明。外围楼体与叶簇有重复，远景轮廓使用属都湖与上海河岸的照片合成。街区为压缩布局，没有逐栋测绘。
- [制动与驱动](Dynamics.md)按各轮的滑移和载荷计算。W 和 S 可以同时使用，行车制动仍作用于前后轮。在练习场用 E46 从静止全油门起步，可以观察后轮打滑和烟痕。[轮下烟尘](TyreEffects.md)
- 右下的轮位图、盾牌和闪电分别显示轮位损伤、剩余车况和可用动力。严重碰撞可出现[火花、碎片和蒸汽](ImpactFX.md)。按 **T** 查看引擎、冷却和各轮损伤。回到自由驾驶后，可在任一集结点停车按 **G** 进车库免费维修。
- [警车](Patrol.md)基于 Civic Type R FK8，使用专用外壳、轮组和警灯。普通会车和轻微碰擦不会直接引发追逐，持续超速、逆行或主动猛烈撞击警车可触发[警情](Pursuit.md)。受损警车的状态列在右上追逐面板下方。巡逻车与社会车仍使用简化的导航和驾驶模型。

## 复建与取证

`Content/Art` 下已保存材质、网格和图集。普通编译和打包无需重新导入。要从当前工程已有的基础资源重新生成街景、昼夜和车辆材质，可在项目根目录依次执行以下命令。离线图像脚本需要 Python、NumPy 和 Pillow。各 UE 导入步骤依赖前一步的资源。

```bash
python3 Scripts/scenery-textures.py
python3 Scripts/road_pbr.py
python3 Scripts/road_detail.py
python3 Scripts/road-weathering.py
python3 Scripts/skid-texture.py
python3 Scripts/time-textures.py
python3 Scripts/city-night-textures.py
python3 Scripts/panel-scuffs.py
python3 Scripts/optical-textures.py
python3 Scripts/headlamp-textures.py
python3 Scripts/tail-textures.py
for script in scenery-materials foothills-materials road-materials skid-material \
              day-materials city-night-materials city-spill-material \
              building-weathering day-reflections night-optics-import; do
    Scripts/carart-materials.sh "$PWD/Scripts/$script.py" || break
done
```

道路材质脚本会刷新 `T_JDRoadWeather` 遮罩。其他既有道路贴图的源图若有变更，需要在 UE 中重新导入。基础沥青法线由 `night-optics-import.py` 单独刷新。只调整该法线时，运行 `python3 Scripts/road_pbr.py --tarmac-normal-only` 和 `Scripts/carart-materials.sh "$PWD/Scripts/tarmac-normal.py"` 即可。[道路材质脚本](../Scripts/road-materials.py) · [沥青法线导入](../Scripts/night-optics-import.py)

如果重建了 798 厂房、咖啡店或涂鸦墙的原始材质，请在这些材质就绪后再执行 `building-weathering.py`。[建筑材质脚本](../Scripts/building-weathering.py)

原始作者和来源见[车辆](../References/Vehicles/Credits.md)、[沥青](../References/Asphalt/Credits.md)、[建筑](../Data/CityReference/sources.json)、[景观](../Data/Scenery/sources.json)和[天空与反射](../Data/Lighting/day-sources.json)。复查独立包时，`Scripts/check-package.sh drive` 记录起步和倒车，`cycle` 记录昼夜变化，`survey` 与 `night` 分别采集固定机位。常规驾驶界面与专用巡览机位的区别见[取景脚本](../Source/JingDrive/Review.cpp)。构建步骤见 [README](../README.md)，最新试驾、制动和性能结果见[验收记录](Validation.md)。
