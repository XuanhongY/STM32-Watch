# 架构决策与迁移顺序

[返回首页](../README.md) · [验收编号](TESTING.md)

## 01 保留一个应用任务，先明确状态归属

StartDefaultTask 保留 USB 初始化、调用 WatchApp 和任务等待。WatchApp 在同一个任务内串联日志、RTC、表盘和错误处理。RTC 自行走时，读取快照和刷新画面目前没有独立的实时期限。新增 ClockTask 和 DisplayTask 会额外消耗栈和同步对象。

下图展示故障恢复改造后的调用关系。

~~~mermaid
flowchart TD
    A[Core / StartDefaultTask] --> B[App / WatchApp]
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
| Core | 外设和内核启动、创建任务、USB 初始化、任务等待 | 表盘布局、重试策略 |
| App/WatchApp | 设备状态、调度周期、错误策略、上次成功显示的快照 | 寄存器和 I2C 命令 |
| Components/WatchFace | 布局、绘制、对比两份快照选择刷新范围 | 读取 RTC、延时、创建任务 |
| BSP/RTC | LSE、备份标记、读写校验与日期换算 | UI 提示 |
| BSP/OLED | 私有显存、裁剪、页寻址与传输 | 决定何时变更秒位 |
| Components/Log | 格式化和 USB 输出 | 控制业务状态 |

目前 WatchFace.h 通过 WatchRTC.h 使用 WatchDateTime，接口仍返回 HAL_StatusTypeDef。第一轮保留接口。引入第二个时间源或主机测试受阻时，将日期类型提到共享的 WatchTime.h，RTC 和表盘分别包含它。BSP 不反向依赖 App。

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

- Core 原位初始化 USB，随后 WatchApp_Init 初始化日志和状态。首次 Step 仍返回 2000 tick。此后每轮等待约 100 ms，实际周期还包括同步 I2C 和 HAL 调用。OLED、RTC 分别用 HAL_GetTick 的无符号差值计时。
- OLED 首次初始化失败或连续两帧写失败后离线，至少 1 秒后重试。离线仍采样 RTC。首个写失败会使画面失效，下一轮全刷。错误画面遵循同样规则，仅在成功后记为已显示。恢复时重新绘制。
- RTC 未就绪时分轮检查 LSE，HAL_BUSY 表示继续等待，达到 LSE_STARTUP_TIMEOUT 返回超时。硬件故障后至少 5 秒再初始化。运行中检查时钟源、RTCEN、LSERDY 和计数变化。TIM4 连续 3 秒观察到相同秒值即判停走，重同步不清除采样记录。故障日志按状态变化输出。
- 超出日期范围时提示 SET RTC TIME，继续读取并允许显式 WatchRTC_Set，不因日期错误反复初始化或自动写时间。新选源且 DR1 和计数均为零才写入编译时间。保留非 LSE 时钟源并报告错误。
- CDC_Transmit_FS 仅供任务调用。USB IRQ 优先级 6，FreeRTOS 系统调用优先级阈值 5，临界区覆盖设备状态和类句柄检查、空闲时复制到现有 UserTxBufferFS 及提交。格式化在临界区外。改变 IRQ 优先级必须重新审查。Log_GetDroppedCount 统计未提交的日志，包括互斥失败、格式化失败、离线、BUSY 和提交错误。提交成功不保证主机接收。
- RTC/LSE 仍归 BSP 管理。Watch.ioc 未启用 RTC 外设，避免生成第二套初始化。CubeMX 6.16.1 按需复制库时即使 DeletePrevious=false 也会清掉手动加入的 RTC 驱动。采用 ProjectManager.LibraryCopy=0 复制完整库，仓库只保留构建必需文件。再生成会额外产生未引用的库文件，提交前按路径核对。
- 根 CMake 在 HAL 配置缺少模块开关时补编译宏，按 STM32_Drivers 已有源文件逐项补齐 RTC HAL 注册。检测到 main.c 中冲突的 RTC 初始化或配置会中止配置。再生成后核对 rtc 和 rtc_ex 四个文件、USER CODE、备份域和时钟配置，不允许自动复位备份域。

## 04 资源和扩展条件

- 当前 20 KiB SRAM 内含 1024 B OLED 静态显存。FreeRTOS 使用 heap_4，堆 5120 B，defaultTask 请求 2048 B 栈。动态任务栈从 RTOS 堆分配，统计时避免与静态堆数组重复相加。链接脚本还预留 512 B 堆和 1024 B 栈。
- [Button](BUTTON.md) 已独立实现五状态算法。现有 100 kHz OLED 同步全刷理论约 100 ms，超过 10 ms 采样目标。计划在 Phase 5 用独立静态任务扫描，FIFO 向 WatchApp 传递事件，禁止覆盖关键事件。当前固件尚未创建扫描任务或队列。
- WatchApp 仍独占 RTC 和显示。新页面通过 App 切换，并使显示缓存失效。共享 I2C 时保护整段设置游标和写数据事务。
- 低功耗优化先测当前唤醒次数和电流，再评估 RTC 秒事件或定时唤醒。先验证 USB、HAL 时基、按键唤醒和时间连续性。
