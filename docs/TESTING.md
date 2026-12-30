# 测试计划与验收记录

[架构](ARCHITECTURE.md) · [构建命令](../README.md)

以下是回归验收清单。[Firmware CI](../.github/workflows/ci.yml) 覆盖两套宿主测试、配置一致性、两种固件构建、资源报告和自研代码静态分析。临时主机模拟结果与板级验收分开记录。

## v0.5.0 发布准备（Phase 3G）

本地使用新的构建目录，MSVC Host Debug / Release 各 231/231，含 PixelSoft 一级菜单的六张 Golden。ARM GCC 14.3.1 固件 Debug / Release 均链接通过，GCC 静态分析各 36/36。源码和 Debug、Release、DebugFull 三份编译数据库均通过 CubeMX 配置检查。DebugFull 链接超限，详见[资源记录](MEMORY.md)。本次没有运行云端 CI、重新生成 CubeMX 工程或烧录硬件。

|范围|已有实板依据|尚待确认|
|---|---|---|
|RTC 表盘、Gallery、PixelSoft 一级及 Settings 导航|既有功能验收记录，含 Gallery 断电重启和返回记忆|完整候选固件复测、总线与按键延迟|
|Brightness、Screen Off、Date & Time|用户确认功能通过|定量测量及未单独确认的异常路径|
|Settings 持久化、System Info|用户确认功能通过，设置保存期间断电后可恢复|保存耗时、断电发生的精确阶段与时序、逐项诊断值|
|Reset Settings|用户确认恢复默认配置通过|取消、唤醒、重启及失败重试的逐项结果未单独提供|
|USB 与 SRAM 优化|用户确认枚举、重连、业务压力运行及堆栈检查通过|测试持续时间、负载、具体堆栈水位与队列测量值未提供|

CubeMX 6.16.1 对候选提交 `98cad1c` 的隔离副本执行再生成并返回 OK。加载时日志报告 RCC 的 FamilyName 和 MCOFreq_Value 参数提示。再生成后保留 USB 缓冲容量定义，源码及两份编译数据库通过配置检查，两套固件均能链接，Host Debug / Release 各 231/231（各含六张 Golden）。正式工作区未被覆盖。

下文按开发阶段保留历史数据。阶段性功能确认不替代单项故障注入和新版固件实测。

## 按键宿主回归

独立入口为 [tests/host](../tests/host/CMakeLists.txt)。在宿主 C11 编译环境分别运行 Debug、Release，命令和 BTN-001～034 输入见[按键测试记录](BUTTON.md)。Phase 5 每套包含 34 项行为、1 项生产消息布局、11 项 BSP 和 20 项集成测试。Phase 4 本地 MSVC 两套各通过 46/46。此前 Release 隔离负向验证将 BTN-024 期望值改为 0x02，实际 0x06，程序退出 1。正式用例仍要求 0x06。当前宿主任务见仓库 CI 配置。

| BSP 编号 | 验收条件 |
|---|---|
|001、002|UP 读 PB10，低为 true、高为 false，各读一次|
|003、004|DOWN 读 PB0，低为 true、高为 false，各读一次|
|005、006|OK 读 PA7，低为 true、高为 false，各读一次|
|007|负数、COUNT、42 返回 false|
|008|三键全部八种组合互不干扰|
|009|逐键核对 HAL 收到的端口、掩码和调用次数|
|010|非法编号不调用 HAL 读取|
|011|真实 MX_GPIO_Init 在时钟开启后将三键配置为输入上拉|

## Phase 5 本地回归

从 [BUTTON.md 第 17 节](BUTTON.md) 的独立宿主入口分别构建 Debug 和 Release。[test_input.c](../tests/host/test_input.c) 使用真实 KeyInput、BSP_Key、Button、WatchApp。有限脚本替代 GPIO、时钟、队列收发、任务创建、RTC 和显示，扫描任务在测试设定的最后一次延时退出。没有模拟内核抢占、优先级反转或真实 HAL。

| INPUT 编号 | 判据 |
|---|---|
|001～003|任务名、栈深和优先级正确，同轮 UP / DOWN / OK 顺序，SHORT 和 RELEASE 合为一条|
|004～007|24 槽时限流、23 槽仍收纯 REPEAT，31 槽保留关键事件，满载三键丢弃均计数|
|008|模拟丢失 RELEASE，排完旧消息，再无新边沿时仍以 SYNC 清除持键状态|
|009～010|跨回绕延迟 10 ms，115 ms 扫描间隔后重新定相且不补扫|
|011～012|RTC 失败跨回绕后 4999 / 5000 ms 边界，连续来键跨回绕仍按期结束 启动与运行各 100 tick 等待|
|013～014|队列、任务分别返回创建失败，记录故障，原表盘继续|
|015～016|UP / DOWN 连发，PA7 的 OK 在确认按下后 800 ms 产生 LONG 且不连发，OLED 999 / 1000 ms 重试边界，模拟栈和堆采样|
|017～018|混合掩码不归为纯 REPEAT，排完队列并跟踪按下和释放|
|019～020|模拟写屏失败后下帧全刷、设备耗时统计，连发期间暂停 1 s 后只报一次|

初轮占位实现 Debug 62 项中 15 项失败，RTC 重试路径已存在。集成后两套各 62/62。补测时混合掩码判定和设备耗时两项先失败，最终 MSVC Debug、Release 各 66/66。日志位于 build/button-Debug/p5-{red,green,limits-red,refactor}.log、build/button-Release/p5-{green,refactor}.log。ARM 本地两套均链接通过且静态分析 13/13。另用 CubeMX 6.16.1 在隔离副本完整生成，保留 WatchApp_Wait 入口并通过两套固件构建，资源见 BUTTON.md 第 15 节。未烧录，未运行本阶段云端工作流。

### 调试器观察

在 Debug 运行至少 5 秒后暂停全部任务，在 Watch 查看 key_diag。选择调试信息中的符号，勿用日志行数代替计数。各字段单写，volatile 只保证调试可见性。运行中没有其他任务把统计当作控制输入，唯一跨任务事件通道是 FreeRTOS 队列。实时窗口的多字段读取不是原子快照。核对等式应在负载结束、队列排空、暂停且不在一次更新中途时进行。未来若新增运行时读取接口，需要同步快照。

| 表达式或字段（以下字段均属于 key_diag） | 含义 |
|---|---|
| start_failed | 非零表示按键启动失败，defaultTask 走普通延时 |
| scan_count、max_scan_interval_ms、scan_deadline_miss | 扫描轮数、实际最大间隔、结束时已错过下一期限的轮数，非漏掉的周期总数 |
| event_generated、event_enqueued、repeat_dropped、critical_dropped | 按非空消息计数，生成数等于入队数加两类丢弃数（模 2³²） |
| event_consumed、sync_enqueued、sync_consumed | 普通和同步消息分别统计，排空后各自入队等于出队 |
| queue_high_watermark、app_pressed_mask | 历史最大槽数、消费端最近确认位图，三键松开且同步后应为 0 |
| max_event_latency_ms、max_device_step_ms | 从采样到接收的最大 tick 差（含同步消息），以及设备步骤最大耗时 |
| key_stack_min_words、app_stack_min_words | 每 100 轮扫描及每隔至少 1 秒的设备步骤分别采样本任务栈历史最小剩余元素。首次采样前 0 无意义 |
| heap_free_bytes、heap_min_bytes | 最近采样的 heap_4 可用字节及启动以来最低可用字节 |

观察 `key_diag.key_stack_min_words * 4`、`key_diag.app_stack_min_words * 4`。分别用 768、2048 减去剩余字节估算历史最大使用量。高水位依据未改写的填充值，只能估算。MSP 独立于任务 PSP，在中断或启动断点读取 MSP 和链接符号 _estack 的差，仅代表该时刻相对栈顶深度。要估计峰值需另做栈水印或跟踪，不能把链接预留 1024 B 当已测峰值。

### Phase 5 真实硬件验收（全部待执行）

1. H5-01 经授权烧录后在 RTOS 视图核对 defaultTask 24、KeyScanTask 25、启动无故障。在上电时按住 UP，确认初始等待期仍消费按键，进入表盘时无事件误触。
2. H5-02 三键分别短按和长按。检查 PRESS=1，SHORT|RELEASE=6，LONG=8，普通 RELEASE=2，边界 LONG|RELEASE=10。UP、DOWN 长按后约 150 ms 一次 REPEAT=16，OK 无连发。多键交错释放后 held 归零。
3. H5-03 连续按键覆盖跨分钟全刷、秒位局刷和 RTC 复位恢复。观察最大间隔、最大设备耗时、事件延迟和队列水位。正常负载初始目标为扫描间隔不超过 20 ms，critical_dropped 为 0，表盘持续更新。
4. H5-04 在可控故障条件下检查 OLED 离线和恢复、RTC 故障 5 秒重试。等待期间仍能采样和消费。同步 HAL 操作可能积压消息。禁止为测试复位备份域。
5. H5-05 在独立测试构建中只暂停消费者，保持扫描任务运行。长按 UP 和 DOWN 使 REPEAT 触及限流阈值，再交替按放填满。验证关键丢弃增加，恢复消费后 SYNC 生效、旧事件顺序保持、无卡键。全核断点不能模拟单任务阻塞。
6. H5-06 正常和故障压力下各记录至少 10 分钟，记录固件版本、两任务栈余量、最低 Heap、队列水位、最大延迟、超期轮数、丢弃和有无异常复位。对比前后快照后再决定栈和容量。不把停止调试造成的时序变化当正常峰值。

## Phase 4 板级验收记录

以下六项是原 PA7 接线的历史验收结果，开发者已确认全部通过。Phase 5 恢复 PA7 后须重新验收，尤其检查 OK 单独长按和释放。未记录具体电压或寄存器读数。下方操作步骤和预期值供复测参考。

| 编号 | 项目 | 结果 |
|---|---|---|
| H4-01 | GPIO 初始化 | 通过 |
| H4-02 | GPIO 空闲电平 | 通过 |
| H4-03 | 独立按键映射 | 通过 |
| H4-04 | 多按键同时按下 | 通过 |
| H4-05 | OLED 显示回归 | 通过 |
| H4-06 | RTC 走时及复位回归 | 通过 |

### 板级复测方法

1. 断电，用通断档确认各常开触点松开断路、按下接 GND。四脚按键先辨认内部相连的脚。分别接 PB10、PB0、PA7，避免接到电源或其他输出。
2. 烧录 Debug，在 main.c 的 MX_GPIO_Init 返回后暂停。通过 SWD 调试器的外设寄存器视图查看 RCC_APB2ENR 的 IOPAEN、IOPBEN 均为 1。STM32F1 每脚配置占四位，GPIOB_CRH[11:8]、GPIOB_CRL[3:0]、GPIOA_CRL[31:28] 均应为 0x8，且对应 ODR 位为 1，表示上拉输入。程序正常启动后再复核一次，排除后续外设重配置。
3. 在寄存器窗口刷新 GPIOB_IDR 和 GPIOA_IDR，或观察下表两个表达式。每次保持按键稳定后暂停重读，逐键松开应恢复第一行。多键同按时仅对应位清零。无需等待日志或屏幕变化。

| 操作 | GPIOB->IDR & 0x0401 | GPIOA->IDR & 0x0080 |
|---|---|---|
|全松开|0x0401|0x0080|
|仅 UP|0x0001|0x0080|
|仅 DOWN|0x0400|0x0080|
|仅 OK|0x0401|0x0000|
|全按下|0x0000|0x0000|

4. 用万用表直流电压档对 GND 测量各脚，松开接近板上 VDD，按下接近 0 V。结合配置位确认上拉，连续观察空闲 30 秒并重复按放，稳定时不得随机翻转。若空闲不稳，检查地线、触点和复用配置，可用示波器检查瞬态。单次读高不能证明未悬空。
5. 确认 RTC 秒位继续更新、OLED 正常刷新，复位后按原有 RTC 用例回归。记录板号、固件版本、各位读数和电压。下次 CubeMX 再生成后核对 RTC HAL 四文件、按键宏与上拉，再跑双配置构建和测试。

## Phase 4 CubeMX 隔离再生成

使用 CubeMX 6.16.1 和 STM32Cube FW_F1 V1.8.7，在两份独立副本分别执行 config load 指向各自的 Watch.ioc，再执行 project generate。两份均保留 DeletePrevious=false，不启用 RTC IP。

| ProjectManager.LibraryCopy | 实测结果 |
|---|---|
| 1，按需复制 | rtc、rtc_ex 两组 .c 和 .h 消失，Debug 配置报缺少 stm32f1xx_hal_rtc.c |
| 0，完整复制 | 四文件均在，生成的 GPIO 上拉和标签保留，Debug、Release 构建与静态分析均通过 |

再次生成时检查 main.c 没有第二套 RTC 初始化，确认 RTC 两个源文件各编译一次，HAL_RTC_MODULE_ENABLED 由根 CMake 补齐。完整复制会多生成未引用的库文件，按实际依赖选择提交范围。主工作区与修正后的再生成副本使用 ARM GCC 14.3.1，Debug Flash/RAM 为 59356/16832 B，Release 为 31140/16824 B。两套均分析 12/12 个源文件，保留 WatchApp.c 已知告警。未烧录隔离副本。

## WatchApp 迁移回归

- 启动时核对 defaultTask 直接调用 WatchApp_Init 并启动 KeyInput。首次 Step 返回 100 tick 外设上电等待，等待前不触发 OLED 或 RTC 初始化。
- 当前 1000 Hz 配置下，第二轮初始化 OLED、RTC，LSE 启动期间允许多轮 HAL_BUSY，就绪后尝试首帧。正常 Step 返回 100。D5 注入第二页数据超时，下一轮即使时间未变化也必须全刷。
- 模拟 RTC 读取失败，保持每轮返回 100，累计 4999 ms 不重试，达到 5000 ms 再初始化。连续初始化失败时不重复写已成功显示的错误画面。初始化失败的当轮不读时间。恢复时不重复初始化 OLED，首次有效快照全刷。实际 LSE 和备份域行为另按 R2、H1 验收。

## 第一批主机测试

先单独编译 WatchFace.c，用测试函数替换绘图、文字和刷屏依赖，记录调用参数与返回值。再单独编译 OLED.c，提供测试版 HAL 类型和 hi2c1，替换 HAL_I2C_Mem_Write。记录控制字、长度和数据副本，模拟成功或第 N 次失败。两组测试分开链接，避免同时定义真实函数和替身。

| 编号 | 输入与条件 | 通过判据 |
|---|---|---|
| D1 | previous 为 NULL | 清屏重绘，全刷一次，8 页各 128 字节 |
| D2 | 两份快照完全一致 | HAL_OK，无刷屏调用 |
| D3 | 12:34:09 → 12:34:10 | 秒区 (108,44,12,8)，两页共 24 字节，检查旧数字无残影 |
| D4 | 23:59:59 → 次日 00:00:00 | 全刷，日期、时分和指针同步改变 |
| D5 | 第二页写数据返回 HAL_TIMEOUT | 驱动返回超时。应用层不得提交快照，下一次成功恢复走全刷 |
| D6 | UpdateArea(-2,7,5,2) | 页 0 和 1 各写 3 字节。完全越界或宽高为零时无写入 |
| D7 | 清屏后仅在 (127,63) 画白点并刷新该点 | 页 7 数据为 0x80。相邻像素保持不变 |
| R1 | 2024-02-29、2025-02-29、2100-01-01 | 就绪时首个日期可写回读，后两个拒绝。优先隔离日期换算进行主机测试 |

### D3 的独立总线判据

字体宽 6、高 8。纵坐标 44 到 51 跨页 5 和 6。列起点 108 加偏移 2 得 110，即 0x6E。逻辑分析仪按 7 位地址 0x3C 过滤，逐页核对下表。

| 页 | 依次发送的命令，控制字 0x00 | 控制字 0x40 后的有效数据 |
|---|---|---|
| 5 | 0xB5、0x0E、0x16 | 12 B |
| 6 | 0xB6、0x0E、0x16 | 12 B |

24 B 只计算显存载荷。地址、控制字、游标和 ACK 不计入。页 5 的低四位与页 6 的高四位在秒区外，应保持原值。总线字节数正确仍需检查像素内容。

## 板级验收

| 编号 | 操作 | 观察点 |
|---|---|---|
| R2 | 在测试板模拟 LSE 不可用后恢复 | OLED 可用时显示 RTC/LSE ERROR，约 5 秒重试。恢复后全刷，非 LSE 已配置时钟源不得被自动清除 |
| H1 | 设置已知时间，正常复位并保持备份供电 | 时间继续前进，未回退到编译时间。记录复位前后读数 |
| H2 | 通过测试替身模拟首次 OLED 探测失败，再恢复 ACK | 首次及后续探测失败后间隔至少 1 秒，离线期间 RTC 仍采样，恢复后全刷 |
| H3（历史，v0.5.0 及以前） | USB 枚举后高速输出带序号日志并暂停主机读取 | 无半行拼接或缓冲覆盖，丢弃可统计，表盘继续走时。同时执行 USB Reset、拔插和重新枚举，观察 Log_GetDroppedCount 及是否出现异常 |
| H4 | 连续观察跨分钟显示并抓取 I2C | 每次变秒符合 D3，跨分钟符合 D1 的传输量。方向、边框、数字残影通过实屏确认 |

## 故障注入补充用例

- RTC 在正常采样后清掉模拟 LSERDY，预期立刻报错。另保持 LSERDY 但冻结计数 3000 ms，重同步后仍应报告停走，计数前进后恢复。启动等待跨 32 位 tick 回绕仍按超时退出。
- DR1 清零但保留 LSE 和有效计数，重新初始化不得回写时间。注入 2100 年起点的秒值，显示 SET RTC TIME 一次，等待超过 5 秒不得重新初始化。显式设为 2024-02-29 后应恢复全刷。
- OLED 首次失败发生在 tick 0xffffff00，经过 999 ms 不重试，1000 ms 允许重试。连续两帧写失败后应离线。RTC 错误画面第一次写入失败时必须再刷，成功后去重。
- 历史用例（v0.5.0 及以前）。CDC 空句柄和未配置状态分别提交一次，首条成功后连续模拟 1000 次 BUSY，核对在途数据不变。模拟一次提交失败再恢复，预期丢弃总数增加 1003。
- 在独立副本中关闭 HAL RTC 宏，将 rtc.c 加入生成驱动列表，核对 rtc.c 和 rtc_ex.c 各编译一次。在 main.c 中模拟 MX_RTC_Init 调用应触发配置失败。真实 CubeMX 再生成后还要复核 PC14/PC15、备份域和 H1。

## 外置 Flash Phase 1

宿主入口额外注册 FLASH-001～035。板级 HFLASH-01～10、诊断字段和逻辑分析仪判据见 [W25Q128](W25Q128.md)。

## 外置 Flash Phase 0.5 软件基线

- 以 8d362aa 和 Phase 5 改动恢复 PB10、PB0、PA7。用户已反馈此前按键功能可用。恢复后未重新烧录，H5 时序和运行时数据待测。
- MSVC 19.44 主工程及暂存快照 Debug / Release 均 66/66，ARM GCC 14.3.1 两套固件均链接成功，各自分析 13/13，无新增告警。[两次真实再生成](CUBEMX.md) 和 [资源表](MEMORY.md) 分别记录隔离结果。
- 配置脚本对原始回退副本报告库复制策略、按键配置和 RTC 缺失。另在独立编译数据库复制一次 rtc.c 编译项，脚本返回 1。正常 A/B 两种配置均通过。GitHub Actions 实际状态待推送后核对。

## CI 与人工验收

1. PR 上运行 Debug、Release 交叉编译，保存 ELF、size 输出及可用的 map 文件。用链接脚本限制容量，对比基线资源变化。
2. 工作流从 tests/host 独立配置，使用宿主 GCC 和 CTest 执行全部已注册用例。确保 Release 下断言不会被 NDEBUG 消除。故意改错一个期望值，确认流水线确实失败。
3. 有测试板后单独触发板测并串行独占设备。没有接板时标记未运行。记录板卡版本、供电、固件提交和抓包文件。

每次验证记录：提交及未提交差异、用例编号、输入、期望、实测、结论、证据路径。没有采到数据时标记未验证。

## Gallery 本地回归与人工验收

- IMAGE-001～015 使用 SPI NOR 模拟器，低电平片选内执行命令，按 1→0 编程，显式擦除一个扇区。覆盖跨页、WEL、BUSY 超时及 tick 回绕、写分区、ID、固定小端头及 CRC、未提交与断电中断、未知数据保留、以及位图的空槽和前后导航。
- PAGE-001～004 覆盖四层栈、根页返回、事件只分派一次、Update/Render 与页面进出。
- INPUT-021～025 复用实际页面和资源代码，检查按键切页、回表盘全刷、前后浏览、CRC 拒绝显示、Flash 离线、空分区及旧页按键隔离。其余 101 项保留。
- 板测流程。先用默认固件抓 SPI，确认正常启动和浏览只读，空分区及拔掉 Flash 且重新上电时有对应提示，RTC、按键和 OLED 保持工作。在表盘进入菜单、再进入 Gallery，长按 OK 逐级返回，观察 Home 首帧全刷与后续仅秒局刷。
- 再按 [演示写入步骤](UI_FRAMEWORK.md) 用独立固件、空白槽 0 和调试器触发保存，核对 JEDEC、编程和最后提交顺序。断电重启后无需再次下发请求，确认原图可读。再尝试同一槽时应显示 IMAGE_OCCUPIED，逻辑分析仪上只出现读取指令。记录队列峰值、丢弃、最大耗时、栈和堆低水位。

本地 MSVC 19.44 的 Debug、Release 均 125/125。ARM GCC 14.3.1 干净构建的 Debug 为 Flash/SRAM 43072/18488 B，Release 为 36880/18480 B，独立 GalleryDemo 为 45360/18528 B。三套配置检查和静态分析各通过 19/19。DebugFull 的配置检查和静态分析通过，链接请求 69060 B Flash，超出 3524 B，报告见 build/DebugFull/gallery-build.log。

**Gallery 硬件功能验收通过。** 开发者确认本轮测试全部通过，覆盖启动、显式安装演示图片、断电重启后的图片持久化、重复安装保护和按键逐级返回。验收反馈未附 SPI 抓包或队列、栈及堆的测量数值。

## UI Phase 1 本地回归

- UI-001～011 检查 PRESS、短按、长按、组合位、连发、非法输入、SYNC、tick 回绕、按住隔离和真实 Button 时间序列。UI-012～020 检查循环、停止、空表、单项、四行可见性、恢复、禁用项、无效参数及 10000 次移动。UI-021～022 检查单次派发导航限制和页面表索引。原 PAGE-001～004 保留。
- INPUT-026 用 WatchPages 注入同 tick 确认与方向键按下，再在新页释放方向键。下一次确认应进入 Gallery。此为合成输入顺序，未作为实板复现。原 INPUT-021～025 继续验证表盘恢复和 Gallery。
- Red 首轮空实现失败 21/22，补充 UI-009 释放后重新按下的正向断言后失败 22/22。Green 两套均 147/147。新增 INPUT-026 在旧入口失败于 WatchPages_HasWork()，复用 UIEventGate 后 Debug 148/148。Refactor 提取窗口调整和导航消费逻辑后，MSVC Debug、Release 各 148/148。日志在 build/ui-host-Debug 和 build/ui-host-Release，未纳入版本管理。
- ARM GCC 14.3.1 同工具链干净构建。Debug Flash 43072 → 43168 B，SRAM 18488 B。Release Flash 36880 → 36956 B，SRAM 18480 B。DebugFull 请求 69280 B，超限 3744 B，见 build/DebugFull/ui-build.log。三套配置检查通过，静态分析各 21/21。当前仅链接事件屏障和已使用的页面管理逻辑。未调用的映射、菜单模型和 ID 查表入口由链接器裁剪。
- 待实板复查现有文字菜单短按、Gallery 翻页、长按逐级返回、Home 首帧全刷及 RTC 秒位更新。新菜单尚未接入显示。

## UI Phase 2A 像素测试与预览

- RENDER-001～013 覆盖像素四角、裁剪、极值、实心及描边圆角、黑白及双重取反、跨页位图、黑字反色、指示器、列表行、重复渲染、显存哨兵与 Gallery 原生页。OLED-001～002 使用实际 OLED.c 及 WatchFace.c，模拟 I2C 并核对全帧、秒位局刷、图库页数据与超时。
- Red 空实现获得 13/13 像素断言失败。Green 两套各 161/161。随后新增传输回归，补测由六项缩到三项时最右选中条的残留像素，先复现失败再修正清除范围。最终 Host Debug、Release 各 163/163。证据位于 `build/ui2a-host-Debug` 和 `build/ui2a-host-Release` 的 JUnit 与日志。

在完成宿主 Debug 构建后，从仓库根目录运行以下命令。

```powershell
python tools/export_oled_preview.py build/ui2a-host-Debug/render_preview.exe build/ui2a-preview
```

Linux 宿主使用不带 `.exe` 的可执行文件。脚本读取 C 渲染器导出的 1024 B 原始页，输出 128×64 原图、768×384 最近邻放大图和合图。默认路径放在已忽略的 build 下。

视觉验收后选择要固定的场景和状态，评审对应 1024 B 原始帧及其可读 PNG。为批准的帧记录场景、规格版本和校验值，后续 CTest 逐字节比较，失败时导出差异图并报告坐标。编译优化不应改变帧内容。现阶段输出为评审样张，Golden 基线等待人工确认。板级 OLED 视觉、I2C 时序及任务栈水位待测。

## UI Phase 2B 视觉回归

Phase 2A 封存前两套 Host 各 163/163，固件 Debug / Release、CubeMX 核对和 23/23 静态分析通过。封存提交为 `b9ff648`。

UI2B-001～007 覆盖六个合法 ID 的两种尺寸与墨色、非法 ID 和尺寸、跨页和边缘裁剪、装饰、前后显存哨兵、六种选中状态及循环邻项、文字居中和指示器、重绘一致性。Settings → Games 会对照从空白显存开始生成的 Games 帧。测试还核对预期名称、固定坐标、极性和游标状态。

Red 为 6 项行为测试失败，1 项非法输入测试通过。Green Debug 170/170。整理预览导出后两套 Host 各 170/170。报告位于 `build/ui2b-host-Debug/refactor.xml` 与 `build/ui2b-host-Release/refactor.xml`。默认固件 Debug / Release 通过，三套 CubeMX 核对及静态分析各 25/25。DebugFull 仍超限 3744 B。

```powershell
python tools/export_oled_preview.py build/ui2b-host-Debug/render_preview.exe build/ui2b-preview --ui2b
```

生成五张图标和装饰样张及十八张菜单，每张都有 128×64 原图和 768×384 整数倍放大图。另有三列六行总览、图标总览、Gallery 和 Games 大图，以及 `preview-index.md`。宿主 Debug / Release 的 23 份显存逐字节一致。实板验收与 Golden 基线仍为 PENDING。

## UI Phase 2C · 菜单导航与 Golden

- INPUT-021～026 保留旧 Gallery 回归。入口步骤改为进入菜单后先选 Gallery，图片字节、校验失败、离线和恢复全刷继续断言。INPUT-026 额外检查同 tick 的旧键释放无法穿透到占位页或返回后的菜单。
- INPUT-027～029 验证 Watch 冷启动默认、方向键短按、首尾循环、302 次连发、占位页进退、Gallery 位置记忆、静止不刷、RTC 更新隔离、回表盘时间，以及 OLED 超时后重新初始化并重画。导航 Red 定向执行 4 项均失败，Green Debug 173/173。最终 Host Debug、Release 各 179/179。
- 六个 `GOLDEN-menu-b-*` 用例运行项目 C 渲染器，将当前 1024 B 页显存与 `tests/host/golden/pixelsoft-v1/*.sh1106` 比较。失败输出首个坐标、差异像素数及 actual、expected、diff 三张 PNG。测试只写构建目录中的 golden-results。六份基准为已确认的 Phase 2B 画面，与封存版输出逐字节核对。
- 更新基准时需单独导出 B 方案，用 PNG 完成人工复审，再显式将对应 `menu-b-*.bin` 复制到同名 `.sh1106` 并审查文件差异。普通 CTest 不提供更新选项。验证时临时在实际 C 渲染路径点亮 (0,0)，Watch 用例报 1 个差异像素。恢复后通过。
- 运行时诊断通过 `WATCH_UI_TIMING` 控制，默认打开，可用 `-D WATCH_UI_TIMING=OFF` 重配置。Phase 4.0 扩展了 `watch_ui_timing`，各统计项及实板采样步骤见[性能评估](#phase-40--oled-性能评估)。
- `key_diag.app_stack_min_words` 与 `key_diag.key_stack_min_words` 乘 `sizeof(StackType_t)`（目标为 4 B）得到剩余字节。堆字段本身为字节。queue_high_watermark 由入队端记录，在当前唯一生产者优先级高于消费者的配置下，普通事件用入队前深度加一，SYNC 读入队后深度。记录的是应用侧峰值，不是独立内核水位。critical_dropped 与 repeat_dropped 分别统计不可入队的关键事件及被限流或丢弃的重复事件。Idle 与 Timer 的栈水位未集中采样。

### HUI 硬件验收

开发者已确认 Phase 2C 实板功能验收完成。照片可核对 Layout B 的 System 选中画面。本轮确认覆盖直接提出的首尾循环、Gallery 返回记忆、长按逐级返回和回表盘继续走时。下表保留完整复测步骤，涉及故障注入、总线、栈、堆和实际延迟的定量数据仍待测。

| 编号 | 操作 | 预期 | 状态 |
|---|---|---|---|
| HUI-01 | 断电后上电并观察启动 | 正常显示表盘，首次进菜单选 Watch | PENDING |
| HUI-02 | 观察表盘跨秒及跨分钟 | RTC 连续走时，秒位局刷，分钟变化时全刷 | PENDING |
| HUI-03 | 从表盘短按 OK | 进入一级菜单，单次动作只切一层 | 开发者确认 |
| HUI-04 | 浏览六项 | 顺序和图标与 B 版样张一致 | PENDING |
| HUI-05 | 查看选中卡片与背景 | 白卡黑图标、两星一点和胶囊边缘清楚 | 照片确认 |
| HUI-06 | 分别短按及按住 UP、DOWN | 短按一次移动，长按按 REPEAT 连续切换 | PENDING |
| HUI-07 | Watch 向前及 System 向后 | 首尾循环 | 开发者确认 |
| HUI-08 | 快速交替按键并从 Settings 移至 Games | 无越界、残影或意外进页 | PENDING |
| HUI-09 | 在子页长按 OK，松开后再长按 | 各退一级，无额外确认 | 开发者确认 |
| HUI-10 | 进入 Gallery 浏览已有图，短按翻页 | 原图正常，坏图或无图时能返回 | PENDING |
| HUI-11 | 从 Gallery 回菜单、回表盘，再重开菜单 | 两次恢复 Gallery 选中位置 | 开发者确认 |
| HUI-12 | 打开 Watch、Games、Tools、Settings、System | 前三项为占位页，后两项打开各自列表，均可返回 | PENDING |
| HUI-13 | 先设 Never，再在一级菜单静置 30 秒并观察 I2C | 画面稳定，RTC 无覆盖，无周期全刷 | PENDING |
| HUI-14 | 停留菜单数分钟后返回 | 表盘显示当前 RTC 时间并恢复局刷 | 开发者确认走时，局刷抓包待测 |
| HUI-15 | 用安全的 I2C 故障注入阻止一次或连续两次写屏，再恢复 | 下轮重试，必要时重新初始化并全刷 | PENDING |
| HUI-16 | 压力浏览和翻图后暂停读取两任务栈水位 | 记录剩余字节，检查无栈溢出 | PENDING |
| HUI-17 | 冷启动、导航、异常恢复后读取当前堆和最低堆 | 记录真实字节和用例 | PENDING |
| HUI-18 | 读 watch_ui_timing 并用逻辑分析仪观察 OLED | 记录菜单绘制、刷新毫秒数及真实总线耗时 | PENDING |
| HUI-19 | 同时观察按钮电平、扫描与 OLED 刷新，记录队列 | 报告按键到显示延迟、队列峰值及丢弃计数 | PENDING |

### UI Phase 3A 亮度编辑

用户已确认 Brightness 实板验收通过。未提供亮度、功耗、响应时间或栈水位测量值。封存回归中 Host Debug / Release 各 190/190（含六张 Golden），标准 Debug / Release 固件和配置检查通过，静态分析各 27/27。

Phase 3A-2 的 B 风格已接入。标准 `build/Debug/Watch.elf` 使用 Flash 48884 B、SRAM 18544 B，相比 3A-1 增加 544 B Flash，SRAM 无变化。Host Debug 190/190，既有六张 Golden 通过。RENDER-014～016 覆盖零进度、满进度、正进度最少一像素、降低后清除、裁剪、显存哨兵及太阳切档。RENDER-014 在进度条原型上复现了极小正进度不可见的问题。

从工程根目录运行 `python -B tools/export_oled_preview.py build/ui3a-host-Debug/render_preview.exe build/ui3a2-preview --brightness`。原始画面由固件共用的 UIBrightness_Draw 生成。样张为 5%、25%、50%、75%、100%，包含 128×64 PNG、6 倍最近邻放大图及总览。实板功能确认见本节首段。

最新 3A-1 复验使用增量构建。Host Debug 187/187，包含六张既有 Golden 和亮度专项用例。新增断言验证 Settings 的百分比省略前导零，以及连续刷屏失败触发 OLED 重初始化后恢复已确认的 55%。ValueEditor 的取消会将工作值复原，非法重入会结束当前编辑。Firmware Debug 通过，使用 Flash 48340 B、SRAM 18544 B。本轮未重跑 Release 或实板测试。

Phase 3A-1 业务回归已完成。MSVC Host Debug 和 Release 各 187/187，包含六张既有 Golden。INPUT-032～036 覆盖预览、确认、取消、上下限、连发合并、Settings 数值、设置失败后禁止确认、重新初始化重试及故障期间取消。目标 Debug / Release 构建通过，配置检查通过。物理亮度和任务栈尚未测量。

Phase 3A 仅在 RAM 中保存，Phase 3D 已接入持久化。OLED 初始化对比度为 128，默认 50% 映射到 128。控制刻度使用整数公式 `(percent * 255 + 50) / 100`，5% 为 13，100% 为 255。设置失败后 OLED 离线，按现有 1 秒恢复间隔重新初始化并应用当前目标。取消会恢复进入前确认值。只有对比度命令成功后才允许确认。

ValueEditor 覆盖非法策略、负步长、越界初始值、非整除步长、100 次重复进入、INT32_MIN 到 INT32_MAX 之间的大步长、确认和取消。INPUT-032 在旧占位页上失败，接入后通过。

### Settings 二级导航验收

HUI-20、21 的原确认针对当时以 System Info 为末项的列表。Phase 4.9 按以下步骤复测。

| 编号 | 操作 | 预期 | 状态 |
|---|---|---|---|
| HUI-20 | 从一级菜单进入 Settings，从首项走到末项并继续按 | 首选 Brightness，选中 About 时滚动一行，Reset Settings 为末项，到端停止 | PENDING |
| HUI-21 | 打开 About 和一个详情页，长按逐级返回，再重进 | Settings 与 About 分别恢复原高亮和窗口，一级菜单保持 Settings | PENDING |
| HUI-22 | 在首尾重复按键，在列表静置后快速切换 | 到端和静置不会重复刷新，快速切换时无旧焦点或残影 | PENDING |

INPUT-030～031 在旧逻辑运行时均失败，接入二级菜单后通过。覆盖四行窗口、连发滚动、首尾停止、到端不刷屏、详情返回与重进记忆。六张一级菜单 Golden 保留。

## Phase 3B 自动熄屏与按键唤醒

Phase 3A 已封存为 `d8573a0`。本轮 Host Debug 196/196，包含六张既有 Golden，标准 Firmware Debug 增量构建通过。相对 Phase 3A，Flash 50008 B（增加 1124 B），静态 SRAM 18576 B（增加 32 B）。用户确认本阶段实板功能验收通过。实板功耗、显示恢复时序及栈水位保留 PENDING。用户未单独报告 OLED 总线故障注入，HUI-28 保留 PENDING。封存复核 Host Debug / Release 各 196/196（含六张 Golden），Firmware Debug / Release 通过，静态分析各 29/29。

纯 C 的 ScreenIdle 覆盖 5 秒边界、按键活动重置、Never、持续按住、回绕和直至全键释放的事件隔离。INPUT-037～041 验证默认超时、熄屏后暂停刷新、关屏失败限频重试、开屏失败重初始化、Never、取消和亮度编辑状态恢复。INPUT-022 同时验证唤醒后 Gallery 保持图片，首个按键不会翻图。Host 输出模拟数据，与实板测量分开记录。

实板使用 `build/Debug/Watch.elf`。以下用例按状态列区分已确认和待验证项。

| 编号 | 操作 | 预期 | 状态 |
|---|---|---|---|
| HUI-23 | 进入 Screen Off，先改为 5s 后长按取消，再次修改并短按 OK | 取消保持默认 30s，确认后列表显示 5s，返回保留选中项 | 用户确认功能通过 |
| HUI-24 | 设为 5s 后静置，再选择 Never 静置超过 120 秒 | 5s 时熄屏，Never 持续显示 | 用户确认功能通过 |
| HUI-25 | 临近超时持续按住任一键，释放后静置 | 按住期间保持点亮，释放后重新计时 | 用户确认功能通过 |
| HUI-26 | 熄屏后长按 OK，再按住方向键，逐个释放 | 仅点亮屏幕，整组按键不触发返回或调整。全部释放后下一次按键正常 | 用户确认功能通过 |
| HUI-27 | 分别在表盘、Brightness 编辑和 Gallery 熄屏后唤醒 | 表盘显示当前时间，编辑值和亮度保留，Gallery 保持原图 | 用户确认功能通过 |
| HUI-28 | 在受控条件下注入 OLED 开关命令失败并恢复总线 | 关屏失败只重试关闭命令，开屏失败恢复后重画。确认无误操作 | PENDING |

预览导出命令为 `python -B tools/export_oled_preview.py build/ui3a-host-Debug/render_preview.exe build/ui3b-preview --screen-off`。输出包括原始显存、原图、6 倍单图及总览，四档为 5s、30s、120s、Never。

## Phase 3C 日期时间编辑

基线为 `3cf3340`。用户确认 Phase 3C 日期时间编辑实板功能验收通过。未单独提供逐项实板记录及故障注入结果。封存复核中 Host Debug / Release 各 203/203，含六张既有 Golden。WatchCalendar 检查日期边界和 36,525 天的换算往返。WatchRtcCounter 在寄存器替身上运行生产 RTC 驱动，覆盖跨午夜、无效计数、写入前后超时、读回不一致和有效标记写入。INPUT-042～046 覆盖草稿隔离、确认、取消、故障及显式重试、熄屏后保留编辑、Settings 恢复和无效日期主动校时。

标准 Firmware Debug / Release 构建通过，静态分析各 32/32。链接器报告 Debug Flash 51548 B、Release Flash 44664 B，静态 SRAM 均为 18584 B。相对 Phase 3B，Debug Flash 增加 1540 B，静态 SRAM 增加 8 B。RTC 写入完成时序、功耗和任务栈水位保留 PENDING。

预览执行 `python -B tools/export_oled_preview.py build/ui3a-host-Debug/render_preview.exe build/ui3c-preview --date-time`。七个字段状态使用同一固件渲染器，输出 128×64 PNG、各自的 6 倍图和总览。

实板使用 `build/Debug/Watch.elf`，验收后把 RTC 校回实际时间。

| 编号 | 操作 | 预期 | 状态 |
|---|---|---|---|
| HUI-29 | 打开 Settings → Date & Time，依次编辑并确认，返回表盘 | 日期和时间均生效，列表保留 Date & Time 选中位置 | PENDING |
| HUI-30 | 设为 2028-02-29 23:59:55，回表盘等待跨日，再复位 | 日期进到 2028-03-01，若备份域保持供电则复位后继续走时 | PENDING |
| HUI-31 | 编辑 2028-02-29，将年改为 2029，再在任意字段长按退出 | 草稿修正为 2029-02-28，退出后表盘按原设定继续走时 | PENDING |
| HUI-32 | 在编辑分或秒时等待熄屏，长按 OK 唤醒后释放 | 草稿和高亮保留，唤醒动作不触发保存、切字段或取消 | PENDING |
| HUI-33 | 在受控条件下注入 RTC 读写失败并恢复时钟可用性 | 读取失败提供重试；写入结果未确认时保留草稿，不自动重写或跳出，用户可重试或退出重读 | PENDING |

## Phase 3D 设置持久化

基线为 `a2a68cc`。用户确认 Phase 3D 设置持久化实板功能验收通过。未提供的逐项故障注入、实测耗时与栈水位保留 PENDING。Host Debug / Release 各 224/224（含六张既有 Golden），Firmware Debug / Release 构建、配置检查和各 34/34 静态分析通过。SETTINGS-001～018 验证 A/B 选择、格式和 CRC、序号回绕、部分擦除和部分编程、完整标记后断电、读回错误、超时、离线、无变化去重和图片分区隔离。INPUT-047～049 验证预览、取消、无变化确认、离线状态、写入中再次确认、失败后处理下一份配置、重启恢复及恢复后的自动熄屏。

| 固件 | Flash | SRAM | Flash 增量 | SRAM 增量 |
|---|---:|---:|---:|---:|
| Debug | 53784 B | 18608 B | 2236 B | 24 B |
| Release | 46532 B | 18600 B | 1868 B | 16 B |

NOR Mock 在 400 ms 擦除、3 ms 页编程、10 ms 轮询下，从调用保存到最终校验通过的模拟耗时为 460 ms。固件的 BUSY 等待上限分别为 500 ms、20 ms。在调度及时且忽略 SPI/OLED 传输时间时，单次保存的保守模型约 0.6 秒，另有进入首轮服务的等待。实际 SPI 耗时、整笔保存及栈水位均保留 PENDING。

实板使用标准 `build/Debug/Watch.elf`。先核对模块上的 A/B 扇区没有板外工具安装的其他数据。

| 编号 | 操作 | 预期 | 状态 |
|---|---|---|---|
| HSET-01 | 冷启动并抓取 SPI，不进入设置 | 无页编程或扇区擦除。已有配置恢复，空白分区使用 50% 和 30 秒 | PENDING |
| HSET-02 | 分别确认亮度 55% 和 5 秒熄屏，等待 SAVING 消失后断电重启 | OLED 应用 55%，约 5 秒熄屏。Gallery 可继续浏览原图片，RTC 依照自身备份域走时 | PENDING |
| HSET-03 | 调亮度后取消，再以原值重复确认 | 总线无设置编程或擦除 | PENDING |
| HSET-04 | 先成功保存一组配置，再分别在下一次擦除、正文编程、提交标记编程期间断电 | 重启只加载已提交且通过校验的记录。标记完整时允许恢复新配置。核对擦除地址只出现于两个设置扇区 | PENDING |
| HSET-05 | 断电移除 Flash 再启动，修改亮度或超时 | Settings 显示 RAM ONLY，修改在本次运行生效，RTC 和按键正常 | PENDING |
| HSET-06 | 用逻辑分析仪记录设置扇区擦除指令到标记读回结束，同时连续操作按键 | 实测保存耗时，检查 UI 可操作以及关键事件丢弃与任务栈水位 | PENDING |

## Phase 3E-1 System 信息页

基线 `c268801`。Host Debug 225/225（含六张既有 Golden），Firmware Debug 增量构建及配置检查通过。Debug Flash 55708 B、SRAM 18624 B，分别增加 1924 B、16 B。ELF 的绝对统计符号与链接器报告一致。

从一级菜单 System 或 Settings → System Info 进入同一个列表。Memory 用 OK 循环查看链接占用、堆和栈，数据为页面绘制时的快照。Flash 以加载镜像末址计入初始化数据。SRAM 含链接堆栈预留以及整个 FreeRTOS 堆数组，Heap 和任务栈水位只单列显示。诊断首采样前显示 N/A。Storage 的 Gallery 数字取最近一次完整 Gallery 扫描所发现的有效资源头。首次完整扫描前显示 N/A，数字不代表逐张图片 CRC 验证结果。

Version 的版本号取最近可达的正式 tag，Git 不可用时回退到 v0.4.0，提交和工作区显示 N/A。构建时核对 Git 和构建类型，仅当生成内容变化时更新头文件。预览用 `python -B tools/export_oled_preview.py build/ui3a-host-Debug/render_preview.exe build/ui3e-preview --system` 导出，数值为演示样本。

| 编号 | 实板操作 | 预期 |
|---|---|---|
| HSYS-01 | 由 System 和 Settings → System Info 分别进入详情，再逐级长按返回 | 同一套列表与详情，两条路径分别返回原页面，选中位置保持 |
| HSYS-02 | 核对 Device Info 和 Memory 三页 | CPU 频率与运行时 HCLK 一致，Flash/SRAM 与同一次构建的 MAP 一致，水位字节与 key_diag 核对 |
| HSYS-03 | 完成一次 Gallery 扫描，再进入 Storage；检查 Version | Gallery 数字取扫描缓存，SPI 无因 System 页面产生的访问。Version 与本次构建匹配 |

用户确认 Phase 3E-1 系统信息页面实板功能验收通过。未提供的具体水位、时序和逐项测量值保留 PENDING。

## Phase 3E-2 Reset Settings

基线 `a6e753f`。Host Debug 231/231，INPUT-051～056 覆盖两种取消、熄屏唤醒、保存互斥、失败重试、提交标记中断、重读默认记录、重复恢复去重和图片分区边界及 RTC 写入保护。Debug Flash 56844 B、SRAM 18632 B。预览命令为 `python tools/export_oled_preview.py build/ui3a-host-Debug/render_preview.exe build/ui3e2-preview --reset`。

实板复测步骤。先保存 65% 和 5 秒，打开 Settings 末项确认默认 Cancel，选中 Reset 后等待熄屏，用 OK 唤醒应保留原选择。长按取消，检查两个设置仍有效。再次进入并确认 Reset，观察 Resetting、Reset Done 和自动返回。复位检查 50% 和 30 秒，核对图片及 RTC。重复恢复时已提交的默认记录应复用。断电移除 Flash 后启动，恢复应提示 Reset Failed，短按重试或长按返回。

用户在 v0.5.0 发布前确认实板恢复默认配置通过。上文保留复测步骤，未单独报告的逐项结果仍待记录。

恢复只提交设置快照。首次没有有效记录时显式恢复会创建默认记录。若标记完整但最终读回通信失败，本次保留运行配置并提示失败，重试或重启时以重新校验后的最新记录为准。

## Phase 4.0 · OLED 性能评估

Phase 4.0 基线的 I2C1 配置为 100 kHz。Phase 4.0A 的现行配置和预算见下节。SH1106 使用 8 × 128 B 单显存，每字节对应同列的 8 个垂直像素。局刷先裁剪，再按 8 行页扩展。每页使用 4 次阻塞 HAL 写入，三个游标命令各占 3 个线上字节，数据事务占宽度加 2 字节。单次 HAL 调用传入 100 ms 超时，进入事务前有 HAL 的 25 ms BUSY 检查。首个失败即返回，应用保持原有重绘和重试策略。超时按调用计算。

| 区域 | 页数 | 线上字节 | 100 kHz 理论下限 |
|---|---:|---:|---:|
| 全屏 128 × 64 | 8 | 1112 | 100.08 ms |
| 表盘秒位 12 × 8，y=44 | 2 | 46 | 4.14 ms |
| 36 px 卡片，y=3 | 5 | 235 | 21.15 ms |
| 82 px 移动包络（44 px 位移 + 38 px 卡片），6 页 | 6 | 558 | 50.22 ms |
| 全宽动效带，6 页 | 6 | 834 | 75.06 ms |
| 15 px 胶囊，跨 2 页 | 2 | 52 | 4.68 ms |

公式为页数 ×（宽度 + 11）× 9 ÷ 100 kHz，含 ACK 位。START/STOP、HAL 开销、调度及拉时钟会继续增加耗时。25 FPS 的 40 ms 预算最多容纳 444 个线上字节，绘制和输入处理还需预留时间。现有全刷路径理论上低于 10 FPS。下一阶段可先以 **12–15 FPS** 为局刷目标，根据实板数据和实际页跨度降档。卡片、图标、页码与旧画面交集需合并计入帧预算。

PixelSoft Motion V1 建议用整数定点时间插值，在 200–240 ms 内估算 44 px 位移、最大 2 px 回弹、32–38 px 卡片和 9–15 px 胶囊。保留现有 App 任务和按键 FIFO。用绝对帧截止时间缩短原有 10 或 100 tick 等待，输入先消费，帧过期直接按当前时间渲染。反向或连续输入从当前插值姿态重定目标。按页合并旧、新姿态的脏区，在现有显存重画并写入。写入失败使区域状态失效，恢复时全刷。退出、熄屏时结束动画，终帧调用现有静态渲染并对照 Golden，完成后停止调度帧。HAL 阻塞传输期间按键扫描可继续入队，App 要等写入返回才消费。

实板测量 **PENDING**。在调试器中暂停后读取 `watch_ui_timing`。`uses_cycles` 为真表示 DWT，`ticks_per_second` 为换算频率，否则读数为 HAL 毫秒。每组读 `count`、`last_ticks`、`min_ticks`、`max_ticks`、`total_ticks` 和 `failures`。均值在调试器外用 `total_ticks / count` 算出，再乘 1000 除以频率转毫秒。零样本时不计算平均值。成功样本单独统计，失败或中止递增失败计数。

1. 连续改变一级菜单焦点，采样 `menu_draw` 与 `full_flush`。前者只包围绘制调用，后者包围游标和数据传输。全刷样本也包括初始化和表盘全刷。
2. 单独观测表盘相邻秒变化，采样 `partial_flush`。确认 2 页各 12 B 的有效像素数据。
3. 在表盘与菜单间反复进出，观察 `page_switch`。范围从 App 分发导致切页的按键到目标页首帧写入返回，包括中间调度与绘制。首帧失败、切页被替代或熄屏时丢弃该耗时。避免在两个采样点之间打断点。DWT 读数可能包括中断和抢占，睡眠时的计数取决于核心时钟状态。

### Phase 4.0A · I2C Fast Mode

APB1 仍为 36 MHz。I2C1 使用 400 kHz 和 Duty Cycle 2，HAL 计算 CCR=30（含快速模式位为 0x801E）、TRISE=11。PB6/PB7 保持复用开漏。工程中只发现 SH1106 驱动使用 I2C1。

CubeMX 6.16.1 在隔离副本再生成成功，保留三个 I2C1 参数。隔离副本和工作区的 Debug/Release 均通过编译数据库配置检查及链接。工作区 Host Debug/Release 各 231/231，静态分析各 37/37。相对 Phase 4.0 本地构建，Debug/Release 的 Flash 与 SRAM 增量均为 0 B。

| 区域 | 线上字节 | 400 kHz 理论下限 |
|---|---:|---:|
| 全屏，8 页 | 1112 | 25.02 ms |
| 表盘秒位，12 px × 2 页 | 46 | 1.04 ms |
| 36 px 卡片，5 页 | 235 | 5.29 ms |
| 82 px 移动包络，6 页 | 558 | 12.56 ms |
| 全宽动效带，6 页 | 834 | 18.77 ms |
| 15 px 分页胶囊，2 页 | 52 | 1.17 ms |

动效带与分页胶囊按不重叠区域相加，82 px 情形为 610 B / 13.73 ms，全宽情形为 886 B / 19.94 ms。下表按每线上字节 9 个时钟（含 ACK）向下取整，实际还需留出 START/STOP、HAL、绘制与按键处理时间。

| FPS | 帧预算 | 理论最多线上字节 |
|---:|---:|---:|
| 25 | 40.00 ms | 1777 |
| 30 | 33.33 ms | 1481 |
| 40 | 25.00 ms | 1111 |
| 50 | 20.00 ms | 888 |
| 60 | 16.67 ms | 740 |

用户实板目测确认 400 kHz 基本稳定。精确时序与长时间稳定性 **PENDING**，使用标准 Debug 固件并复用 `watch_ui_timing`。

1. 逻辑分析仪共地，接 PB6/PB7，按 7 位地址解码。反复切换菜单捕获全刷，再在表盘捕获秒位局刷。在事务内部量 SCL 周期（目标约 2.5 µs），确认 0x3C 写入和后续字节均 ACK。全刷应看到 8 页共 32 笔写入，秒位局刷应为 2 页共 8 笔。记录首个 START 至末尾 STOP 的耗时。
2. 在 OLED 模组端用示波器测 SDA 和 SCL，从实际总线高电平的 30% 量到 70%，两线均应不超过 300 ns。同步核对 SCL 高电平至少 0.6 µs、低电平至少 1.3 µs。若超限，在保持供电和引脚配置的前提下检查外部上拉及线缆电容。
3. 连续切页、移动菜单焦点和运行表盘，记录持续时间、掉帧或花屏、NACK、`full_flush` / `partial_flush` 成功及失败计数，并观察按键能否正常处理。使用测试夹具可逆地断开 OLED 接入以触发 NACK，然后恢复。检查失败返回、重试后完整重绘以及按键恢复。涉及模组供电或接线变更时使用受控夹具。

## Phase 4.1 · Motion 核心

`Components/Motion` 使用调用方的 `uint32_t` 毫秒时间与 `int32_t` 坐标。调用按时间先后顺序进行，可跨时间戳回绕，单段时间跨度需小于一个完整计数周期。进度以 Q16.16 计算，坐标运算使用 64 位中间值。重定向在新段开始前采样旧段，保留缓动和回弹限制。Stop 冻结在该时间的采样位置，Finish 立即取目标。回弹限值与坐标同单位。若标准 Back 超出限值，曲线在限值处截顶。

MOTION-001～009 覆盖线性、两种三次缓动、双向回弹及限幅、回绕与超期采样、零距离和零时长、连续重定向和反转、停止与立即完成、全范围坐标和时间。占位实现上九例均失败，实现后两套 Host 各 240/240。固件 Debug/Release 构建通过。标准固件未接入 Motion，链接器裁剪其代码。Release 探针使用链接参数 `-Wl,-u,<symbol>` 保留全部七个公开接口，相对标准 Release 增加 580 B Flash 和 0 B 静态 SRAM。对象由调用者持有，Cortex-M3 构建中每个 28 B。

用 Pillow 和宿主测试程序生成视觉预览。C 程序每毫秒输出 44 px、220 ms 和最大 2 px 回弹的轨迹。Python 只绘图及选取 30/40 FPS 对应的采样时刻。GIF 播放延迟以 10 ms 为单位量化，CSV 保留采样毫秒和千分之一像素值。

~~~powershell
python tools/preview_motion.py build/3g-check/host-Debug/test_motion.exe build/phase41-preview
~~~

下一阶段先用 30 FPS 和约 220 ms 的局刷方案。选中项立即更新，视觉位置由 Motion 推进。用现有 App 的绝对帧截止时间和按键等候机制驱动采样，复用单显存重绘新旧姿态覆盖的页和列。输入反转时从当前位置开始新段，超期直接采样当前时刻。退出或熄屏停止，终帧调用既有静态渲染并对照原 Golden。实板帧率与时序依旧待测。

## Phase 4.2 · 一级菜单动画

一级菜单逻辑选中项由 MenuModel 即时更新，OK 短按进入该项，长按退出。视觉按 30 FPS 的绝对帧截止时间采样，一段 220 ms。相邻图标间距 44 px，使用现有 16 px 和 24 px 位图。柔和 Back 系数约 1.1，44 px 的峰值接近 2 px，仍保留 2 px 安全限幅。通用 Back 保留原系数。卡片按 36→32→38→36 px，胶囊按 9→15→9 px，名称在 110 ms 切换，星光位置固定。连续输入和反向输入从当前插值姿态继续，首尾环绕按相邻一步处理。

仅使用原有显存。已同步菜单帧按页合并新旧变化，同一页每帧最多发送一次。图标带的第 0 页仅发送卡片列，第 1～4 页覆盖滚入滚出的左右边缘。名称或胶囊变化才发送对应的第 5～6 页或第 7 页。完全相同的可见姿态不发送。最多 812 个线上字节，400 kHz 时理论 18.27 ms。进入新页面、唤醒或写失败后全刷恢复。动画终帧走现有静态渲染，六项终帧分别与原 Golden 对比。

Host GIF 使用同一 C 动画和菜单渲染路径，包含 Watch→Gallery→Games、反向、首尾环绕及快速连续切换。GIF 播放间隔有 10 ms 格式精度限制。

Host Debug/Release 各 250/250，包括原有六项 Golden 和新增六项动画终帧 Golden。Release 相对 Phase 4.1 标准固件增加 2208 B Flash 和 88 B 静态 SRAM（最终 52088 / 16536 B）。Debug 最终 59656 B Flash、16544 B SRAM。

~~~powershell
python -B tools/preview_menu_motion.py build/3g-check/host-Debug/render_preview.exe build/phase42-preview
~~~

用户确认一级菜单滑动实板验收通过。精确帧率、绘制与传输耗时及长时统计仍为 **PENDING**。在一级菜单顺序点按、长按连发、途中反向，确认结束选中项、中途 OK 进入、退出和熄屏唤醒。检查滚动两端、卡片周围和名称区域无残影，静置后无周期传输。关注 `watch_ui_timing.menu_draw`、`menu_transfer`、`menu_missed_frames`、`full_flush` 和 `partial_flush`。传输样本含该帧全部局刷事务，时序换算沿用 `ticks_per_second`。掉帧计数表示过期的调度点，内容相同而省略的传输不计为掉帧。实际帧率和总线稳定性以实板采样为准。

## Phase 4.4 · 二级列表动画

Settings 和 System 使用相同的四行列表合成和 30 FPS 调度。普通移焦用 EaseOutCubic（150 ms），文字的位置不变。越过视口边缘时，窗口用 EaseInOutCubic（180 ms）滑动，正常逐项滚动时选中框保持在边缘。快速反向从当前视口和选中框位置采样，逻辑光标立即响应。整帧从黑底重画文字、数值与状态，再反转裁剪后的圆角选中框。页切换、熄屏及写失败使过渡收敛到当前逻辑位置。动画完成后停止周期刷新。

宿主覆盖跨边缘裁剪、圆角反色掩码、重复绘制、连发反向、边界停止、页面退出和熄屏。Settings 状态值和 System 列表的动画终帧均与原静态布局像素一致。用最终 C 渲染器生成 GIF，Python 仅解码显存和打包帧。

~~~powershell
python -B tools/preview_menu_motion.py build/3g-check/host-Debug/render_preview.exe build/phase44-preview --list
~~~

用户确认二级菜单动画实板验收通过，实际帧率及总线时序仍待测。在 Settings 从第 1 行移动到第 4 行，再向下滑动一格，随后反向滚过视口上边缘。检查边缘选中框、文字裁剪和无残影。尝试连发、途中反向、短按 OK 及长按返回，重进后核对选中项和滚动位置。进入 System 检查四项行内移动。熄屏或离开页面后检查刷屏停止。可读取 watch_ui_timing.list_draw、list_missed_frames 与 full_flush。全帧的理论总线时间约 25.02 ms，30 FPS 是调度目标。

## Phase 4.5 · 页面横滑

支持表盘和一级菜单、一级菜单和 Settings / System、Settings 和三个编辑页，以及 System 列表和普通详情。进入向左 190 ms，返回向右 170 ms，均为 30 FPS 调度和 EaseOutCubic。Gallery、确认弹窗、日期错误页和唤醒直接切换。

在唯一的 SH1106 显存中按页移动旧画面，只在露出的横向视口绘制目的页。绘制使用现有静态渲染器、RTC 快照和缓存数据，不重跑页面生命周期或读写外置 Flash。日期确认会在写 RTC 前停止过渡。横移覆盖全屏，实际发送全帧。动画终点走原静态绘制。快速导航遇到上一段混合帧时，立即重绘最新目的页。熄屏、显示失败和恢复路径作废过渡。

Host Debug 258/258，包含双向逐页字节对照、毫秒回绕、终帧一致性、过渡中途导航和熄屏取消。固件 Debug/Release 均通过。与同一工具链在隔离副本构建的 v0.5.0 相比，Debug 增加 5384 B Flash 和 384 B SRAM，Release 增加 5064 B Flash 和 376 B SRAM。当前 Flash 余量为 Debug 3316 B，Release 11024 B。

~~~powershell
python -B tools/preview_menu_motion.py build/3g-check/host-Debug/render_preview.exe build/phase45-preview --slides
~~~

用户确认页面过渡动画实板验收通过。实际绘制耗时、帧率及按键响应仍待测。复测时往返表盘、一级菜单、Settings/System 与支持的子页，检查方向、残影、终帧及滑动中输入。另核对熄屏唤醒及 Gallery、Reset Settings 和日期错误页的直接切换。诊断字段为 watch_ui_timing.slide_draw、slide_missed_frames 与 full_flush。

## Phase 4.6 · Brightness 与星光微动画

亮度对比度仍随按键立即应用。进度条沿用 30 FPS 的绝对时间调度，以 EaseOutCubic 在 120 ms 内到达新值，连按或反向时从当时的插值位置重定向。数字在同一时间窗口按增减方向垂直滚动，百分号固定。数字中途重定向时从更接近中心的数值继续。保存、取消、离开页面和熄屏会终止动画，唤醒直接显示当前值。

一级菜单静置约 3 秒后，右上角星光缩小、熄灭、恢复。每次状态变化仅刷新星光覆盖的 5×5 像素区域，SH1106 按实际涉及的两页传输。导航、离开页面或熄屏会打断闪烁。星光更新不延长空闲熄屏倒计时。

Host Debug 262/262，含像素终帧、滚动裁剪、连续反向、取消恢复、熄屏、局刷及持久化隔离。固件 Debug/Release 和静态分析通过。相对 Phase 4.5，Debug 增加 780 B Flash 和 40 B SRAM，Release 增加 760 B Flash 和 32 B SRAM。Flash 余量分别为 2536 B 和 10264 B。

~~~powershell
python -B tools/preview_menu_motion.py build/3g-check/host-Debug/render_preview.exe build/phase46-preview --micro
~~~

用户确认微动画实板功能验收通过。复测时，在 Brightness 中点按、连按及反向调节，确认对比度立即响应，条形和数字随后收敛且百分号不动。分别执行长按取消及短按保存，返回设置后核对值，重启检查已确认值。配置 5 秒熄屏并在编辑页等到熄屏，按键唤醒后应看到同一编辑值。一级菜单静置观察星光变化，连续移动时检查无残影，继续静置确认自动熄屏未被推迟。精确帧率及 I2C 时序仍待实测。

## Phase 4.7 · SWD 调试与无 USB 启动

Host Debug / Release 各 262/262，包含每套 12 项 Golden。INPUT-011～014 保留 RTC 重试、跨回绕等待及按键任务失败回归，并覆盖新版 100 tick 启动等待。INPUT-018 用事件计数和持键位图验证队列消费。固件 Debug / Release 干净构建，两套静态分析各 37/37。CubeMX 隔离再生成和两套隔离固件编译通过，见 [再生成记录](CUBEMX.md)。

ELF 与 MAP 未链接 USB Device、CDC、PCD、日志及格式化输出。SWD 仍可查看 `key_diag`、`watch_ui_timing`、`flash_diag`，符号表保留任务栈溢出和内存分配失败钩子。

实板验收 **PENDING**。用 ST-Link F5 加载标准 Debug ELF，先在 `StartDefaultTask` 停靠，再运行。冷启动多次，检查 OLED 首帧、RTC 走时、三键与动画，以及 Flash 探测和 Gallery 原图。保持备份域供电并复位，核对 RTC 及已保存设置仍可读取。若测试板接有原 USB 数据口，连接电脑确认固件不枚举 CDC。由调试器观察按键队列峰值、任务栈和显示耗时。100 ms 是固件配置的外设上电裕量，板级冷启动时序仍待测。

## Phase 4.8 · Release LTO

Host Debug / Release 各 262/262，每套含 12 项 Golden。标准 ARM Debug / Release 干净构建、各 37/37 静态分析、CubeMX 源码和编译数据库检查通过。宿主 Golden 覆盖共享绘图代码，目标 MCU 的 Release LTO 画面仍需实板回归。

实板验收 **PENDING**。通过 ST-Link 显式选择标准 `build/Release/Watch.elf` 并核对版本页，默认 F5 使用 Debug。冷启动及复位检查表盘、RTC 秒位和跨分局刷，检查三键连按和睡眠唤醒中的调度。往返两级菜单及编辑页确认过渡和最终像素，浏览已有 Gallery 图片，保存亮度和熄屏设置后复位读回。暂停后确认 `key_diag`、`watch_ui_timing` 与 `flash_diag` 可读，记录任务栈水位、关键事件丢弃和实际刷新时序。Release 使用 `-g0`，可用符号地址与 SWD 内存视图读取；字段类型可对照头文件或在 Debug 构建中查看。

## Phase 4.9 · 产品菜单与 About

新轮播顺序为 Watch、Gallery、Games、Tools、Pet、Settings。用户确认六项视觉方案、Pet 图标和 Settings → About 布局。Watch、Tools、Pet、Settings 的已批准候选成为正式 Golden，Gallery、Games 沿用原基线。所有六项的静态画面和动画终帧分别核对 Golden，另保留双向动画终帧与静态 C 渲染的逐像素比较。

Host Debug / Release 各 255/255。INPUT-027 覆盖首尾循环、快速移动与 Pet 占位。INPUT-030、031、050 覆盖 Settings 滚动记忆、About 合并字段、Memory 三页及 Storage 只读。原亮度、熄屏、校时、持久化和 Gallery 断言随入口位置更新后继续运行。两套固件构建、配置检查和各 37/37 静态分析通过。

~~~powershell
python -B tools/export_oled_preview.py build/3g-check/host-Debug/render_preview.exe build/phase49-preview --product-menu --scale 3
python -B tools/preview_menu_motion.py build/3g-check/host-Debug/render_preview.exe build/phase49-preview
~~~

实板验收 **PENDING**。从 Watch 向前绕到 Settings 并反向回 Watch，连续按键检查回弹和分页。选 Pet 核对中央反色猫、两侧正常墨色猫及占位页，返回应保持 Pet。进入 Settings 核对六项顺序，滚到 About 后检查设备与版本、Memory 三页及 Storage，逐级返回确认高亮和窗口记忆。再检查 Gallery、熄屏唤醒及 Reset Settings 取消路径。

## v0.6.0 发布前复核

视觉确认前的候选包含 `25b8a39` 及工作区的 Phase 4.9。Host Debug / Release 干净构建各通过 255/255，含当时参与 CTest 的 4 项已批准 Golden。视觉确认后 Host Debug / Release 各通过 263/263，其中六项静态和六项动画终帧 Golden 均在 CTest 实际通过。

标准固件 Debug / Release 干净构建成功，两套静态分析各 37/37，无新增警告。CubeMX 6.16.1 在隔离副本生成并返回 OK。副本 Debug / Release 构建、配置源检查和编译数据库检查通过。标准与再生成 ELF/MAP 确认 USB 专属依赖缺席，Release LTO 及调试符号保留。已独立执行 F5 的构建任务，镜像和符号均指向标准 `build/Debug/Watch.elf`。

400 kHz 已有用户实板目测记录。一级、二级、页面过渡和微动画已有各阶段实板功能记录。

用户确认 v0.6.0 候选 `9544582` 的实板功能回归验收已完成，覆盖前述无 USB 冷启动与 SWD、Release LTO、新菜单和 About。此处记录整体验收，不补写逐项测量值。精确刷新帧率、I2C 波形和时序、长时稳定性统计及任务栈水位仍待实测。
