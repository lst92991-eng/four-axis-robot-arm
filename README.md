# SCARA 中国象棋机器人

用 RV1106 板载相机识别中国象棋，Pikafish 返回合法走法和应手，机械臂搬动棋子并核对结果。课堂代码使用 C++17、OpenCV 5.0.0 和 RKNN。行 0 在黑方底线，行 9 在红方底线。列 0～8 从红方视角由左往右。

## 从一手棋读起

1. [程序入口](app/game_main.cpp)调用 [对局流程](app/game.cpp)，加载安装表，开局、逐手执行并收尾。
2. [一手棋](app/game.cpp)读合法表，执行取放或确认人类走法，成功后记谱。
3. [读盘](vision/read_board.cpp)取原图、裁剪、推理、归格，连续三帧相同后交付盘面。
4. [安装标定](app/site.cpp)用双肘同点驱动角和三个棋盘角生成 90 格。[成段搬棋](motion/move.cpp)负责抬升、横移、吸放、回观察位。

## 安装与验证

以[安装表](config/installation.toml)为模板填写 `config/site/installation.toml`。先示教左右肘对准同一棋子，再记录红左、红右、黑左的像素与驱动角，最后补齐贴子、搬运、观察和盘外弃子位。模板中的弃子位待实测。读取另一份现场表可用 `SCARA_SITE`。

- Windows 在项目根目录运行 [01-build.cmd](bench/01-build.cmd)，再运行 [40-game-sim.cmd](bench/40-game-sim.cmd) `--all`。 [台架命令说明](bench/README.md)
- RV1106 用 OpenCV 5.0.0 SDK、RKNN SDK 和 `-DSCARA_WITH_RKNN=ON -DBUILD_TESTING=OFF` 配置并构建 `scara_game`。 [启动脚本](tools/run-game.sh)
- RV1106 原生 SPI-CAN 和磁铁接口待接入，本仓库提供视觉与对局的离线验证。正式 SPI-CAN 和电磁铁接入点位于 [drive.cpp](motion/drive.cpp)，按键与屏幕接入点位于 [operator.cpp](app/operator.cpp)。既有 Windows 实机路线用 USB-CAN 和 ADB。重构后的动作顺序及新换肘路径待复验。
- [课堂重构验收](docs/课堂重构验收.md) · [双肘与 90 格实测](docs/双肘标定与90格实测_2026-11-27.md) · [课堂复现顺序](docs/上层复现与重构.md) · [R13 装配](docs/cad/R13装配与标定.md) · [代码写法](docs/课堂代码写作规范.md)
