# 翔安校园漫步 · Xiang’an Campus Walk

厦门大学翔安校区的非官方三维漫游作品。沿着校道去思源餐厅，穿过德旺图书馆架空层，或者从空中观察湖岸和桥梁。本项目用于自由探索和校园记忆，地形、建筑高度及部分通道采用近似重建，请以现场为准。

## 试玩

Windows 64 位独立版会放在 [Releases 下载页](https://github.com/flyzoozoo/xmu-xiangan-campus/releases)。首版正在实机测试。发布后，下载带有 Win64 的压缩包，完整解压并运行顶层的 `XiangAn.exe`。GitHub 的 Source code 压缩包只供开发使用。

## 源码

这里公开 V8 试玩版的原生漫游代码与行走、导航数据。完整三维场景随独立版以 UE 打包格式提供。项目不包含编辑器原始场景、Epic 引擎源码、采集照片或个人电脑配置。

- [WalkGround](XiangAn/Source/XiangAn/WalkGround.cpp) 处理步行、跳跃、架空层和飞行降落。
- [WalkNetwork](XiangAn/Source/XiangAn/WalkNetwork.cpp) 计算分块路网和连续步行路线。
- [tools/prepare.py](tools/prepare.py) 用 Python 3 标准库从本地数据生成运行时索引。试玩时不需要 Python。
- [Tests](Tests) 收录路线回归程序与 1,389 对起终点，可脱离游戏画面核查。

## 许可

原创程序采用 [MIT](LICENSE) 许可。空间数据含有 © OpenStreetMap contributors 的贡献，以 [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) 提供。其他素材、引擎和标识适用各自条款，见 [数据与素材说明](DATA.md)。本项目与学校没有官方隶属关系。
