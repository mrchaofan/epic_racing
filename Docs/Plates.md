# 虚构号牌

12 款民用车和三辆巡逻车采用无地区标识的虚构号牌，全部使用拉丁字母与阿拉伯数字。玩家、对手、社会车辆和停车位中的同款车共用同一张号牌。三辆巡逻车编号互异，西城巡逻车与民用 Civic 共用 DF K809。样张按车库和巡逻车顺序排列，共用的贴图只列一次，展示各车后牌的安装比例。

![十四款号牌平面样张](Plates.png)

## 编号与来源

| 车库序号 | 车型 | 编号 | 贴图 |
|---|---|---|---|
| 0 | BMW M3 GTR E46 | JD 046D | [T_JDRegistration](../Data/CarArt/T_JDRegistration.png) |
| 1 | Nissan Skyline GT-R R34 | BR 034K | [T_JDRival](../Data/CarArt/T_JDRival.png) |
| 2 | Porsche 911 Turbo 930 | CP 093T | [T_JDPlate02](../Data/CarArt/T_JDPlate02.png) |
| 3 | Mazda RX-7 FD | DR 007F | [T_JDPlate03](../Data/CarArt/T_JDPlate03.png) |
| 4 | Toyota Supra A80 | ES 080T | [T_JDPlate04](../Data/CarArt/T_JDPlate04.png) |
| 5 | Honda NSX NA1 | FN 001X | [T_JDPlate05](../Data/CarArt/T_JDPlate05.png) |
| 6 | Mazda MX-5 NA | AM X518 | [T_JDPlate06](../Data/CarArt/T_JDPlate06.png) |
| 7 | Ford Mustang GT 1967 | BU 067G | [T_JDPlate07](../Data/CarArt/T_JDPlate07.png) |
| 8 | Audi R8 V10 | CR 008V | [T_JDPlate08](../Data/CarArt/T_JDPlate08.png) |
| 9 | Honda Civic Type R FK8 | DF K809 | [T_JDPlate09](../Data/CarArt/T_JDPlate09.png) |
| 10 | Dodge Challenger SRT Demon | ED 707H | [T_JDPlate10](../Data/CarArt/T_JDPlate10.png) |
| 11 | Lotus Elise S2 | FL 111S | [T_JDPlate11](../Data/CarArt/T_JDPlate11.png) |
| 巡逻 1 | Honda Civic | PT 0268 | [T_JDPatrolPlate1](../Data/Patrol/T_JDPatrolPlate1.png) |
| 巡逻 2 | Honda Civic | PT 0516 | [T_JDPatrolPlate2](../Data/Patrol/T_JDPatrolPlate2.png) |
| 巡逻 3 | Honda Civic | DF K809 | [T_JDPlate09](../Data/CarArt/T_JDPlate09.png) |

## 装配与材质

[车身装配](../Source/JingDrive/CarArt.cpp) 为每款车创建后牌面，R8 另有前牌。E46 的 `Registration` 网格提供深色底座，Supra、R8、Civic 的原牌照网格同样作为底座，MX-5 的 `Plate_Recess` 为车漆凹槽。简化车身回退路径读取同一套贴图。[警车装配](../Source/JingDrive/Patrol.inl) 按巡逻车编号为前后牌面分配贴图。

牌面使用 1024 × 256 sRGB 贴图。米灰搪瓷、褪色石墨印字、窄压边和四枚螺丝的明暗烘进颜色贴图。字形按四倍分辨率绘制后缩小，再对边缘做轻度柔化。下沿积尘比上沿更明显，细小颗粒覆盖印字与螺丝。螺丝比例按安装面的实际宽高补偿。现有 `M_JDHero` 材质提供行驶时的高光。

## 复现与检查

1. 在项目根目录运行 `python3 Scripts/white-plates.py`，需要 DIN Alternate Bold、Pillow 与 NumPy。脚本生成 14 张贴图及本页样张。[民用贴图脚本](../Scripts/carart-textures.py) 和[巡逻车贴图脚本](../Scripts/patrol_textures.py) 调用同一生成器。
2. 运行 `Scripts/carart-materials.sh "$PWD/Scripts/plate-materials.py"` 重导全部号牌。脚本复用原有资产路径，保留纹理常驻，并使用简单平均法生成更柔和的多级渐远纹理。
3. 离线检查逐张验证编号格式、印字亮度与浅色底面积。渲染结果使用固定随机种子，便于复现。

[E46 号牌近景](../Captures/Packaged/Registration.png) · [警车前牌](../Captures/Packaged/Patrol.png) · [警车后牌](../Captures/Packaged/PatrolSide.png)
