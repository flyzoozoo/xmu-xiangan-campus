# 翔安校园漫步 · Xiang’an Campus Walk

厦门大学翔安校区的非官方三维漫游作品。沿着校道去思源餐厅，穿过德旺图书馆架空层，或者从空中观察湖岸和桥梁。本项目用于自由探索和校园记忆，地形、建筑高度及部分通道采用近似重建，请以现场为准。

**[下载 Windows 独立试玩版（1.09 GB）](https://github.com/flyzoozoo/xmu-xiangan-campus/releases/download/v8.1.0/XiangAn-V8.1.0-Win64.zip)** · [发布页和校验值](https://github.com/flyzoozoo/xmu-xiangan-campus/releases/tag/v8.1.0) · [验证记录](Tests/README.md)

![独立版校区全景实机截图](Tests/Tour.png)

## 开始漫游

1. 在支持 DirectX 12 的 Windows 10 或 11 64 位电脑上，完整解压 `XiangAn-V8.1.0-Win64.zip`。
2. 打开 `XiangAn-Win64` 文件夹，双击 `XiangAn.exe`。若提示安装 Visual C++ 运行库，可按启动提示安装。试玩无需 UE 编辑器、Python 或开发工具。
3. 要转给另一台电脑，发送整个 ZIP。保留解压后两个子目录。GitHub 自动提供的 Source code 压缩包供开发使用。

| 操作 | 按键 |
|---|---|
| 移动、转向、跳跃 | WASD、鼠标、空格 |
| 加速、切换快行 | 按住 Shift、V |
| 地图、地点目录、翻页 | M、B、Q / E |
| 直达、规划路线 | 单击、Shift + 单击 |
| 开始或暂停导航、清除路线 | G、X |
| 起飞或降落、下降或上升 | F、Q / E |
| 自动导览、暂停导览 | T、空格 |
| 轻量画质、光照、长焦、拍照 | L、J、Z、C |
| 完整帮助、回图书馆 | H、R |
| 保存并退出、下次回到保存地点 | 自由漫游时按 Esc 再按 Enter、下次按 Backspace |

存档和拍摄的照片只写入本机。默认位置为 `%LOCALAPPDATA%\XiangAn\Saved`。如需启动时使用轻量画质或直接进入导览，可在快捷方式目标后分别添加 `-DWLite` 或 `-XACTour`。

## 源码

这里公开 V8 试玩版的原生漫游代码与行走、导航数据。完整三维场景随独立版以 UE 打包格式提供。项目不包含编辑器原始场景、Epic 引擎源码、采集照片或个人电脑配置。

- [WalkGround](XiangAn/Source/XiangAn/WalkGround.cpp) 处理步行、跳跃、架空层和飞行降落。
- [WalkNetwork](XiangAn/Source/XiangAn/WalkNetwork.cpp) 计算分块路网和连续步行路线。
- [XACampus](XiangAn/Source/XiangAn/XACampus.cpp) 将玩家输入、镜头、光照与现有三维场景连接起来。
- [tools/prepare.py](tools/prepare.py) 用 Python 3 标准库从本地数据生成运行时索引。试玩时不需要 Python。
- [Tests](Tests) 收录路线回归程序与 1,389 对起终点，可脱离游戏画面核查。

## 许可

原创程序采用 [MIT](LICENSE) 许可。空间数据含有 © OpenStreetMap contributors 的贡献，以 [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) 提供。其他素材、引擎和标识适用各自条款，见 [数据与素材说明](DATA.md)。本项目与学校没有官方隶属关系。
