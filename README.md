# STM32 Watch

[![Firmware CI](https://github.com/Zeppel11111/STM32-Watch/actions/workflows/ci.yml/badge.svg)](https://github.com/Zeppel11111/STM32-Watch/actions/workflows/ci.yml)

STM32F103 + FreeRTOS 的单色手表固件。左侧绘制模拟表盘，右侧显示年月日和 24 小时时间。当前设计的重点是保持走时、降低 OLED 总线流量，并在外设出错后恢复一致画面。

[架构与演进](docs/ARCHITECTURE.md) · [测试与验收](docs/TESTING.md) · [协作规则](AGENTS.md)

## 版本范围

当前版本包含 RTC、动态表盘、OLED 局部刷新、WatchApp 应用层、RTC 与 OLED 独立恢复及 CDC 发送保护。[按键组件](docs/BUTTON.md) 已提供纯 C11 状态机、三路上拉输入及 BSP_Key 读取接口。静态 KeyScanTask 每 10 ms 采样，WatchApp 通过 FIFO 消费并输出 KEY 日志。OK 短按打开菜单，在 [Gallery](docs/UI_FRAMEWORK.md) 中浏览外置 Flash 图片。Phase 5 调度、栈余量及过载行为待上板验证，见[测试与验收](docs/TESTING.md)。

## 硬件与资源

| 项目 | 当前配置 |
|---|---|
| MCU | Watch.ioc 选择 STM32F103C(8-B)Tx。链接脚本限定 64 KiB Flash、20 KiB SRAM |
| OLED | 按 SH1106 页寻址，128 × 64，列偏移 2。I2C1 的 PB6 为 SCL，PB7 为 SDA。7 位地址 0x3C |
| RTC | 依赖外部 32.768 kHz LSE。备份域 DR1 保存有效标记。断主电源保时需核实板上 VBAT |
| 日志 | USB FS CDC，PA11 DM、PA12 DP。调试接口使用 PA13、PA14 |
| SPI2 | PB12 FLASH_CS 初始化时预置高，PB13 SCK、PB14 MISO、PB15 MOSI。主机全双工、Mode 0、8 位、MSB、软件 NSS，36 MHz 八分频。启动等待后执行一次 [W25Q128JVSIQ 只读探测](docs/W25Q128.md) |
| 调度 | FreeRTOS + CMSIS-RTOS2，内核 1000 Hz，HAL 时基 TIM4 |

## 构建与上板

安装 CMake ≥ 3.22、Ninja 和 Arm GNU 工具链，确保 arm-none-eabi-gcc、g++ 对应的交叉编译器等程序在 PATH 中。在仓库根目录运行以下命令。

~~~sh
cmake --preset Debug
cmake --build --preset Debug
arm-none-eabi-size build/Debug/Watch.elf
~~~

默认开发使用 Debug（-Og -g3）。需要逐行跟踪或局部变量被优化时，把命令中的 Debug 全部换成 DebugFull（-O0 -g3）。发布使用 Release（-Os -g0）。在 VS Code 的 CMake Tools 选择同名配置和构建预设，核对调试器加载 build/<预设>/Watch.elf。现有 IntelliSense 路径仍指向 build/Debug/compile_commands.json。DebugFull 仅供本地诊断，链接超限必须如实处理。CI 继续运行固件 Debug、Release，宿主工程独立配置。

用支持 ELF 的 SWD 调试器加载对应文件。初次运行先确认屏幕地址和 LSE 实装，复位后等待启动延时。仅在首次选源、DR1 为空且计数为零时以 WatchRTC.c 的编译时间初始化。已有时钟源时保留计数，即使 DR1 标记缺失也不重写。

- 看见 RTC/LSE ERROR 时，先查晶振和已有备份域时钟源。硬件故障后约 5 秒再尝试初始化，LSE 另有最多约 5 秒的分轮启动等待。
- SET RTC TIME 表示日期超出 2000–2099 年范围。可进入 Settings → Date & Time，由用户确认新日期时间后校时。
- OLED 离线后每隔至少 1 秒再探测。黑屏时先看 I2C1 的 ACK 和初始化命令，再查供电、方向及列偏移。USB 未枚举时可能没有日志。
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

[分析脚本](.github/scripts/analyze.py) 用各预设的目标编译参数运行 GCC `-fanalyzer`，检查 App、BSP、Components 和含手写逻辑的 freertos.c、usb_device.c、usbd_cdc_if.c。第三方库参与构建，但不单独分析其源文件。缺少分析目标、编译失败或新增告警会使任务失败。分析脚本仍保留 WatchApp.c 快照提交行的历史限定例外。Phase 5 显式初始化时间快照后，本地分析未再报该告警。

CI 不执行烧录、部署或硬件验收。板级测试见[测试清单](docs/TESTING.md)。

## 从哪里读代码

从 [StartDefaultTask](Core/Src/freertos.c) 进入 [WatchApp](App/WatchApp.c)。USB 初始化后，WatchApp_Init 初始化日志和状态并启动 [KeyInput](App/KeyInput.c)。WatchApp_Step 返回设备等待预算，WatchApp_Wait 在这段时间内收取按键事件。正常帧沿 WatchRTC_Get → WatchFace_Update → OLED_UpdateArea 跟踪。图元与文字分别在 BSP/OLED/OLED_GFX.c 和 OLED_Text.c，USB 日志入口在 Components/Log/log.c。
