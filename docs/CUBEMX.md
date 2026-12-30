# CubeMX 再生成与依赖检查

## 配置源

使用当前分支磁盘上的 Watch.ioc。切分支或外部修改后关闭旧编辑会话，重新打开并核对参数。不要用历史工程或旧窗口直接覆盖工作区。

|资源|当前配置|
|---|---|
|MCU|STM32F103C8T6，64 KiB Flash、20 KiB SRAM，SWD PA13/PA14|
|按键|PB10 KEY_UP、PB0 KEY_DOWN、PA7 KEY_OK，GPIO_Input、GPIO_PULLUP，低有效，无 EXTI|
|显示|PB6/PB7 复用开漏，I2C1 Fast Mode 400 kHz，Duty Cycle 2，应用任务独占 SH1106|
|调试|PA13/PA14 SWD，PA11/PA12 留空，USB Device 和 PCD 关闭|
|时钟|SYSCLK 72 MHz，APB1 36 MHz，HAL 时基 TIM4，FreeRTOS 1000 Hz|
|RTC|PC14/PC15 外接 LSE，WatchRTC 管理备份域，CubeMX 不启用 RTC 初始化|
|SPI2（feature/flash）|PB12 FLASH_CS，输出前置高。PB13/14/15 分别为 SCK/MISO/MOSI，主机双线 8 位、Mode 0、MSB、软件 NSS、八分频。BSP-011 检查片选写高及三个按键上拉|
|代码生成|ProjectManager.LibraryCopy=0，完整复制库，保留 USER CODE|

## 回退原因

出问题的配置将 LibraryCopy 从 0 改回 1，且三个按键仅剩输入模式，丢失标签和上拉。生成的 main.h 没有 KEY 宏，gpio.c 使用 NOPULL。即使测试和文档曾使用 PA6，本阶段确定使用 PA7。无法从差异判断具体是哪次 UI 操作导致回退。

按需复制仅保留 CubeMX 识别的依赖。WatchRTC 独立管理时钟，因此生成器看不到 RTC 需求，可能清掉两个 .c 与两个 .h。仅关闭删除旧文件不能避免该问题。根 CMake 在 hal_conf 未定义 HAL_RTC_MODULE_ENABLED 时通过接口目标传递宏，检查 STM32_Drivers 后只补缺少的 rtc 和 rtc_ex 源文件。它不会还原丢失的文件。请保留与工程匹配的 STM32CubeF1 版本，不引入 MX_RTC_Init、自动复位备份域或启动写时间。禁止为保留 HAL 文件而开启第二套日历初始化。

## 再生成流程

1. 记录基线与未跟踪文件，备份含删除记录的工作区。在独立副本复制完整工程，排除 .git 与构建目录，先运行 `python tools/check_project_config.py`。
2. 在 CubeMX 内只改预期外设，保存并对照上表。先检查 .ioc，再 Generate Code。也可用 CubeMX 的 -q 脚本，依次写入 `config load <副本中 Watch.ioc 的绝对路径>`、`project generate`、`exit`。核对日志 OK 和实际输出路径。
3. 复查四个 RTC 文件、按键宏、GPIOA/B 时钟、输入上拉和低有效读取。核对 main、freertos 的 USER CODE，保持 StartDefaultTask → WatchApp_Init → WatchApp_Wait(WatchApp_Step())。根 CMake 负责 App/BSP/Components，检查生成的子目录与根目录没有重复登记。
4. 固件分别对 Debug、DebugFull、Release 执行以下序列，独立宿主仅运行 Debug、Release。源码检查可在配置前定位缺失，带编译数据库的检查再确认最终定义和编译次数。BSP-011 通过真实 gpio.c 检查时钟和上拉。测试替身必须随新增的 GPIO 输出接口在宿主目录独立更新。
5. 只纳入实际依赖，排除全库复制产生的未引用驱动、缓存及路径噪声。对照 [TESTING](TESTING.md) 回归 GPIO、SWD、OLED、RTC 复位保持和按键时序。

~~~sh
python tools/check_project_config.py
cmake --preset Debug
python tools/check_project_config.py build/Debug/compile_commands.json
cmake --build --preset Debug --clean-first
python .github/scripts/analyze.py build/Debug/compile_commands.json
cmake -S tests/host -B build/host-Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host-Debug
ctest --test-dir build/host-Debug --no-tests=error --output-on-failure
~~~

## Phase 0.5 隔离验证

CubeMX 6.16.1 在两套独立副本实际生成成功。A 为按键基线。B 在 A 上增加 PB12 FLASH_CS 推挽输出，初始化前置高，PB13/14/15 为 SPI2 SCK/MISO/MOSI，主机双线 8 位 MSB、Mode 0、软件 NSS、36 MHz ÷ 8，未启用 DMA 或 SPI 中断。B 的 GPIO Mock 额外支持片选写入并检查高电平。B 的 SPI2 文件与对应测试增量独立保管，主分支工作状态 A 不含 SPI2 初始化。

A、B 均保留 RTC 四文件和有效编译宏，两源各编译一次。按键配置、App 入口、I2C、OLED 及 CDC 路径保留。两套各通过 Debug / Release 固件链接和每种配置 66 项宿主测试。[资源差异](MEMORY.md) 来自 ELF 和 MAP。未烧录，未测电平、时序和备份保持。

## Phase 4.7 隔离验证

CubeMX 6.16.1 在移除 USB 的独立工程副本生成成功。没有生成 USB 专属源码或依赖。CubeMX 会重新记录 `RCC.USBFreq_Value=72000000` 作为时钟树派生值，USB 外设、源选择及中断保持禁用，生成的初始化未启用 USB 时钟。主工程未保留该派生字段。

核对保留了 RTC 四个 HAL 文件、WatchApp 入口及任务保护钩子，以及原 GPIO、I2C1、SPI2、时基和链接容量。隔离副本的源码及两套编译数据库均通过配置检查，Debug 与 Release 都成功链接。
