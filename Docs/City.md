# 北京路网与街区

![按运行时拓扑绘制的游戏空间图，含 500 米比例尺与两条试驾路线](CityMap.png)

[可缩放原图](CityMap.svg)　[图源 CSV](../Data/Roads.csv)　[三里屯与 E46](Sanlitun.md)　[798 艺术区](798.md)　[验收与性能](Validation.md)

## 地理与取舍

地图上北下南。游戏内 X 向东，Y 向南，米制坐标转入 UE 后乘以 100。城市从西侧胡同和四合院，经三里屯商业区，向东北延伸至望京，再沿两条折返山路抵达长城山脚。集结点 A 三里屯在 (0, 0)，B 望京在 (340, −1100)，C 观景台在 (690, −2790)，高差 100 米。

以三里屯太古里、望京 SOHO 和慕田峪的公开参考坐标估算，前两处直线相距约 7.25 km，后两处约 49.8 km。游戏内集结点的对应距离约为 1.15 km 和 1.73 km，分别压缩约 6.3 倍、29 倍。优先压缩机场与北郊之间的空白地带，保留市区路口和山路弯道。横向道路尺寸采用原型设定，胡同 6 m、山路 10–13 m、支路 10–15 m、主干道 21 m。游戏路网由人工设计，未导入实测地图，不能用于实际出行。

望京东侧的 798 艺术区有三处入口。三里屯南侧的漂移练习场设一处双向出入口。图中共有 278 个节点、379 条双向连接，按平面中心线计总长约 39.19 公里。

城市路面等高。两条山路共同铺在连续坡面上，Y 从 −1400 到 −2650 的区段向北升高 8%，此后为平坡。东西向行驶会遇到横坡，车身按切平面定位。最大纵坡来自南北直道。北端设护栏，长城和敌楼仅作远景，不能开车上城墙。

## 试驾

从 A 点出发时车头朝北，可以直接自由驾驶。坐标对应游戏空间，方位以大地图为准。右下显示车况、车速、挡位和转速区间。左下小地图随车旋转，白箭头为本车，N 为北方。默认按 M 或 Tab 打开大地图，用方向键选目的地，按 F 设置导航。

| 路线 | 途经坐标 | 长度 |
| --- | --- | --- |
| 橙色东线 | A 向北至 (0, −220)，右转至 (158, −220)，向北至 (158, −905)，右转至 (340, −905)，向北抵达 B | 1.44 km |
| 青色西线 | A 向西穿过有顶车道至 (−120, 0)，向北至 (−120, −1100)，向东抵达 B | 1.68 km |
| 老城支路 | 西线出发，在 (−120, −220) 向西拐入胡同。在 (−604, −220) 向北，经 (−604, −520) 向东绕回西线 | 可掉头或临时改道 |
| 北部山区 | B 出发沿东侧主路 X=495 向北爬坡。到 C 可走西侧山路下山，由 X=−120 返回城区 | 两支路自然汇合 |

## 漂移练习场

默认按 M 或 Tab 打开地图，用方向键选择“漂移练习场”，按 F 确认。地图显示直线距离，三里屯集结点到场内 E 点的道路距离为 581 米。沿 X=158 的主路向南，经过 (158, 308) 路口，从 (158, 328) 的 20 米宽入口穿过[喷绘围墙](Outskirts.md#旧混凝土墙与喷绘)。导航终点为 (158, 423)，返回城区也走同一扇门。

[练习场](../Source/JingDrive/DriftPad.inl)只提供自由驾驶，没有报名、计分、奖励或车库。连通路在路网中的宽度为 12 米，不参与双黄线逆行判定。区域内仍适用[超速观察规则](Pursuit.md)。

场内与主路共用水平沥青。白色起步框位于 (125, 370)，朝东出发。两个半径 24 米的黄圈分别以 (134, 423) 和 (182, 423) 为圆心，沿相切处练习换向。半径 54 米的白圈用于练习长弧。标线没有碰撞。中央 144 × 164 米范围内没有场地实体，周边设混凝土护栏、围网、六列轮胎墙和灯杆。

可以从起步框加速，向右打方向，再向左反打，观察[车身侧滑](../Captures/Packaged/PowerSlide.png)、[后轮轨迹](../Captures/Packaged/DriftTracks.png)和[轮下烟尘](TyreEffects.md)。漂移回放和全油门起步回放均从场内起步。测试输入及判定见 [HandlingReview.cpp](../Source/JingDrive/HandlingReview.cpp)，结果见[验收记录](Validation.md)。

## 路网边界

城市中 15 段步行绿带没有纳入车行图，地图以绿色短线标记。具体起止坐标见 CSV 中的 `garden` 行，两端留出路口回转空间。当前没有可通行高架和独立匝道。三里屯集结点是地面停车场，西口是有顶车道，尚缺真正的地下层、层间导航和坡道。不存在平面相交即可穿越不同层的道路。

## 验证方式

- `Scripts/test-roads.sh` 用 C++20 独立编译实际运行时路网，在所有节点之间验证路径首尾、连续性和几何长度下限，检查未联通相交、路径共点、重复边与坡度。沿每段路以 1 m 间隔采样中心 4 m 宽的走廊，检查建筑地块侵入。生成 CSV、SVG 和检测结果。
- `Scripts/play.sh -JDRoadCheck` 在 UE 内沿每条中心线扫掠 4.26 × 1.82 × 1.12 m 碰撞盒，朝向对应坡面和道路方向。日志搜索 `JD lanes` 查看统计，并用 `JD road obstruction` 定位受阻点。检测对象为静态建筑、护栏等，不含动态车辆、转弯过程和车道边缘。
- 扫掠先检查北山护栏。随后检查三里屯灯杆、防撞柱、护栏与开口，以及 798 灯杆和咖啡店玻璃门。日志中须有 `JD guardrail control passed` 和 `JD fixture controls passed`。独立包可用 `Scripts/check-package.sh survey` 和 `Scripts/check-package.sh night` 分别检查白天、夜间机位。
- 实际驾驶时，[车辆碰撞](../Source/JingDrive/CrashWorld.cpp)使用各车型的外轮廓。两条试驾路线仅共用起终点，中心线扫掠无法代替转弯和会车测试。[连通性记录](CityCheck.txt)只对应路网几何，驾驶、碰撞和性能结果见[验收记录](Validation.md)。

## 实现与资源状态

`Roads.cpp` 统一生成位置、道路、街坊与导航图。每个双向连接只存一次。搜索使用平面中心线长度作为 Dijkstra 边权。弯道用二次曲线截角并分段。 `City.cpp` 生成可见城市，按材质、形状、碰撞组批量实例化，区分近景细节、标线、常驻碰撞和远景。原型采用常驻路网和建筑，避免跨区时临时卸载路面或任务状态。未启用 World Partition、HLOD 或异步分块。

样板街、望京塔楼、798 车间、咖啡馆、喷绘墙和练习场各有独立建模逻辑。远楼、停车场和配套设施仍会复用基本体。日志中的 `JD city` 只统计 `Builder::finish` 提交的实例和分组，不含独立程序网格，不能据此推算整帧绘制调用数。

## 城市立面与环境材质

三里屯商业街近景增加独立 UV 的玻璃、楼层分隔、石材幕墙、门窗、原创招牌、橱窗、铺地、路边排水、行人护栏、长椅、灯杆、树木和导览牌。普通橱窗的室内照片与建筑倒影烘入图集，另有一层随观察方向变化的环境反射。普通店面不能进入。北山在分层山脊后加了照片合成的远景轮廓，南部、东部天际线以厂房、住宅和写字楼组团衔接。地理与比例按游戏空间调整。

[太阳时钟](Lighting.md)驱动天空、主光方向、雾色、楼窗、车灯和远景。按 N 快进到下一段夜间或白天，按 P 暂停或恢复时间流逝。夜间近处街灯会照亮车辆和路面，远处路面保留光斑，橱窗的日间环境倒影减弱。可对照[白天](../Captures/Packaged/Street.png)与[夜间](../Captures/Packaged/Night/Street.png)的同一机位。普通店面的倒影与室内照明依靠预制图集和环境贴图，云层和天气固定。详见[城市夜景](CityLights.md)。

以下素材来自 Poly Haven，2026-12-16 下载，按平台公布的 MD5 比对原文件。作者、下载链接及校验值见 [来源清单](../Data/CityReference/sources.json)。[CC0 1.0 许可](https://polyhaven.com/license)允许修改和用于发行。地理参考与这些可分发材质分开管理。

| 资源 | 作者 | 用途 |
| --- | --- | --- |
| [modern_buildings](https://polyhaven.com/a/modern_buildings) | Greg Zaal | 幕墙环境合成 |
| [modern_evening_street](https://polyhaven.com/a/modern_evening_street) | Grzegorz Wronkowski | 幕墙环境合成 |
| [decor_shop](https://polyhaven.com/a/decor_shop) | Sergej Majboroda | 橱窗环境合成 |
| [comfy_cafe](https://polyhaven.com/a/comfy_cafe) | Sergej Majboroda | 橱窗环境合成 |
| [newman_lobby](https://polyhaven.com/a/newman_lobby) | Savva Zakharov | 橱窗环境合成 |
| [warm_restaurant](https://polyhaven.com/a/warm_restaurant) | Greg Zaal, Jarod Guest | 橱窗环境合成 |
| [concrete_tile_facade](https://polyhaven.com/a/concrete_tile_facade) | Charlotte Baglioni | 立面铺装 |
| [rectangular_facade_tiles](https://polyhaven.com/a/rectangular_facade_tiles) | Charlotte Baglioni | 立面铺装 |
| [dark_brick_wall](https://polyhaven.com/a/dark_brick_wall) | Dario Barresi, Dimitrios Savva | 立面铺装 |
| [pavement_05](https://polyhaven.com/a/pavement_05) | Jan Burghardt | 人行道 |

- `Data/CityReference` 保存可追溯的源图，`Data/CityTextures` 保存重新调色、裁切、混合和绘制的图集。`Scripts/city-fetch.py`、`Scripts/city-textures.py`、`Scripts/city-materials.sh` 依次执行校验获取、图像生成和首次 UE 导入。商店招牌由本机 Hiragino Sans GB、DIN Alternate 字体栅格化生成，未随包复制字体文件。同名已导入纹理需要在 UE 中重新导入更新。
- [补充扫描材质与照片](../Data/Scenery/sources.json)包含树叶、树皮、山地和天际线。运行 `python3 Scripts/scenery-source.py` 取回并校验。重建基础景观后，还要按[三里屯说明](Sanlitun.md#复建与取证)的顺序恢复昼夜天空、楼窗和招牌。
- 城区与练习场共用 M_JDRoad 沥青，白线和黄线使用 M_JDRoadPaint。源图及授权见 [Asphalt](../References/Asphalt/Credits.md)，生成逻辑见 [road_pbr.py](../Scripts/road_pbr.py)、[road_detail.py](../Scripts/road_detail.py) 和 [road-materials.py](../Scripts/road-materials.py)。北山铺装外的草石地面使用 M_JDMeadow，松散地表边界见 [RoadSurface.h](../Source/JingDrive/RoadSurface.h)。
- [城市边缘与北山中景](Outskirts.md)记录墙外厂房、办公住宅组团和山路村落的生成方式。
- 已生成的纹理和材质位于 `Content/Art`，常规启动无需重新构建任何材质。

## 文字与地理参考

2026-12-16 读取以下公开页面的文字和地理信息。Wikipedia 各词条作者为对应页面历史中的贡献者，正文标注 CC BY-SA 4.0。仅提取设计事实和坐标依据，没有分发页面正文、照片、模型或地图数据。第三方图片须另核作者、授权和使用范围。建筑造型为概略占位，正式发行前仍需做权利审查。

- [Taikoo Li Sanlitun](https://en.wikipedia.org/wiki/Taikoo_Li_Sanlitun) 提供 39.933536°N、116.448053°E 和多楼栋商业街布局。[三里屯太古里官网](https://www.taikoolisanlitun.com/) 本次仅取得主页标题。
- [Wangjing SOHO](https://en.wikipedia.org/wiki/Wangjing_SOHO) 提供 39.99544°N、116.47475°E 和三座非对称曲面塔楼特征。建筑设计为 Zaha Hadid。事务所网页直连遇到访问验证，未据此引用技术数据。
- [Mutianyu](https://en.wikipedia.org/wiki/Mutianyu) 提供 40.4380167°N、116.5619000°E，作为北部山地区位参照。
- [Hutong](https://en.wikipedia.org/wiki/Hutong) 与 [Siheyuan](https://en.wikipedia.org/wiki/Siheyuan) 提供传统巷道和院落组织参考。
- 基本体与字体来自本机 UE 5.9.0，使用受 Epic 及相应第三方许可约束。工程使用引擎内资源路径，未将它们作为独立素材再发布。


## 街树与远楼

三里屯中轴沿街树木的次枝随主枝高度错开，近景树冠和绿篱采用弯曲网格、平滑法线和叶片遮罩。外围商楼在细节实例剔除后仍保留玻璃分层和店面。屋顶设有铺装、女儿墙、设备平台与通风机组。

[沿街树木](../Source/JingDrive/StreetTrees.inl)使用 M_JDSBranch 双面枝叶和 M_JDCBark 树皮。枝叶图由树叶照片与遮罩重组，结合弯曲面片形成树冠。近路树干单独保留碰撞，树叶和额外装饰不参与碰撞。重复的树叶图案和远楼立面在近距离仍可能被看出。可对照[三里屯街景](../Captures/Packaged/Street.png)复查。

## 三里屯样板段

从三里屯集结点 A 出发。[俯视](../Captures/Packaged/District.png)可检查屋顶和街区尺度，[停车视角](../Captures/Packaged/Arrival.png)能看到起步路口和树列。向北行驶时，对照[白天](../Captures/Packaged/Drive.png)与[夜间](../Captures/Packaged/NightMotion.png)观察车漆、灯光和立面的变化。

在 X 为 −32 至 32 米、Y 为 −228 至 28 米的范围内，[专用路面遮罩](../Data/RoadTextures/T_JDSanlitunRoad.png)按世界坐标布置接缝、井盖周围的修补面、沿路缘沉积的砂土和轮迹抛光区。底层沥青和标线共用骨料法线，贴图预处理会减弱斜射车灯下沿纹理行列重复的亮带。行驶中产生的[动态胎印](TyreEffects.md)另行绘制。

从集结点 A 向北至 (0, −220)，再向东至 (158, −220)，近景集中在沿街首层、转角和路缘。店面增加了门套、过梁、门槛、收口、双面吊牌和有坡度的雨篷，部分餐饮店设有室外座椅，部分橱窗配有花箱。门口位置让出了原来穿过门扇的通长立柱。退台上层增加连续玻璃和窗梃。导盲带绕开纵向绿篱，拐弯后有排水篦子、立柱和分段路缘。近路面的检查井使用分层外圈、盖板、条纹和提孔，去掉了原来压住井盖的矩形补丁。

停车场和西侧有顶车道增加了灯具灯槽、灰色柱脚、混凝土包面、横梁、管道和吊杆。灯杆、分段护栏、防撞柱、导览牌、花箱和柱脚按对应几何参与静态碰撞。沿街闭合玻璃门单独使用贴合门扇的薄碰撞盒。桌椅、路缘排水篦子和地面标线保留为装饰。街道布局随机数与装饰变化分开。除另有标明的独立店铺，普通沿街店铺的室内仍为图集背景。

树干、灯杆、独立小桩、部分长椅和小型街具会把接触冲量传给车辆，车辆的车况、机械部件和车身外形保持原样。三里屯停车场的灯杆和 798 的一棵路树可用 `Scripts/check-package.sh props` 复验。

## 望京终点景观

[Wangjing.h](../Source/JingDrive/Wangjing.h) 按米生成轮廓、水平铝板、凹槽和玻璃界面。[City.cpp](../Source/JingDrive/City.cpp) 负责地面入口、屋顶设备、桥廊、字标、碰撞和终点前的开放庭院。原有终点、道路中心线和起跑位置不变。地块平面按游戏路网压缩，朝阳科技园移动到集结点 B 东北侧，便于从同一条街观察两座地标。外立面是原创近似模型，未导入建筑施工图、照片或第三方建筑模型。玻璃沿用有预合成反射的街区图集。中庭、办公楼和连桥没有可进入的完整内部。

- 望京 SOHO 位于 B 西北。三座塔分别高 118、127 和 200 米，采用不对称截面，随高度改变朝向、偏移和收分。每一层横带都有独立的下口、外沿和上口。三座塔的平面和层数为适配驾驶视角自行设计。建筑高度依据[幕墙网刊载的项目介绍](http://www.alwindoor.com/info/2017-4-28/42936-1.htm)的公开检索摘要，曲面形态参照上文列出的项目资料。
- 阿里巴巴北京朝阳科技园采用三组八层楼、内凹的玻璃中庭、不同深度的水平遮阳构件和两座空中连桥。屋顶设置天窗、设备机房和自绘普通英文字标。建筑特征依据 [NBBJ 提供的设计说明，有方 2024-09-25 刊载](https://www.archiposition.com/items/20240925033857)。建筑平面尺寸、字形和连接位置为游戏内设计。
- 可在东线终点前的 (340, −905, 2.1) 朝 (317, −1180, 78) 使用 82° 水平视场观察两个地块。单独观察三塔可从 (340, −967, 2.1) 朝 (239, −1175, 86) 使用 91° 视场。观察园区可从 (340, −994, 1.8) 朝 (420, −1176, 22) 使用 55° 视场。上述参数为 16:9 取景参考，以世界米坐标计。

终点直道两侧布置了镜面水池、铺地、分层种植池、低位灯、金属折带雕塑、候车亭和导向标牌，近处灯臂避开三塔中心，背景楼群降低以突出科技园的轮廓。候车亭内的线路、班号和音乐会海报为虚构图形，水池使用静态表面。标牌源图见 [T_JDWangjing.png](../Data/CityTextures/T_JDWangjing.png)，分别使用 [生成脚本](../Scripts/wangjing-textures.py)和 [UE 导入脚本](../Scripts/wangjing-materials.py) 重建。

## 798 路口的刺猬咖啡

[Cafe.inl](../Source/JingDrive/Cafe.inl) 在 (836, −905) 路口东北角生成一座两层转角店。主入口以 45° 斜切沿街墙面，安装搪瓷色门头、铜色压条和双面吊牌。外墙为旧砖和钢框落地窗，屋顶设有三段锯齿形采光窗和排风管。室外有遮阳伞、折叠椅、杯碟、盆栽与菜单架。店内有柜台、咖啡机、磨豆机、玻璃甜点柜、窗边座位、刺猬摆件、楼梯、吊灯及两盏局部点光源。可以从车外穿过半透明窗面看到部分陈设，店内深处以图集补景。此处没有步行、进店或点单交互。可从 (832, −898, 2.1) 朝 (850, −917, 3.9) 查看[转角门店画面](../Captures/Packaged/Cafe.png)。

空间设计参考[北京咖啡馆 TIANROAST COFFEE 798 二店，2023-08-26 的到访记录](https://post.smzdm.com/talk/p/apv3w8e9/)中深色窗框、浅色户外折叠椅、木饰面和吧台的组合。没有将文章图片导入工程。店名“刺猬咖啡 / HEDGEHOG COFFEE”、刺猬图案、字标排版、单品、标价和开放时间属于游戏内设计，建筑形体与位置按虚构街道调整。

[贴图脚本](../Scripts/cafe-textures.py) 复用前述 Poly Haven 的 dark_brick_wall、warm_restaurant 和 comfy_cafe。前者调色并生成近似法线，后两者用于远处室内补景。门牌、海报和菜单由本机 Hiragino Sans GB、DIN Alternate、Baskerville 栅格化生成。源图位于 [Data/Cafe](../Data/Cafe)，[UE 导入脚本](../Scripts/cafe-materials.py) 生成砖墙、印刷面和橱窗三种材质，橱窗材质需已有 modern_evening_street 反射环境。
