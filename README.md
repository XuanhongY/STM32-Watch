# STM32 Watch

<!-- portfolio-demo -->
## 实机演示 · 三键操作与 OLED 界面

[![按键切换表盘与图标菜单](docs/demo/preview.gif)](docs/demo/demo.mp4)

[查看完整演示（45 秒，静音）](docs/demo/demo.mp4) · 从像素猫表盘进入图标菜单，浏览设置页，再切换表盘。视频展示开发中的固件，界面可能与当前分支不同。


[![Firmware CI](https://github.com/Zeppel11111/STM32-Watch/actions/workflows/ci.yml/badge.svg)](https://github.com/Zeppel11111/STM32-Watch/actions/workflows/ci.yml)

STM32F103 + FreeRTOS 的单色手表固件。左侧绘制模拟表盘，右侧显示年月日和 24 小时时间。当前设计的重点是保持走时、降低 OLED 总线流量，并在外设出错后恢复一致画面。

[架构与演进](docs/ARCHITECTURE.md) · [测试与验收](docs/TESTING.md) · [协作规则](AGENTS.md)

## 版本范围

v0.5.0 已发布。当前开发分支保留 RTC 表盘秒位局刷。短按 OK 进入 PixelSoft 图标菜单，顺序为 Watch、Gallery、Games、Tools、Pet、Settings。UP / DOWN 移动，短按 OK 进入或确认，长按 OK 逐级返回。一级循环，四行列表到端停止，返回保留选择和窗口。Watch、Games、Tools、Pet 及 Settings 中的 Watch Face 为占位入口。

- Gallery 浏览 W25Q128 中的预置图片。普通固件不安装演示图片。
- Settings 可编辑日期时间、亮度和自动熄屏。唤醒时第一组按键只点亮屏幕。亮度与熄屏时间使用外置 Flash 双扇区保存，RTC 独立走时。Reset Settings 只恢复亮度 50% 和熄屏 30 秒，不删除图片或修改 RTC。
- Settings → About 提供 Device & Version、Memory 和 Storage。版本取最近可达的正式标签，可用短提交号、工作区标记及构建类型核对固件。

当前开发分支准备 v0.6.0。动画复用同一 OLED 显存，由应用任务按时间推进。六项菜单视觉方案已获确认，发布候选实板回归见[测试与验收](docs/TESTING.md)，同工具链版本对比见[资源审计](docs/MEMORY.md)。

一代手表使用 ST-Link SWD 烧录与调试，已移除 USB CDC、USB 日志及上位机通信。UART + USB 转 TTL 可作为后续独立调试方案。

## 硬件与资源

| 项目 | 当前配置 |
|---|---|
| MCU | Watch.ioc 选择 STM32F103C(8-B)Tx。链接脚本限定 64 KiB Flash、20 KiB SRAM |
| OLED | 按 SH1106 页寻址，128 × 64，列偏移 2。I2C1 Fast Mode 400 kHz，PB6 为 SCL，PB7 为 SDA。7 位地址 0x3C |
| RTC | 依赖外部 32.768 kHz LSE。备份域 DR1 保存有效标记。当前板没有备用电池，断主电源不保证保时 |
| 调试 | ST-Link SWD，PA13 SWDIO、PA14 SWCLK。PA11、PA12 保持未分配 |
| SPI2 | PB12 FLASH_CS 初始化时预置高，PB13 SCK、PB14 MISO、PB15 MOSI。主机全双工、Mode 0、8 位、MSB、软件 NSS，36 MHz 八分频。启动等待后执行一次 [W25Q128JVSIQ 只读探测](docs/W25Q128.md) |
| 调度 | FreeRTOS + CMSIS-RTOS2，内核 1000 Hz，HAL 时基 TIM4 |

## 构建与上板

安装 CMake ≥ 3.22、Ninja 和 Arm GNU 工具链，确保 arm-none-eabi-gcc、g++ 对应的交叉编译器等程序在 PATH 中。在仓库根目录运行以下命令。

~~~sh
cmake --preset Debug
cmake --build --preset Debug
arm-none-eabi-size build/Debug/Watch.elf
~~~

默认开发使用 Debug（-Og -g3）。发布构建将两条 CMake 命令中的 Debug 换为 Release（-Os -g0，默认开启 LTO）。如需对照普通 Release，在独立目录配置 `cmake --preset Release -B build/ReleaseNoLTO -DWATCH_RELEASE_LTO=OFF`。DebugFull（-O0 -g3）仅供诊断。

VS Code 安装支持 `stlinkgdbtarget` 的 STM32Cube 扩展，在仓库根目录选择 **STM32 Watch Debug (ST-Link)**。Ctrl+Shift+B 只构建，F5 先运行同一[构建任务](.vscode/tasks.json)，再用 [ST-Link 配置](.vscode/launch.json) 加载 `build/Debug/Watch.elf` 的镜像和符号。F5 固定使用 Debug，不跟随其他预设。GalleryDemo 是独立的可选配置，使用手动构建的 `build/GalleryDemo/Watch.elf`。

任务需要 Python 3（Windows 用 `python`，其他平台用 `python3`）。[构建入口](tools/build_debug.py) 优先使用 PATH，Windows 缺少工具时查找当前用户 STM32Cube bundles。配置时强制关闭演示安装，失败返回非零。建议在个人设置中将 `debug.onTaskErrors` 设为 `abort`，失败时不要选择继续调试。个人 settings.json、IntelliSense 配置和工具安装路径不入库。

用支持 ELF 的 SWD 调试器加载对应文件。初次运行先确认屏幕地址和 LSE 实装，复位后应用保留 100 ms 外设上电裕量。仅在首次选源、DR1 为空且计数为零时以 WatchRTC.c 的编译时间初始化。已有时钟源时保留计数，即使 DR1 标记缺失也不重写。

- 看见 RTC/LSE ERROR 时，先查晶振和已有备份域时钟源。硬件故障后约 5 秒再尝试初始化，LSE 另有最多约 5 秒的分轮启动等待。
- SET RTC TIME 表示日期超出 2000–2099 年范围。可进入 Settings → Date & Time，由用户确认新日期时间后校时。
- OLED 离线后每隔至少 1 秒再探测。黑屏时先看 I2C1 的 ACK 和初始化命令，再查供电、方向及列偏移。
- 正常运行时观察秒位、跨分钟的指针和跨午夜的日期。总线验收见[测试清单](docs/TESTING.md)。

按键接线为 PB10、PB0、PA7，低有效。扩展外设前阅读 [CubeMX 再生成流程](docs/CUBEMX.md) 和 [资源审计](docs/MEMORY.md)。

## 持续集成

[Firmware CI](.github/workflows/ci.yml) 在 push、拉取请求和手动运行时分别用干净的 Ubuntu 24.04 环境构建 Debug 与 Release。手动运行需要工作流已进入默认分支且操作者具有写权限。在 GitHub 打开 Actions → Firmware CI → Run workflow，选择分支后启动。徽章默认显示默认分支，请在运行详情中核对实际分支与提交。

四个任务都应显示绿色。Firmware 两套在编译前检查 CubeMX 配置与编译数据库。Host 两套使用原生 GCC、独立目录和 CTest，上传 Host-Debug、Host-Release 的 JUnit XML 和 LastTest.log，保留 14 天。Summary 显示链接器的 Flash、RAM 用量和 GNU size 输出。容量以链接脚本为准，RAM 包含静态堆及链接预留，不能用来推断任务栈高水位。Artifacts 中的 Watch-Debug 和 Watch-Release 保留 14 天，包含 ELF、MAP 和可用的配置、编译、资源及分析报告。失败时先打开对应任务的首个失败步骤，部分产物可能尚未生成。

Linux 使用 CMake、Ninja、Python 3、gcc-arm-none-eabi、binutils-arm-none-eabi 与 libnewlib-arm-none-eabi。按上面的预设构建后，可以重跑静态分析。

~~~sh
python3 .github/scripts/analyze.py build/Debug/compile_commands.json
python3 .github/scripts/analyze.py build/Release/compile_commands.json
~~~

[分析脚本](.github/scripts/analyze.py) 用各预设的目标编译参数运行 GCC `-fanalyzer`，检查 App、BSP、Components 和含手写逻辑的 freertos.c。分析时关闭 LTO，让 GCC 在当前编译单元内执行分析。第三方库参与构建，但不单独分析其源文件。缺少分析目标、编译失败或新增告警会使任务失败。分析脚本仍保留 WatchApp.c 快照提交行的历史限定例外。Phase 5 显式初始化时间快照后，本地分析未再报该告警。

CI 不执行烧录、部署或硬件验收。板级测试见[测试清单](docs/TESTING.md)。

## 从哪里读代码

从 [StartDefaultTask](Core/Src/freertos.c) 进入 [WatchApp](App/WatchApp.c)。WatchApp_Init 初始化状态并启动 [KeyInput](App/KeyInput.c)。WatchApp_Step 返回设备等待预算，WatchApp_Wait 在这段时间内收取按键事件。正常帧沿 WatchRTC_Get → WatchFace_Update → OLED_UpdateArea 跟踪。图元与文字分别在 BSP/OLED/OLED_GFX.c 和 OLED_Text.c。
