# 轮胎精度与轮下烟尘

## 轮胎与轮圈

`TireProfile.h` 定义胎圈、护唇、胎侧、过渡胎肩和胎面。断面环绕轮轴形成滚动表面，胎冠保留车辆动力学给定的外半径。两侧最大橡胶半宽 13.10 cm，MX-5 沿用窄轮毂的 0.784 倍横向比例。四条主排水沟向胎面内凹 5.18 mm，中心离中线 2.25 cm 和 6.80 cm。横向切槽、斜向细纹和压字用法线表现。方向盘、转向节、制动卡钳及轮毂的旋转关系保持不变。

| 车辆 | 圆周分段 | 外侧胎肩 | 轮圈 |
| --- | ---: | --- | --- |
| 玩家、对手 | 112 | 20 个截面点 | E46 保留车模轮圈。普通双辐、六辐和多辐改为圆角弧面铸辐。MX-5 的基础款保留八辐造型 |
| 巡逻车 | 64 | 20 个截面点 | 独立十辐轮圈 |
| 停放车辆及其他交通 | 36 | 11 个截面点 | 简化的弧面轮辐 |

所有车的内侧胎肩使用 11 个截面点。每条轮胎的胎面与两侧胎壁共享同一材质段。`M_JDTire` 使用两张 4096 × 1024 图集，颜色图的 Alpha 通道保存线性粗糙度，法线图使用 BC5 压缩。图集上部为胎侧文字、模具环纹、擦痕和胎肩，下部为非对称胎块和纵横排水槽。左右轮从车身外侧看，位于轮胎上方的文字均正读。胎侧和沟槽的尘土随车轮一起转动，靠近地面和轮拱的遮蔽由像素相对轮心的高度决定。尘土为预设磨耗，不会在行驶中逐步堆积。

## 滑移与烟尘

`TyreEmission.h` 读取横摆角速度、转向、轮距、轴距、车身速度和各轮角速度，计算每个轮胎滚动方向及横向的地面相对速度。纵向滑动同时需要明显的滑移率和速度差。横向摩擦同时参考侧偏角与侧向滑动速度。法向载荷不足时抑制发烟。全油门起步时，后轮轮缘速度超过路面速度才会产生驱动胎烟。

每轮独立累积热量与发射频率。`RoadSurface.h` 在每个接地点区分硬质路面与松散地表。驶离山路沥青的车轮产生暖棕色浮尘和少量碎粒，铺装路面的重度滑移产生冷灰色胎烟。当前驾驶模拟独立按车身中心的地表分类调整抓地力，松散地面为铺装路面的 64%。因此仅单侧车轮越过路肩时可以先出现扬尘。

`FJDTyreEffects` 在车辆物理子步更新世界空间粒子。初速度取决于车速、轮缘速度和横向滑动，随后受尾流、风、上升及衰减影响。碎粒按抛物线落地。每帧按相机距离排序并更新一个批次，最多 224 个粒子、448 个三角形。闲置时隐藏整个组件。材质使用原创的 2048 × 2048 透明图集、顶点颜色及 26 cm 深度淡出。烟尘是小规模粒子模拟，未计算流体压力场、真实体积散射或建筑物绕流。

## 重建和验证

在项目根目录运行。离线图集脚本需要 Python、NumPy 和 Pillow，胎侧压字使用 macOS 的 Arial Narrow 及 DIN Alternate 字体。

```sh
python3 Scripts/tire-textures.py
python3 Scripts/tyre-clouds.py
Scripts/carart-materials.sh "$PWD/Scripts/tire-materials.py"
Scripts/carart-materials.sh "$PWD/Scripts/tyre-effects-materials.py"
Scripts/test-tyres.sh
```

[轮胎专项测试](TyreCheck.txt) 覆盖 12 款车型的轮廓、排水沟数量、滚动半径、普通行驶、松散地表、轻度滑移、抱死、轮胎卸载、侧滑和 E46 全油门起步。测试读取实际动力学代码，验证发射强度及轮胎轮廓尺寸。渲染效果另需在游戏内检查。轮拱穿插使用 `Scripts/test-fleet.sh` 的独立几何包络检测。

## 刹车痕迹与实机复测

[TyreTracks.cpp](../Source/JingDrive/TyreTracks.cpp) 在 120 Hz 物理步长内计算四个接地点。驾驶制动、抱死、手刹、驱动打滑和大侧偏都会留下不同深浅的胶痕，强度受轮载影响。转向时两条前轮轨迹分别按内外轮转角排布。痕迹在世界坐标中生成，不会跟着车移动。每段按照道路坡高贴合，离开铺装路面后断开。每批 192 段，共 24 批，写满后按批覆盖最早的痕迹。当前只记录玩家，退出游戏不保存。

[重刹](../Captures/Packaged/BrakeMarks.png) · [动力漂移](../Captures/Packaged/PowerSlide.png) · [漂移轨迹](../Captures/Packaged/DriftTracks.png) · [起步胎烟](../Captures/Packaged/Burnout.png) · [扬尘](../Captures/Packaged/Dirt.png)

用 `Scripts/test-handling.sh` 在编辑器运行四个测试，也可以对打包后的独立程序依次运行以下命令。日志记录烟和尘的累计发射量。

```sh
Scripts/check-package.sh brake
Scripts/check-package.sh drift
Scripts/check-package.sh burn
Scripts/check-package.sh dirt
```
