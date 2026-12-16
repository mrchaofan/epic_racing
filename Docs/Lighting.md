# 昼夜光照、反射与声音

[日间](../Captures/Packaged/SunDrive.png) · [日落](../Captures/Packaged/Sunset.png) · [暮色](../Captures/Packaged/Twilight.png) · [夜间](../Captures/Packaged/NightDrive.png) · [清晨](../Captures/Packaged/Dawn.png) · [午后](../Captures/Packaged/Noon.png)

## 选择时刻

默认从 14:21 开始，现实约 24 分钟经过一个游戏日。自由驾驶时，按 **N** 从日间快进到 21:15，从夜间快进到次日 12:45。按 **P** 暂停或恢复时钟，锁时不暂停驾驶。快进会完成当前过渡，随后沿用锁定状态。按 **F9** 切换界面。

固定时刻复查同一场景时，用 `-JDHour` 指定十进制小时，`-JDLockTime` 锁时。要观察完整周期，可去掉锁时参数并用 `-JDDayMinutes` 设置每日时长。例如，夜间锁时和加快昼夜循环可分别这样启动。

```sh
Scripts/play.sh -JDHour=21.25 -JDLockTime
Scripts/play.sh -JDHour=5.25 -JDDayMinutes=6
```

## 天空与城市

[时钟](../Source/JingDrive/DayClock.h)固定纬度和太阳赤纬，按小时计算太阳方向、天色和车灯开度。[天空材质](../Scripts/atmosphere.ush)用同一方向绘制太阳圆盘和暮光，夜间叠加月亮与星点。云层使用照片提取的静态遮罩，月亮位于太阳反方向。这里没有真实历法、月相或实时天气。

[世界光照](../Source/JingDrive/World.cpp)让日光方向、强度和色温跟随太阳，近处使用接触阴影和三段级联阴影，覆盖约 165 米。入夜后日光降至零。天空光使用固定 HDR 环境贴图，随天色调整强度与颜色，另有一盏无阴影方向光补暗部。指数高度雾从约 34 米处开始，密度和散射色随时刻改变。

[城市夜景](CityLights.md)根据相机位置选择近处路灯，远处用路面光斑与立面自发光延续街道轮廓。可对照[三里屯夜街](../Captures/Packaged/Night/Street.png)、[望京办公楼](../Captures/Packaged/Night/Wangjing.png)和[798 咖啡馆](../Captures/Packaged/Night/Cafe.png)。[远景](../Source/JingDrive/City.cpp)以半径 7.8 千米的图带布置楼群与山脊，夜间窗光按照片轮廓裁切。近处另有立体山丘、建筑和枝叶网格。画面按驾驶视角合成，不能用于还原实际地理视野。

## E46 与道路

[相机](../Source/JingDrive/Driver.cpp)关闭自动测光，按天色调节曝光补偿和泛光，使用时间抗锯齿、屏幕空间反射及环境遮蔽。车底另有一张固定尺寸的近场遮蔽贴图，随车体移动，在侧裙和轮下压暗地面。

E46 会在白天停车稳定后或车库预览时采集周围街景。采集点在车体原点上方 1.21 米，HDR 立方体贴图每面 256 × 256 像素。采集排除自身车体、动态阴影、半透明、后处理、屏幕空间反射和环境遮蔽。首次采集后，三里屯主街需距上次采集点至少 24 米，外围至少 55 米，才会在下次满足停车条件时刷新。行驶中沿用上一次采集或默认环境，借助屏幕空间反射表现附近物体。屏幕外的倒影可能落后于车位。

深夜暂停六面采集。[车漆和透镜](../Scripts/night-reflection.py)随天色混入夜景 HDR。玩家车辆的[近光投影](Headlamps.md)照到路面、车辆和建筑上。E46 的[尾灯](../Source/JingDrive/TailOptics.inl)有反射芯、细纹法线和半透明外罩，红色示宽灯在制动时增亮，白色倒车灯单独控制。可在[引擎盖视角](../Captures/Packaged/NightBeam.png)观察沥青反光，在[后方视角](../Captures/Packaged/NightRear.png)观察车灯和车漆。

## 素材与重建

- Grzegorz Wronkowski 的 [Modern Evening Street](https://polyhaven.com/a/modern_evening_street) 用于天空补光与日间环境反射。
- Greg Zaal 与 Jarod Guest 的 [Kloofendal 48d Partly Cloudy](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky) 提供云层遮罩原图。Greg Zaal 的 [Modern Buildings Night](https://polyhaven.com/a/modern_buildings_night) 用于夜间车身反射。作者与校验值见[昼夜素材清单](../Data/Lighting/day-sources.json)。
- Alex Radosnov 的 [Shanghai Riverside](https://polyhaven.com/a/shanghai_riverside) 与 [Shudu Lake](https://polyhaven.com/a/shudu_lake) 提供城市和山区轮廓。树叶、树皮、铺装和建筑贴图见[景观素材清单](../Data/Scenery/sources.json)。
- 上述 Poly Haven 资源按 [CC0](https://polyhaven.com/license) 取用。[基础照明脚本](../Scripts/lighting.sh)仍会写入采用 Sergej Majboroda 与 Jarod Guest 的 [Evening Road 01 Pure Sky](https://polyhaven.com/a/evening_road_01_puresky) 的初始天空材质。重建后要按[三里屯说明](Sanlitun.md#复建与取证)恢复昼夜天空、立面和车辆材质。
- HUD 数字使用 The Barlow Project Authors 的 [Barlow Condensed](https://github.com/jpt/barlow) Bold Italic 和 SemiBold，许可见 [SIL OFL 1.1](../Content/Type/OFL.txt)。中文采用引擎字体回退。

## 声音

[Mixer.cpp](../Source/JingDrive/Mixer.cpp) 按点火频率、转速和负载合成引擎与进气声，叠加换挡卸载、风噪、轮胎滑移、喇叭和警笛。碰撞声根据速度变化与切向滑动混合冲击和刮擦。当前未使用多层实录采样、分区环境混响和配乐。测试范围与性能见[验收记录](Validation.md)。
