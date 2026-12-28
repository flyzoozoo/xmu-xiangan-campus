# V8.1.0 独立版验证记录

本页对应 Windows x64 试玩包 `XiangAn-V8.1.0-Win64.zip`。压缩包共 26 个文件，大小为 1,087,938,917 字节。ZIP 的 SHA-256 如下。

```text
ed4e8f2f2a64204a7e8f49c54761e176235cd6ce2deae6d8ab6781383544d312
```

可用 PowerShell 在下载目录核对文件。

```powershell
Get-FileHash -Algorithm SHA256 .\XiangAn-V8.1.0-Win64.zip
```

## 验证范围

两轮均从顶层 `XiangAn.exe` 运行 Win64 Shipping 包，由引擎实际渲染画面。检查使用固定键盘事件，经过游戏的玩家输入处理。第二轮将 ZIP 解压到另一目录，核对每个文件的 SHA-256，清除测试进程的开发路径后启动。两轮在同一台电脑上运行。尚未在第二台实体电脑验证，也未在缺少运行库的系统实测安装过程。

| 检查 | 结果 |
|---|---|
| 1600 × 900，默认画质 | 37 个阶段通过，正常退出，保存 12 张截图 |
| 1280 × 720，轻量画质，重新解压的副本 | 37 个阶段通过，正常退出，保存 12 张截图 |
| 地图和楼宇目录中配置的落点 | 90 个地图条目、157 个目录条目，全部落在可行走区域。两个列表包含重复地点 |
| 导览 | 读取 38 段，检查开始、暂停、切换镜头和返回 |
| 离线步行回归 | 1,389 对起终点全部通过，路径按步行碰撞逐段检查 |
| 与开发版参考数据比较 | 26,447 个地面样本，包含 11,008 次成功起跳，另有 5,020 个飞行样本，零差异 |

37 个阶段包含按键移动、跳跃落地、地图切换、规划和跟随路线、飞行降落、地点选择、帮助、存取位置、导览与摄影等操作。离线路线回归独立于画面检查。未逐条在 UE 中完整走完 1,389 条路线。检查旨在验证打包及交互逻辑，不能据此推断实景精度或其他电脑帧率。

## 复查方法

在解压目录运行下列命令可重复操作检查。引擎会在后台渲染，结束后退出。在 `%LOCALAPPDATA%\XiangAn\Saved\CampusCheck` 下查看当次输出。自检使用独立的测试存档，会覆盖上次自检的同名结果。

```powershell
.\XiangAn.exe -CampusCheck -RenderOffscreen -Unattended -NoSound -Windowed -ResX=1600 -ResY=900 -ForceRes
```

正常结束时，`Result.txt` 末行是 `END stages=37 errors=0`。添加 `-DWLite` 可检查轻量模式。详见 [CampusCheck.cpp](../XiangAn/Source/XiangAn/CampusCheck.cpp)。

### 从源码验证步行和路网

在仓库根目录运行 `python tools/prepare.py` 生成只供程序使用的两份索引。运行脚本仅需 Python 3 标准库。离线测试需要 C++20 编译器、zlib 开发文件及其链接库。下例适用于安装了这些组件的类 Unix 环境。

```sh
python3 tools/prepare.py
src=XiangAn/Source/XiangAn
c++ -O2 -std=c++20 -I"$src" "$src/WalkGround.cpp" "$src/WalkNetwork.cpp" Tests/RouteProbe.cpp -lz -o RouteProbe
./RouteProbe XiangAn/Content/Walk Tests/route_pairs.tsv
```

上述命令运行仓库提供的全部 1,389 组路线。额外的地面和飞行对照依赖原工程生成的参考记录，未打入试玩包。

### 编译原生模块

本版使用 Unreal Engine 5.7.4 和 Windows x64 工具链。开发者可在获得匹配的引擎后，从仓库根目录编译原生目标。把环境变量 `UE_ROOT` 设为引擎安装根目录。

```powershell
$project = (Resolve-Path .\XiangAn\XiangAn.uproject).Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" XiangAn Win64 Shipping "-Project=$project" -WaitMutex
```

仓库不含编辑器的原始地图、纹理和模型，无法仅凭仓库重新烘焙场景。若只修改原生逻辑，可在同版下载包的副本中测试新编译的 `XiangAn\Binaries\Win64\XiangAn-Win64-Shipping.exe`。保留顶层启动程序和整个已打包的场景。需要重新生成场景或更改包内数据时，须另行具备原始资源。
