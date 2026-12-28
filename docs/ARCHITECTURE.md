# 架构决策与迁移顺序

[返回首页](../README.md) · [验收编号](TESTING.md)

## 01 任务与资源所有权

StartDefaultTask 初始化 USB 并调用 WatchApp。WatchApp 在同一个任务内串联日志、RTC、表盘和错误处理。RTC 自行走时，读取快照和刷新画面目前没有独立的实时期限。新增 ClockTask 和 DisplayTask 会额外消耗栈和同步对象。

下图展示故障恢复改造后的调用关系。

~~~mermaid
flowchart TD
    A[Core / StartDefaultTask] --> B[App / WatchApp]
    B -->|创建静态 FIFO 后启动| K[KeyScanTask 25]
    K --> P[BSP_Key / GPIO]
    K --> T[Button × 3]
    K -->|零等待发送| Q[32 × 8 B FIFO]
    Q -->|带超时接收| W[WatchApp_Wait / defaultTask 24]
    W --> E
    W --> N[WatchPages / PageManager]
    B --> N
    N --> R[ImageStore]
    N --> M[MenuModel / UIEvent / ValueEditor]
    N --> U[SystemMetrics]
    B --> I1[ScreenIdle]
    B --> ST[SettingsStore]
    ST --> S
    B --> Z[FlashProbe]
    Z --> S[W25QXX / SPI2]
    R --> S
    N --> G
    A -->|初始化| J[USB CDC]
    B -->|初始化与错误画面| G[BSP / OLED 刷新]
    B -->|错误文字| F[BSP / OLED 图元与文字]
    B --> C[BSP / WatchRTC]
    B --> D[Components / WatchFace]
    B --> E[Components / Log]
    D --> F[BSP / OLED 图元与文字]
    D --> G[BSP / OLED 刷新]
    F --> G
    G --> H[HAL I2C1]
    C --> I[RTC 与备份域]
    E --> J[USB CDC]
~~~

| 边界 | 负责 | 不应承担 |
|---|---|---|
| Core | 外设和内核启动、创建 defaultTask、USB 初始化 | 表盘布局、重试策略 |
| App/KeyInput | 静态任务与 FIFO、三键状态机、事件投递及恢复 | 日志、显示、RTC |
| App/WatchApp | 设备状态、调度周期、错误策略、上次成功显示的快照 | 寄存器和 I2C 命令 |
| App/Pages | 菜单游标、编辑草稿、页面事件与渲染 | 启动独立任务或在页面内轮询等待保存 |
| Components/Resource | 图片索引与校验、设置双扇区提交 | 修改 RTC 或调度显示 |
| Components/WatchFace | 布局、绘制、对比两份快照选择刷新范围 | 读取 RTC、延时、创建任务 |
| BSP/RTC | LSE、备份标记、读写校验与日期换算 | UI 提示 |
| BSP/OLED | 私有显存、裁剪、页寻址与传输 | 决定何时变更秒位 |
| Components/Log | 格式化和 USB 输出 | 控制业务状态 |

WatchDateTime 和公历换算由纯 C 的 Components/WatchCalendar 提供。F103 RTC 保存自 2000-01-01 起的秒数。WatchRTC 一次读取 32 位计数并转换为完整日期和时间，读取期间低 16 位进位时重取。现有表盘直接消费快照，当前功能无需星期。

Date & Time 编辑页由应用任务调度，经 WatchApp 读取一致快照并编辑草稿，RTC 持续走时。保存时通过 WatchRTC 在同一配置窗口提交计数器高低两半，等待写入结束并检查读回值，再记录 DR1 的有效标记。每次写等待上限为 25 ms。读回接受目标计数或已前进一秒的计数。写入阶段超时或读回异常提示结果未确认，保留草稿供用户手动重试，也可以返回并重新读取。无自动回滚和备份域重置。现有 LSE 与备份域配置保留。

## 02 将屏幕视为可能失效的副本

当前 now 是本次 RTC 采样，displayed 是上次成功刷新的快照，app.screen == FACE 表示它仍能代表屏幕。仅在 WatchFace_Update 返回 HAL_OK 时提交快照。中途失败可能只写了半个画面，清除有效位，下一次传 NULL 而全刷。

| 条件，按优先级 | 操作 | 验收 |
|---|---|---|
| 首帧、缓存失效、年月日时分任一变化 | WatchFace_Draw 后 OLED_Update | D1、D4 |
| 仅秒变化 | 重画两位秒，OLED_UpdateArea(108,44,12,8) | D3 |
| 快照一致 | 不发显示数据 | D2 |
| 写入失败 | 不提交该帧，下一帧全刷 | D5 |

注意 RAM 中的显存已被绘图函数修改，即使 I2C 写失败也不会自动回滚。切换页面、重新初始化 OLED、绘制错误画面后都应使旧表盘快照失效。

## 03 运行状态和错误恢复

- Core 原位初始化 USB，随后 WatchApp_Init 初始化日志和状态。启动 KeyInput 后首次 Step 返回 2000 tick，此后通常等待 100 tick，Gallery 扫描、加载或演示安装时缩短至 10 tick。WatchApp_Wait 在等待期间均收取事件，启动等待结束后才分派给页面。切页提前结束等待，其他消息不延长原截止时间。实际周期还包括同步 I2C 和 HAL 调用。OLED、RTC 分别用 HAL_GetTick 的无符号差值计时。
- OLED 首次初始化失败或连续两帧写失败后离线，至少 1 秒后重试。离线仍采样 RTC。首个写失败会使画面失效，下一轮全刷。错误画面遵循同样规则，仅在成功后记为已显示。恢复时重新绘制。
- RTC 未就绪时分轮检查 LSE，HAL_BUSY 表示继续等待，达到 LSE_STARTUP_TIMEOUT 返回超时。硬件故障后至少 5 秒再初始化。运行中检查时钟源、RTCEN、LSERDY 和计数变化。TIM4 连续 3 秒观察到相同秒值即判停走，重同步不清除采样记录。故障日志按状态变化输出。
- 超出日期范围时提示 SET RTC TIME，继续读取并允许显式 WatchRTC_Set，不因日期错误反复初始化或自动写时间。新选源且 DR1 和计数均为零才写入编译时间。保留非 LSE 时钟源并报告错误。
- CDC_Transmit_FS 仅供任务调用。USB IRQ 优先级 6，FreeRTOS 系统调用优先级阈值 5，临界区覆盖设备状态和类句柄检查、空闲时复制到现有 UserTxBufferFS 及提交。格式化在临界区外。改变 IRQ 优先级必须重新审查。Log_GetDroppedCount 统计未提交的日志，包括互斥失败、格式化失败、离线、BUSY 和提交错误。提交成功不保证主机接收。
- RTC/LSE 仍归 BSP 管理。Watch.ioc 未启用 RTC 外设，避免生成第二套初始化。CubeMX 6.16.1 按需复制库时即使 DeletePrevious=false 也会清掉手动加入的 RTC 驱动。采用 ProjectManager.LibraryCopy=0 复制完整库，仓库只保留构建必需文件。再生成会额外产生未引用的库文件，提交前按路径核对。
- 根 CMake 在 HAL 配置缺少模块开关时补编译宏，按 STM32_Drivers 已有源文件逐项补齐 RTC HAL 注册。检测到 main.c 中冲突的 RTC 初始化或配置会中止配置。再生成后核对 rtc 和 rtc_ex 四个文件、USER CODE、备份域和时钟配置，不允许自动复位备份域。

## 04 资源和扩展条件

- 当前 20 KiB SRAM 内含 1024 B OLED 静态显存。FreeRTOS 使用 heap_4，堆 5120 B，defaultTask 请求 2048 B 栈。动态任务栈从 RTOS 堆分配，统计时避免与静态堆数组重复相加。链接脚本还预留 512 B 堆和 1024 B 栈。
- [Button](BUTTON.md) 仅依赖 C11。GPIO 在启动内核前完成初始化。defaultTask 在 Log_Init 后构造三个对象、静态 FIFO，再创建可能立即抢占它的 KeyScanTask。FreeRTOS 10.3.1 的 CMSIS 封装直接传递优先级。扫描任务使用原生静态 API，优先级 25 比默认任务 24 高一级，低频短时采样后阻塞到下一个绝对期限。Idle 和 Timer 优先级为 0 和 2。
- 事件、按下位图和恢复消息均经 FIFO 按值复制。扫描任务独占 FSM，消费者独占显示快照和日志请求。没有共享按键对象、额外互斥锁或 ISR 队列访问。调试统计各字段由单一任务写，运行逻辑不依赖跨任务读取统计。见[背压及测量方法](BUTTON.md)。
- WatchApp 仍独占 RTC 和显示。新页面通过 App 切换，并使显示缓存失效。共享 I2C 时保护整段设置游标和写数据事务。
- 低功耗优化先测当前唤醒次数和电流，再评估 RTC 秒事件或定时唤醒。先验证 USB、HAL 时基、按键唤醒和时间连续性。

## 配置和资源边界

按键使用 PB10、PB0、PA7。GPIO 初始化预置 PB12 高电平，I2C1 初始化后调用 MX_SPI2_Init。WatchApp 在首次启动等待后调用 FlashProbe，由 BSP/W25QXX 通过阻塞 HAL 事务识别外置 Flash、读取状态和 8 B 样本。SPI2 归应用任务独占。配置源与实际编译依赖分别由 [配置检查](../tools/check_project_config.py) 和 CMake 编译数据库核对，生成流程见 [CUBEMX](CUBEMX.md)。新增外设、任务或缓冲区前对照 [资源基线](MEMORY.md)，分别核算静态对象、RTOS 堆内分配和任务栈峰值。

## Gallery 与图片资源

一级菜单由 WatchPages 把按键转换为操作，以单一 MenuCursor 保存选择，并通过 UIMainMenu 绘制 PixelSoft V1。占位页和 Gallery 都通过原有 PageManager 返回菜单。只有内容改变、切页或显示恢复才重绘静态菜单。从菜单回表盘时，WatchApp 作废屏幕快照，在当前 RTC 读数有效时全刷，随后恢复秒位局刷。

WatchApp 独占页面栈、Flash 和 OLED。按键 FIFO → WatchPages → PageManager 将单条消息分派给顶层。Home 保留 RTC 快照和原局刷路径。Menu 和 Gallery 按需准备帧，WatchApp 按原有失败恢复策略写屏。退出 Gallery 回 Home 时重新全刷。详情见 [页面框架](UI_FRAMEWORK.md)。

Gallery 通过 ImageStore 扫描头、导航候选位图和分步校验图片。页数据经 OLED_SetPage 写入私有显存，整张 CRC 正确后才刷新。图片保存采用独占的 4 KiB 槽及最后提交标记。写作业以 WatchApp 所有者调用为前提，演示固件仅接受调试器显式请求，编程和擦除轮询期间继续调度。存储契约见 [资源格式](RESOURCE_FORMAT.md)。

## 设置与系统信息

WatchApp 启动时从 SettingsStore 恢复亮度与熄屏时间。普通编辑确认且配置改变才安排保存。写入期间保留已提交扇区，现有任务分轮推进，在途作业保有独立快照，新的确认合并为下一次保存。Settings 的 `SAVING` 表示正在保存，`RAM ONLY` 表示离线、读取或保存失败，普通编辑结果仍用于本次运行。下一次实际变化可重新尝试。

Reset Settings 默认选中 Cancel。确认后等待已有保存完成，再复用同一 A/B 事务。只有已存在有效默认记录或新记录提交并校验成功，才应用默认值。失败保留运行配置并允许重试。提交标记写完但读回失败时，下次操作重新校验两个扇区。设置不包含 RTC 时间或图片。

ScreenIdle 接收按键活动并隔离唤醒输入直到全部释放。熄屏暂停绘制，RTC 读取和已请求的设置事务继续。System 和 Settings → System Info 共用一个页面，通过页面栈返回来源。容量取链接符号，水位取 key_diag，图片统计来自 Gallery 缓存，不为显示信息额外扫描 Flash。
