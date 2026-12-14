# 林克 · 空间版 0.4.5

这是面向 PICO 头显的 Android Spatial 工程，包名为 `com.jacksonworld.riverlights.spatial`。它和 0.4.3 使用不同的应用目录，进度各自保存。

## 安装

[下载 0.4.5 的独立签名 APK](https://github.com/JacksonGreatWorld/Riverlights-VR/releases/download/v0.4.5/Link-Spatial-0.4.5.apk) · [核对 SHA-256](./SHA256SUMS.txt) · [0.4.3 旧版](https://github.com/JacksonGreatWorld/Riverlights-VR/tree/827148982cf95e07c13d926018060db9a7260fdd)

需要 Android 15 或以上、支持 PICO Spatial SDK 6.1.9 和 OpenXR 的 arm64 头显，以及左右手柄。安装后请从应用库打开「林克 · 空间版」。独立签名包与平台签名包可能无法互相覆盖。更换安装渠道前请先确认签名和进度，卸载会移除本地存档。

## 体验

在空间窗口选一个地点，查看当地的实景预览、下一步目标和神庙，点「进入旷野」。初次推荐「晨光河湾」，沿小路收集两颗光种。下次打开可从已存区域继续。两次游玩之间会保留任务计数、圣印、所在区域和法器，限时挑战会重新开始。

| 操作 | 手柄 |
| --- | --- |
| 移动、冲刺 | 推左摇杆，按住 B |
| 转身、回头、回正 | 右摇杆左右转向，下拨回头，按下回正 |
| 跳跃、滑翔 | 捏左握把跳跃，下落时再捏一次开伞 |
| 攀爬 | 面向岩壁向前推左摇杆，同时按住左扳机 |
| 交互 | 靠近苹果、营火或神庙入口按 A |
| 换法器、施法 | 按 X 切换，右扳机施法 |
| 远行图 | 短按 Y，左摇杆选择，A 传送 |
| 回到落脚点或离开神庙 | 长按 Y |
| 返回空间窗口 | 同时按住 X 和 Y 约两秒 |

## 工程结构

- Android Spatial SDK 6.1.9 负责空间窗口、20 个地点的选区和进度显示。场景预览取自本工程的三维渲染。
- 同一个 APK 内的非导出 GameActivity 在独立进程中使用 OpenXR 与 OpenGL ES 3，保留原来的双眼渲染、手柄和关卡。
- 两端共用 `engine/src/Journal.h` 和 `SaveBook.h`。游戏进程原子写入应用私有目录的 `expedition-v1`，窗口在恢复时校验并读取。
- 资源来源见 [Credits.md](Credits.md) 与 `app/src/main/assets/Sources.md`。

## 构建

使用 JDK 17、Android SDK 35 和根目录中的 Gradle 8.13。运行 `./gradlew assembleRelease`，输出 `app/build/outputs/apk/release/app-release-unsigned.apk`。默认使用随附的 arm64 库，无需在 Gradle 环节编译 C++。工程未包含签名密钥，真机安装前另行签名。

修改原生代码后，在装有 NDK 28.2.13676358 的 macOS 或 Linux 上运行 `engine/rebuild.sh` 重新生成两个库，再执行 Gradle。脚本从 Maven Central 取 Khronos OpenXR Loader 1.1.49 并验证校验和及许可证。运行 `engine/check.sh` 可用 clang++ 和 glslangValidator 执行逻辑、数据及着色器检查。真机安装使用 `pico-cli app install <已签名的APK路径> --device <序列号> --replace`，启动使用 `pico-cli app launch com.jacksonworld.riverlights.spatial --device <序列号>`。

Vibe Lab 使用平台构建和签名。这里提供的 SHA-256 只适用于 GitHub 的独立签名包。

## 0.4.5 近景植被

- 草地按 8 米网格流式加载。细部草叶、阔叶、野花和基础草簇分别在距角色约 8、16、21.5 米处完成淡出。距离由左右眼共用，低精度档保留相同草根。地块中心在 29 米内加载，超过 30 米释放。
- 混交林的近景树木使用真实树干、分枝、外缘针叶和阔叶。近景档按林块中心距角色 24 米启用，27 米退出。河湾原有果树与互动保持不变。
- 本地 macOS 预览使用系统 OpenGL 与 Homebrew 的 libpng 和 jpeg-turbo。可通过 `engine/preview/render.sh` 检查 11 个机位，以及四个树种的索引、UV 和分档草根位置。执行 `engine/preview/catalog.sh` 可重绘空间选区图片并验证 20 个落点、121 个移动位置。仅需重烘焙枝叶纹理时运行 `engine/preview/bake.sh`。构建 Android APK 不依赖这些脚本。
