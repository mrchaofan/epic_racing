# 车身与灯组复核

[新旧车身对比](../Captures/Repair/MX5.jpg) · [同一台 NA 的尾灯修改前后](../Captures/Repair/MX5-Lens-Comparison.jpg) · [独立包的三种灯态](../Captures/Repair/MX5-Lamps.jpg) · [其他车型](../Captures/Repair/Bodywork.jpg)

## 6 号车

旧版使用 Atlas 的宽体 Miata。源文件共 65,158 个三角面，主车漆对象 Object_18 只有 4,012 个，另有 32,512 个集中在 Object_29。轮组拆除后，连接车头与轮拱的大面经统一推顶和裁切，反光出现折断，原有轮眉也失去局部支撑。座舱缺失，左右尾灯分别只有一块单色外罩。增加清漆反射无法补足几何细节。

现保留旧文件供回查，运行时改用 [Lexyc16 的 MX-5 NA](https://sketchfab.com/3d-models/mazda-miata-mx-5-na-d51fcd44b74f4daf8012c41e0400c041)。该作者也制作了本项目使用的 R34 与 930。E46 基础车身来自 MMC Works。可核对[作者、下载地址、版本和校验值](../References/Vehicles/Credits.md)。车型索引不变，旧存档的 6 号车会直接载入新敞篷车。动力参考 1994 美规 1.8 升五挡版本，详细估值见[动力学说明](Dynamics.md)。

- 四轮基准取自原模型轮心，按模拟轴距和轮距配准。车门、前后保险杠、机盖、挡风玻璃和座舱分件导出。平滑边按顶点切平面插入曲线中点，锐边保持。车轮按本车缩窄，重新拟合前轮口和内衬。默认轮圈改为八辐四孔。
- 独立制作翻灯组件、分层灯碗、尾管、防滚架、车尾字标与头盔车手。风挡使用双面半透明材质。车手为静态姿势，手部不跟随方向盘。翻灯固定在开启位置。当前没有逐灯投射到路面的夜间照明。
- 首次装配时我把白色倒车灯放进了外侧琥珀色指示灯，用另加的圆片拟合原灯壳，导致位置错误、过亮和侧面凸出。按 [NA 实车后视参考](https://commons.wikimedia.org/wiki/File:1992-1993_Mazda_MX-5_(NA)_roadster_(2011-11-18)_02.jpg) 核对结构后，移除叠片。现在使用模型原有的弧面镜罩，在曲面本身按厘米定位内侧红环、透明倒车区、三角反光片和外侧琥珀色区域。参考照片未作为游戏贴图。
- [灯罩纹理脚本](../Scripts/miata-lenses.py) 独立生成底色和双通道发光遮罩。[专用材质](../Scripts/roadster-material.py) 将罩面反射与灯光分开。制动点亮红环和高位灯，挂入倒挡点亮内侧白色区域。外侧保留琥珀色反光，尚未实现转向灯控制。细部以纹理近似，未模拟多层透镜折射。
- 新网格有 41 个命名部件、52 个材质段、125,538 个三角面，未计运行时轮组和牌照。前轮测试覆盖 33 个转向输入和 ±7.2 cm 垂向行程。6 号车按实际轮组缩放后外廓半宽 10.7 cm 校验，206,321 个轮区采样点未发现穿入，最小估算间隙 2.3 mm。12 辆车共检查 3,287,818 个采样点。结果为离散采样，不能证明连续运动中绝对无穿模。

## 其他车辆

[通用车队修复](FleetRepair.md)记录了 Civic 和 Elise 的过度减面、Mustang 的不透明灯罩和轮拱法线问题。[Audi R8](AudiRepair.md) 单独按 UV 岛和原件边界恢复灯组与侧刃。E46 删除原来与纹理车标重叠的引擎盖徽章，保留后部安装件。

旧代码只给玩家和对手加载详细外壳。现有 6 辆社会车、2 辆警车和 12 辆停放车也载入对应外壳，按材质合批，轮组仍简化。独立包日志确认加载了 20 组批处理车身。没有出现缺失车身时的通用替代。车漆颜色按车型分配，牌照为虚构美术，同车型会复用编号。非玩家 MX-5 省略车手。没有实现按距离切换的车身 LOD。车库切换大模型时仍可能短暂停顿。

## 验证与重建

[正常行驶](../Captures/Packaged/MiataLens.png) · [制动](../Captures/Packaged/MiataBrake.png) · [倒车](../Captures/Packaged/MiataReverse.png) · [两侧灯区亮度变化](OpticCheck.txt) · [独立包日志](Packaged-JDInputs.log)

前后对比左图为旧版 UE 编辑器游戏窗口，右图为独立包，同一集结点和相机参数。灯态特写均来自独立包。拼图只裁切和排版。光照、车漆反射、车身俯仰和远处交通会随运行变化。亮度检测比较同一片区域的亮红像素和亮白像素数量，仅适用于当前 1280 × 720 自动测试机位。

工程已包含生成结果。在工程根目录使用以下命令可重建车身和材质，随后编译与复核。使用 Blender 5.2、UE 5.9、Python 3、Pillow 和 NumPy。修改既有通用车身纹理时需先在 UE 重新导入。NA 自有尾灯纹理由专用材质脚本重新导入。

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Scripts/export_fleet.py -- 6
python3 Scripts/carart-textures.py
python3 Scripts/miata-lenses.py
Scripts/carart-materials.sh
Scripts/carart-materials.sh "$PWD/Scripts/roadster-material.py"
Scripts/test-fleet.sh
Scripts/build.sh
Scripts/package.sh
Scripts/check-package.sh
python3 Scripts/fleet_quality.py
python3 Scripts/gallery.py --packaged
Scripts/check-package.sh race
```
