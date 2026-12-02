# SCARA 中国象棋机器人

用 RV1106 板载相机识别中国象棋，Pikafish 返回合法走法和应手，机械臂搬动棋子并核对结果。课堂代码使用 C++17、OpenCV 5.0.0 和 RKNN，底层模块（`Camera`、`YoloDetector`、`BoardGeometry`、`ChessGame`、`ChessEngine`、`ArmModel`、`Drive`、`ArmMotion`、`SiteConfig`、`Operator`）采用轻量级面向对象封装，顶层对局与核盘控制流（`Game_run`、`Vision_readBoard`）保持面向过程顺序编排。行 0 在黑方底线，行 9 在红方底线。列 0～8 从红方视角由左往右。

## 目录划分

- **课堂手敲主线**：`vision/`、`motion/`、`chess/`、`app/`
- **第三方与底层桥接**：`third_party/`（RKNN 模型与解码、Pikafish 引擎与管道、TOML 配置读取、交叉编译工具链）
- **运行与台架脚本**：`scripts/`
- **测试与临时台架**：`test/`（直接删除整个 `test/` 目录不影响正式程序编译）
- **电机板固件与文档**：`firmware/`、`images/`、`docs/`

## 从一手棋读起

1. [程序入口](app/game_main.cpp)调用 [对局流程](app/game.cpp)，加载安装表，开局、逐手执行并收尾。
2. [一手棋](app/game.cpp)读合法表，执行取放或确认人类走法，成功后记谱。
3. [读盘](vision/read_board.cpp)取原图、裁剪、推理、归格，连续三帧相同后交付盘面。
4. [安装标定](app/site.cpp)用双肘同点驱动角和三个棋盘角生成 90 格。[成段搬棋](motion/move.cpp)负责抬升、横移、吸放、回观察位。

## 安装与验证

以 [installation.toml](installation.toml) 为模板填写 `site/installation.toml`（或直接通过 `SCARA_SITE` 指定）。先示教左右肘对准同一棋子，再记录红左、红右、黑左、黑右四个印刷角点的原图像素。实物示教记录红左、红右、黑左三处的驱动角，最后补齐贴子、搬运、观察和盘外弃子位。模板中的弃子位待实测。

- Windows 在项目根目录运行 [01-build.cmd](scripts/01-build.cmd)，再运行 [40-game-sim.cmd](scripts/40-game-sim.cmd) `--all`。 [台架命令说明](test/bench/README.md)
- RV1106 用 OpenCV 5.0.0 SDK、RKNN SDK 和 `-DCMAKE_TOOLCHAIN_FILE=third_party/cmake/rv1106.cmake -DSCARA_WITH_RKNN=ON -DBUILD_TESTING=OFF` 配置并构建 `scara_game`。 [启动脚本](scripts/run-game.sh)
- RV1106 原生 SPI-CAN 和磁铁接口待接入，本仓库提供视觉与对局的离线验证。正式 SPI-CAN 和电磁铁接入点位于 [drive.cpp](motion/drive.cpp)，按键与屏幕接入点位于 [operator.cpp](app/operator.cpp)。既有 Windows 实机路线用 USB-CAN 和 ADB。重构后的动作顺序及新换肘路径待复验。
- [课堂重构验收](docs/课堂重构验收.md) · [双肘与 90 格实测](docs/双肘标定与90格实测_2026-11-27.md) · [课堂复现顺序](docs/上层复现与重构.md) · [R13 装配](docs/cad/R13装配与标定.md) · [代码写法](docs/课堂代码写作规范.md)
