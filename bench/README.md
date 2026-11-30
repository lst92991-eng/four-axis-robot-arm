# Windows 台架入口

使用 Python 3.13 或更新版本、Visual Studio x64、CMake、Ninja 和 OpenCV 5.0.0 C++ SDK。将 SDK 的 CMake 配置目录设为 `OpenCV_DIR`，然后运行 [01-build.cmd](01-build.cmd)。USB-CAN 和 ADB 仅供台架接入。课堂 C++ 的走棋和运动逻辑仍在各自模块。

| 编号 | 用途 |
| --- | --- |
| [00](00-check.cmd) | 读取 CAN 反馈，四轴首装时加 `--four`。 |
| [10](10-flash.cmd) · [11](11-update.cmd) | SWD 首装或 CAN 更新。指定轴号，加 `--write` 才写入。 |
| [12](12-camera.cmd) | 一张相机原图。可用 `--url` 指定 RTSP。 |
| [13](13-electrical.cmd) · [14](14-reference.cmd) | 电角标定、机械参考。分别加 `--run`、`--write` 才执行。 |
| [20](20-grid90.cmd) | 空吸头定位 90 格，加 `--plan` 仅算角度。现场表可填 `[z].hover_deg`。 |
| [21](21-pick90.cmd) | 用一颗棋子依次取放。用 `--start 3 4` 指定起点，加 `--plan` 仅算角度。 |
| [30](30-vision-replay.cmd) | 回放保存的相机图像与 NPU 张量。 |
| [40](40-game-sim.cmd) | C++ 对局仿真。用 `--all` 跑完整场景。 |
| [50](50-game.cmd) | 终端对局。 `--plan` 运行离线示例。 |

安装时填写 [TOML 模板](../config/installation.toml) 并存入 `config/site/installation.toml`。命令 20、21、50 也接受 `--site`。盘外弃子位需示教，离线规划缺省使用 [独立夹具](../tests/fixtures/classroom.toml)。轮到玩家时在实盘走子，移开手后回车确认。等待玩家时可键入 `quit` 结束，成功核盘后才记谱。启用实机控制前核对整段换肘路径。

诊断和巡点记录位于 `output/bench/runs/`。Windows 预览图更新在 `output/bench/preview.jpg`。现场可用 `SCARA_CAN_SERIAL`、`SCARA_ADB`、`ANDROID_SERIAL` 选择适配器和板。
