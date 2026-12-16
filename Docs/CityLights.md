# 城市夜景照明

三里屯商街、望京、798 和胡同都跟随同一个太阳时钟。白天沿用商店和楼窗原有的颜色、粗糙度与反射。太阳落下后，招牌字面、店内陈设、办公室照明和灯具逐渐变亮，玻璃外侧的日间环境反射减弱。夜间街灯提供近处的路面照明和车漆高光，远处保留连续的灯池。山路没有铺设城市路灯，集结点停车区单独照明。

| 地点 | 可观察的细节 |
| --- | --- |
| 三里屯 | 八组不同色温的店面与灯箱，转角挂招、街边信息灯箱、树冠受光、集结点四角方灯和桥下照明 |
| 望京 | 弯曲幕墙上的办公室明暗变化、塔身浅蓝灯带、园区暖色檐口、发光字、公交站和步道照明 |
| 798 | 厂房高窗、大门和画廊下照灯、烟囱顶端红色标灯、咖啡店楼上楼下及雨棚暖光 |
| 胡同 | 门楼红灯笼、局部亮起的格栅窗、窄巷低杆灯 |
| 练习场 | 入口灯柱和围栏外的六组泛光灯，中央仍由车灯和环境光照明 |

## 运行方式

[World.cpp](../Source/JingDrive/World.cpp) 把当前天色和相机世界位置传给 `UpdateCityNight(AActor* District, float Darkness, const FVector& Viewer)`。天色从白天的 0 过渡到夜间的 1。相机位置使用 UE 厘米，灯位在建模时按米录入。街区各自保存动态材质实例和光源引用，巡览镜头移动时不需要挪动车辆。

楼窗与灯牌通过动态材质中的 `CityNight` 混合昼夜图像，灯具和建筑轮廓使用 `Emission` 控制发光强度。楼层办公区采用 8 × 8 玻璃图集，包含连续的几间办公室、百叶、灯槽和桌面剪影，顶点颜色调节每组窗户的亮度和冷暖。营业和房间亮灭的分布固定，同一路段重复经过时不会重新随机。

[CityNight.inl](../Source/JingDrive/CityNight.inl) 按相机到候选灯位的三维距离和各类灯具的优先级选择近景光源。光照稳定时，镜头移动不足 1 米会复用上次结果。最靠近选择边界的光源在换位前衰减，避免整盏灯瞬间切换。白天关闭该组局部灯和远处路面光斑。

近景城市灯池最多复用 20 盏点光源。它们不投射阴影，也不参与半透明照明，仍会照亮路面、不透明立面和车漆。咖啡店的两盏常亮灯、太阳、环境光与车辆灯光另计。半透明玻璃主要靠材质中的反射和室内光表现，街灯在薄墙或遮挡边界处可能漏光。

[远景路面光斑](../Scripts/city-spill-material.py)使用一组固定在平坦沥青上方的加色面片，亮度在约 30 至 82 米的镜头深度范围内逐渐增强。远景光斑只提高路面亮度，经过的车身由近处动态灯照亮。普通店铺的室内使用图集，只有重点建筑的局部陈设采用实体几何。

## 重建

在现有项目资源基础上，从项目根目录执行。离线脚本需要 Python、NumPy 和 Pillow。UE 材质脚本依赖已有的城市、望京、798、咖啡店和环境反射资源。若重新生成这些基础材质，最后重新执行两条夜景材质导入命令。

```sh
python3 Scripts/city-night-textures.py
Scripts/carart-materials.sh "$PWD/Scripts/city-night-materials.py"
Scripts/carart-materials.sh "$PWD/Scripts/city-spill-material.py"
```

[图集脚本](../Scripts/city-night-textures.py) 使用 [城市素材表](City.md) 中的 Poly Haven CC0 室内全景 `decor_shop`、`newman_lobby`、`warm_restaurant`、`comfy_cafe`，以及项目原有的中文招牌。输出至 `Data/CityTextures` 的三张图为 `T_JDNGlass.png`、`T_JDNStore.png` 和 `T_JDNSign.png`。[立面导入脚本](../Scripts/city-night-materials.py) 更新六种现有材质，[地面光斑脚本](../Scripts/city-spill-material.py) 生成 `M_JDNightSpill`。

## 复核

在独立包运行 `Scripts/check-package.sh cycle`，按[日落](../Captures/Packaged/Sunset.png)、[黄昏](../Captures/Packaged/Twilight.png)、[夜间停车](../Captures/Packaged/NightDrive.png)、[夜间行驶](../Captures/Packaged/NightMotion.png)和[清晨](../Captures/Packaged/Dawn.png)检查连续过渡。`Scripts/check-package.sh night` 将时钟锁在夜间，使用与日间相同的巡览机位。灯位和光斑数量可在日志中的 `JD city lighting` 与 `JD city asphalt spill` 核对。测试结果及性能见[验收记录](Validation.md)。
