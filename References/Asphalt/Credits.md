# 沥青照片与材质

2026-12-16 从 [Poly Haven](https://polyhaven.com/license) 的公开 CC0 资产库取得 2K JPEG 纹理。仅使用以下指定资产。

| 资产和作者 | 原始覆盖面积 | 原图与记录 |
|---|---|---|
| [Asphalt Pit Lane](https://polyhaven.com/a/asphalt_pit_lane) · Dimitrios Savva | 2 × 2 m | [原始颜色](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_pit_lane/asphalt_pit_lane_diff_2k.jpg) · [DX 法线](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_pit_lane/asphalt_pit_lane_nor_dx_2k.jpg) · [粗糙度](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_pit_lane/asphalt_pit_lane_rough_2k.jpg) · [作者与尺度](https://api.polyhaven.com/info/asphalt_pit_lane) |
| [Asphalt 02](https://polyhaven.com/a/asphalt_02) · Rob Tuytel | 3 × 3 m | [原始颜色](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_02/asphalt_02_diff_2k.jpg) · [DX 法线](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_02/asphalt_02_nor_dx_2k.jpg) · [粗糙度](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/asphalt_02/asphalt_02_rough_2k.jpg) · [作者与尺度](https://api.polyhaven.com/info/asphalt_02) |

在项目根运行 `python3 Scripts/road_pbr.py`（NumPy 和 Pillow）可重建 Data/RoadTextures 中的基础沥青及通用磨损 PNG。离线调整色温、亮度、法线强度，并将粗糙度压入颜色图 Alpha。另生成 51.2 m 宽的大尺度蒙版，包含磨损、沥青修补、刹车擦痕与裂缝混合权重。使用 110.75 m 与 15.84 m 两套附加世界坐标调制。裂缝方向与坐标轴错开约 15.6°，利用局部蒙版降低重复感。轮印是预先制作的地表细节，未与玩家车辆实时联动。

## 三里屯局部细节与路面标线

基础纹理生成后运行 `python3 Scripts/road_detail.py` 可重建两张原创蒙版，生成过程使用固定种子。

- `T_JDSanlitunRoad` 为 1024 × 4096 的局部磨损蒙版，沿世界坐标覆盖 X=−32 至 32 米、Y=−228 至 28 米。R 控制橡胶、修补缝和排水渍造成的暗化，G 控制路缘积尘和暖色变化，B 控制轮迹抛光和标线磨耗。坐标使用钳制采样，边缘退至零值，避免把起点停车位的痕迹平铺到其他街区。
- `T_JDPaintPits` 为 1024 × 1024 的 4 米周期蒙版。标线保留原来的白色或黄色，露底区域显示下层沥青的颜色与法线。漆膜覆盖率连续变化，以降低远处标线闪烁。上述痕迹均为离线制作。

`Scripts/road-materials.sh` 在 UE 中创建缺失纹理并重建 M_JDRoad 与 M_JDRoadPaint。改过源 PNG 后需通过编辑器重新导入对应已存在的纹理资产。材质使用世界坐标 XY 投影，面向近水平路面。两组微表面使用原始尺寸，DX 法线为切线空间，使用 BC5 压缩。沥青材质包含五张 2K 纹理和一张局部蒙版，共八次采样。标线使用四次采样，共享沥青色、法线与局部磨损蒙版。历史 T_JDAsphalt 由早期脚本生成，现用材质已解除该依赖。

## SHA-256

```
28f5ba8690553f192c0e5e1a5ff40f34765b4b93f4cc7059b1a3e9c795b6c28c  asphalt_02_diff_2k.jpg
64dc04b1fc4288e1ceea00202ad581ef6e1715b12fd7a3e30c9d8b325772fa80  asphalt_02_nor_dx_2k.jpg
b9a516b61b7040a9245ac206642d5f767ad9589a0169c4a1668221429e8a998c  asphalt_02_rough_2k.jpg
35f41f618a4342454b9a46d136b5086e8f1872a866aa1a7db2f813be3c6059d3  asphalt_pit_lane_diff_2k.jpg
192eebe5109ad1c08de1f5f0cbb42d4ec59b1cf1f47e06ab200c68b28817aa95  asphalt_pit_lane_nor_dx_2k.jpg
cf54b6ad76bd641cc5e9fc2fa0378899839c1e2a95630f844e6ed825510d0644  asphalt_pit_lane_rough_2k.jpg
```
