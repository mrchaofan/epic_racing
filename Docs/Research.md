# 技术与参考索引 · 2026-12-16

本地个人原型。网页仅作研究，未将网页图片、音频或其他游戏资源装进工程。HTTP 检索留痕见 ReferenceCheck.txt，失败或被拦截的条目不作为已核实材料。已下载的候选参考与 Content 分离。

* Epic Games，UE 5.9 [Chaos Vehicles](https://dev.epicgames.com/documentation/en-us/unreal-engine/how-to-set-up-vehicles-in-unreal-engine)，[Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine)，[World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine)。文档仅供参考。引擎 BasicShapes 和字体按本机 UE 许可使用。Chaos 车辆模板依赖车辆骨架、物理资产和轮骨。在没有对应骨架时，先用独立 SI 轮胎与车身积分器对比不同帧率，Chaos 场景查询处理障碍。后续可用同组输入对比具备骨架的 Chaos 车辆。程序道路和常驻图适用于小样区，分区需要持久图 + 道路分块留缓冲区，跨区不卸载事件和警车状态。HLOD 和数据层待有离线关卡资产时验证。
* Turn 10 / Xbox，[Forza Motorsport 可访问性](https://forza.net/news/forza-motorsport-accessibility)。借鉴驾驶辅助独立开关、信息可读性。未复制 UI、声音或游戏参数。
* [三里屯太古里](https://www.taikoolisanlitun.com/) 商业区参考。建筑场景独立构造。候选模型检索包括 [Sketchfab](https://sketchfab.com/search?features=downloadable&q=m3%20e46&type=models)（逐模型检查），[Poly Haven](https://polyhaven.com/license)（站内标为 CC0 的环境资产）。不将网页可访问性当作已核实的作者或许可。
* 本机 macOS 26.7.1 arm64、M5 Pro 15 核、24 GiB、Xcode 27.2、Metal 32023.922、Blender 5.2.3 LTS、UE 5.9.0 CL 61469031。初始空闲 76 GiB。以传统阴影、屏幕反射和 TAA 测试，暂未启用 Lumen 和 Nanite。编辑器运行内存须与独立包分开。
* 阶段 0 由 Scripts/build.sh 编译，Scripts/smoke.sh 在 Metal 初始化后载入 Entry，执行退出。初次 NullRHI 材质命令尝试强制编译失败，修正为只保存图，首次实际渲染再编译。材质文件 Content/Art/M_JDCar.uasset 为本项目生成。
