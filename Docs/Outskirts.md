# 城市边缘与北山中景

[城市尽头](../Captures/Packaged/CityEdge.png) · [山路南望](../Captures/Packaged/South.png) · [北侧观景台](../Captures/Packaged/North.png) · [798 俯视](../Captures/Packaged/Arts.png)

[Outskirts.inl](../Source/JingDrive/Outskirts.inl) 在街区和咖啡店装配后生成中景。树木、屋顶、房屋组团及喷绘布局使用独立的固定随机种子。2026-12-16 的 UE 游戏模式记录了 131 栋中景建筑。房屋没有可进入的室内，远处树冠由相互交错的枝叶面片组成。

## 南墙与练习场

沿 X=158 的主路向南，从 (158, 308) 路口穿过 Y=328 处的围墙到达[漂移练习场](City.md#漂移练习场)。墙体和喷绘层从 X=148 至 X=168 同时断开，形成一个 20 米宽的双向入口。从 (158, 423) 场地中心返回城区时，可以看到入口两侧墙背的喷绘面，分别覆盖 X=82 至 148 和 X=168 至 234。

[DriftPad.inl](../Source/JingDrive/DriftPad.inl) 生成 X=82 至 234、Y=328 至 506 的场地边界。入口柱、护栏及轮胎墙的主体设有静态碰撞，焊网、灯架、标线和喷绘层只负责外观。中间留出 144 × 164 米的连续空地。南侧厂房和住宅组团分别移至 (38, 416) 和 (297, 395)，原本可能伸入场内的中景树组向东西两侧各自外移 97 米。

## 园区与北山

- 798 东墙位于 X=1030 米。厂房和树带从墙外开始，地面向东延长，减少从屋顶俯视时看见的平面边缘。东墙封闭，进入园区需走[西侧三个入口](798.md#驶入园区)。
- [北山村落](../Captures/Packaged/Foothills.png)由低层砖房和双坡屋顶组成。山丘按道路中心线与丘心的最短距离收窄。山路旁的树组在两侧错开。从观景台往北可看见[山脊与长城](../Captures/Packaged/Ridge.png)，[往南](../Captures/Packaged/South.png)可以看到城区天际线。
- Y 小于 −1400 米时，[路面判定](../Source/JingDrive/RoadSurface.h)将山路及观景台停车区之外的地面视为松散地表。路面两侧各留 45 厘米余量，路段首尾各延长 1.5 米。车身中心决定抓地系数，各轮接地点独立决定[扬尘](../Captures/Packaged/Dirt.png)。[独立包松散地表测试](Packaged-JDDirtTest.log)记录的扬尘计数为 236，胎烟计数为零，详见[轮下烟尘](TyreEffects.md#滑移与烟尘)。

[City.cpp](../Source/JingDrive/City.cpp) 将 8192 × 512 的 T_JDSHorizon 映射到半径 7,800 米的固定环带。北山和城区轮廓来自 Alex Radosnov 的 shudu_lake 与 shanghai_riverside，经裁切、重排和调色后用于远景合成。画面中的天际线为游戏构图，不能用来定位北京实景。枝叶、树皮和山地分别使用 Rico Cilliers 的 tree_small_02、Charlotte Baglioni 的 chinese_hackberry_bark、Rob Tuytel 的 aerial_grass_rock。完整的 18 份 CC0 源文件及校验值见[素材清单](../Data/Scenery/sources.json)，导入顺序见[城市材质](City.md#城市立面与环境材质)。

修改布局后运行 `Scripts/build.sh`。用游戏巡览视角复查南侧入口、山顶和园区东墙，观察转弯时的物体穿插、枝叶边缘和天际线下缘。`Scripts/play.sh -JDRoadCheck` 在 [UE 检查日志](Packaged-JDBridgeRaceTest.log)中记录 396 条静态道路中心线全部通过，转弯和场边碰撞需另行试驾。

## 旧混凝土墙与喷绘

原有碰撞围墙朝向街道的一面铺设旧水泥板。屋面压顶和壁柱继续使用独立几何。UE 通过 `M_JDWallArt` 的两套 UV 叠加混凝土颜色、粗糙度、法线和带透明度的喷绘图集。水泥板缝跨墙段保持连续，雨锈、路尘和表层剥蚀使用四套变化。深色缝隙和粗糙度仍能透过喷涂层。园区西侧三个入口、东侧两个高架接驳口及两处北山通道按实际围墙断口留空。

[南墙原画与零散海报](../Data/CityTextures/T_JDWallArt.png) 为项目原创。4096 × 2048 图集内有 9 个图案。当前场景重复使用这些图案，共布置 242 处墙绘和张贴画。[南墙近景](../Captures/Packaged/Wall.png)中的手绘狗头与「JING 夜行」涂鸦占两跨，每跨 7.88 米，中心位于 (496.24, 327.478, 1.33) 米。建议近摄位置为 (493, 318, 1.4) 米，水平视场角 82°。798 东墙加密了喷绘和海报。图集中还包含破边纸张、喷漆流痕及署名笔画，海报与文字使用 macOS 的黑体及 DIN Alternate 字体栅格化。

水泥板基底使用 Charlotte Baglioni 的 [Concrete Wall 009](https://polyhaven.com/a/concrete_wall_009)，来自 [Poly Haven CC0](https://polyhaven.com/license)。保留 [漫反射](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_wall_009/concrete_wall_009_diff_1k.jpg)、[DX 法线](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_wall_009/concrete_wall_009_nor_dx_1k.jpg)和[粗糙度](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_wall_009/concrete_wall_009_rough_1k.jpg)三张原图于 `Data/Scenery/concrete_wall_009_1k_*.jpg`。已与官方元数据逐一核对 MD5。项目对原图调整覆盖尺度、色调和法线强度，叠加独立生成的污迹。

```sh
python3 Scripts/graffiti-textures.py
Scripts/carart-materials.sh "$PWD/Scripts/graffiti-materials.py"
```

脚本生成原画及两张基底图，UE 导入脚本重新导入三张纹理后保存墙材质。面层本身不带碰撞，墙体碰撞与入口位置由城市和场地代码控制。
