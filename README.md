# Voxel

体素引擎工程集合。

| 版本 | 平台 | 说明 |
|---|---|---|
| **2.0.0** | Windows (D3D11) | 当前版本，见下 |
| 1.x | Windows (D3D11) | `voxel-j.cpp` 历史版本 |
| — | Android (Vulkan) | 已迁移到独立仓库 [VoxelAndroid](https://github.com/HXStudioShiroko/VoxelAndroid) |

---

# 2.0.0 — Windows / Direct3D 11

## 文件

| 文件 | 说明 |
|---|---|
| `HXVoxel_dx11_colored.cpp` | 主程序：渲染、地形、体积云、昼夜、控制台 |
| `HXVoxel_mod.cpp` | Mod 编辑器：地形生成参数、导出 `mod.json` |
| `resources.rc` | RCDATA 资源（31 张方块贴图 + 预编译着色器字节码） |

## 特性

- **体积云**：半分辨率 raymarch + 高空域扭曲 + Worley 鼓包 + 等值面侵蚀；每列独立云顶；五阶段生命周期（层积云→高积云→中积云→浓积云→砧状积雨云→消散）；α/β/γ 三种雷暴尺度
- **昼夜循环**：一天 720 秒，太阳沿大圆运动，日出日落有暖色霞光（红度受限，避免血色）
- **太阳阴影**：2048² 阴影贴图 + 5 抽 PCF；云影投地（160×160 俯视光学厚度图）
- **着色器预编译**：`fxc` 在构建期编译为 `.cso`，作为 RCDATA 嵌入 exe，运行时零编译（启动无黑屏）
- **控制台**：`` ` `` 打开，支持 `/time set <0-24>`、`/cl mak <a|b|g|x> <拉伸> <砧>`
- **帮助面板**：`Alt+Ctrl+L` 打开完整使用说明

## 构建

需要 Visual Studio 2019（MSVC）、Windows SDK、`fxc.exe`：

```bat
:: 1) 编译着色器为 .cso 并生成 shaders.rc
py -3 extract_shaders.py
py -3 gen_shader_rc.py

:: 2) 编译资源
rc /fo resources.res resources.rc

:: 3) 编译主程序
cl /EHsc /std:c++17 /utf-8 /O2 /MD /DNDEBUG /DNOMINMAX ^
   HXVoxel_dx11_colored.cpp ^
   /link resources.res shaders.res ^
   d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib ^
   d2d1.lib dwrite.lib comdlg32.lib windowscodecs.lib ole32.lib
```

## 操作

- WASD 移动、鼠标转视角、Space 跳跃、Shift 疾跑
- 左键放置方块、右键挖掘、滚轮换方块
- O 切换太阳阴影
- M / N 切换生存 / 旁观
- `` ` `` 控制台　`Alt+Ctrl+L` 使用说明

## 版本历史

### 2.0.0
- 重写体积云：五阶段积雨云生命周期、α/β/γ 尺度、花椰菜轮廓
- 昼夜循环 + 受控红度的朝霞晚霞
- 太阳阴影贴图 + 云影投地
- 着色器全预编译（启动时间从数秒降到 0.33s）
- 控制台 `/time`、`/cl mak`；Alt+Ctrl+L 帮助面板

### 1.x
- `voxel-j.cpp`：早期体素引擎
