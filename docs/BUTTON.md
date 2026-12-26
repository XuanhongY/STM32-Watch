# STM32 Watch 按键组件

## 1. 模块设计目标

用可重放的逻辑电平和毫秒时间戳识别按键。每次调用只处理一次采样，不等待、不分配内存、不访问外设。Phase 1–3 的范围为纯 C11 组件与宿主测试。

## 2. 硬件资源分配（Phase 4）

| 标签 | 引脚 | IDR 位 | 连发 |
|---|---|---|---|
| KEY_UP | PB10 | 10 | 开 |
| KEY_DOWN | PB0 | 0 | 开 |
| KEY_OK | PA7 | 7 | 关 |

## 3. GPIO 电气特性

每个常开按键一端接对应 GPIO，另一端接板上 GND。松开靠内部上拉保持高电平，按下接地为低电平。三键使用 GPIO_MODE_INPUT、GPIO_PULLUP，无 EXTI。首次再生成仅有 GPIO_NOPULL，未生成标签。已同步修正 [Watch.ioc](../Watch.ioc)、[main.h](../Core/Inc/main.h) 与 [gpio.c](../Core/Src/gpio.c)，已在隔离副本用 CubeMX 6.16.1 完整再生成，确认三键标签和上拉保留。RTC HAL 文件依赖完整库复制设置，见[再生成记录](TESTING.md)。

在 MX_GPIO_Init 完成后调用 [BSP_Key_Read](../BSP/Key/BSP_Key.h)。签名为 `bool BSP_Key_Read(KeyId_t id)`，KEY_ID_UP、KEY_ID_DOWN、KEY_ID_OK 依次从 0 编号。每次用对应的 KEY_*_GPIO_Port 和 KEY_*_Pin 读取一次，RESET 返回 true，SET 返回 false。负数、KEY_ID_COUNT 和其他非法编号返回 false 且不访问 HAL。接口只报告瞬时电平，不能区分非法编号和松开。

## 4. 软件架构及模块职责

Button 只计算事件。BSP_Key 只读取硬件，无初始化、消抖或日志。Phase 5 由 App 层 KeyInput 拥有三个对象并投递消息，WatchApp 消费消息。第一版仅记录按键日志，RTC 与 OLED 仍由 WatchApp 独占。

## 5. 模块依赖关系

固件和宿主工程使用各自的 HAL。扫描任务与设备刷新之间只有按值传递的消息。

```mermaid
flowchart LR
    Test[Host Test] --> Button
    Test --> BSP_Key
    BSP_Key --> HAL[HAL GPIO 读取接口]
    KeyInput[KeyScanTask / 10 ms] --> BSP_Key
    KeyInput --> Button
    KeyInput -->|非阻塞| FIFO[32 × 8 B]
    FIFO -->|超时等待| WatchApp
    WatchApp --> Log
    WatchApp --> RTC
    WatchApp --> OLED
```

## 6. 状态机

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> PRESS_DEBOUNCE: 观察到按下
    PRESS_DEBOUNCE --> IDLE: 释放
    PRESS_DEBOUNCE --> PRESSED: 稳定 / PRESS
    PRESSED --> LONG_PRESSED: 到期 / LONG
    LONG_PRESSED --> LONG_PRESSED: 连发到期 / REPEAT
    PRESSED --> RELEASE_DEBOUNCE: 释放候选
    LONG_PRESSED --> RELEASE_DEBOUNCE: 释放候选
    RELEASE_DEBOUNCE --> PRESSED: 反弹且未到阈值
    RELEASE_DEBOUNCE --> LONG_PRESSED: 反弹且已长按或本次到期
    RELEASE_DEBOUNCE --> IDLE: 释放确认 / RELEASE 及可能的 SHORT 或 LONG
```

## 7. 事件处理时序

```mermaid
sequenceDiagram
    participant S as 采样者
    participant B as Button
    participant A as 消费者
    S->>B: 0 ms 按下
    B-->>S: NONE
    S->>B: 20 ms 按下
    B-->>S: PRESS
    S-->>A: PRESS
    S->>B: 810 ms 释放
    B-->>S: NONE
    S->>B: 830 ms 释放
    B-->>S: SHORT 和 RELEASE
    S-->>A: 同一条消息
```

## 8. 数据结构

每个 Button_t 借用一份不可变配置，保留消抖候选起点、持续时间基准、状态和长按标记。第一次 LONG 后持续时间基准改为连发基准。不同对象可以共用同一份只读配置。

## 9. API

- `Button_Init(button, config)` 成功返回 true，复位到 IDLE。传空指针、零消抖、零长按或启用连发但周期为零均失败。失败时非空对象置为无效。配置需在使用期间保持有效且不变。
- `Button_Update(button, pressed, now_ms)` 返回仅本轮有效的位掩码。空指针或零初始化的无效对象返回 NONE。状态值异常时复位至空闲。禁止传入未初始化的栈对象。单一执行上下文更新同一对象。

## 10. 事件定义及触发条件

NONE=0，PRESS=1，RELEASE=2，SHORT=4，LONG=8，REPEAT=16。按下和释放各确认一次。确认短按释放返回 6，先解释 SHORT 再解释 RELEASE。首次到达长按条件时只报一次 LONG。已报 LONG 后确认释放仅报 RELEASE。若释放候选已达阈值但尚未报 LONG，确认时返回 10，先解释 LONG 再解释 RELEASE。按位测试，不能只判断整个掩码是否等于某一个事件。

## 11. 时间参数

计划扫描周期 10 ms，归调度层配置。默认按下和释放各消抖 20 ms，长按 800 ms，连发 150 ms。每键可独立配置。首次 REPEAT 从实际 LONG 发出时刻起再等一个周期。迟到只发一次，以实际触发时间重新计时。

## 12. 临界条件

上电已按住按首次观察开始消抖。长按从 PRESS 确认时开始。以最终通过消抖的首次释放候选时间分类，790/799 ms 为短，800/801 ms 为长。候选期间暂停产生 LONG 和 REPEAT。若反弹，保留原计时并按当前时刻检查到期事件，不重复 PRESS。采样间完全未观察到的脉冲无法还原。

## 13. 时间回绕

所有时差按 uint32_t 无符号减法计算。输入按时间前进，允许同一时间戳重复采样。每个仍在计时的区间必须在一次完整回绕前得到处理。不要把倒序输入当作普通抖动。

## 14. FreeRTOS 调度与 FIFO

- 在 USB 和日志初始化后，[KeyInput_Start](../App/KeyInput.c) 初始化三份 FSM，创建静态队列，然后调用 xTaskCreateStatic。任务可能在创建函数返回前就开始运行。队列或任务创建失败时 start_failed 置 1，尝试记录一次故障，WatchApp 退回 vTaskDelay，设备调度继续。内核断言和栈溢出钩子保持原策略。
- V10.3.1 使用 vTaskDelayUntil 和原生优先级 osPriorityNormal1（25）。每轮取实际的 xTaskGetTickCount，依次采样 UP、DOWN、OK。编译时限定 32 位 tick、1000 Hz 和静态分配。RTOS tick 驱动按键，HAL_GetTick 驱动外设重试，两者不相减。若本轮结束已达到下一期限，记一次超期并从当前 tick 重新等待 10 tick。不会重放错过的采样。短于一周期的迟到可能缩短下一次间隔。
- [KeyEvent_t](../App/KeyInput.h) 由 timestamp_ms（32 位）、events（16 位）、key_id（8 位）、pressed_mask（8 位）依次组成，静态断言大小和偏移。一次非空更新只排一条，先确认 PRESS 或 RELEASE 对应的持键变化，再写入这一步的位图。ID 0、1、2 对应 UP、DOWN、OK 和位图的 bit 0、1、2。事件值见第 10 节。没有序号。新增超出 16 位的事件不会被截断入队，会计作关键丢失。
- xQueueSend 等待为 0。占用达到 24 时丢弃纯 REPEAT，含其他位的组合仍走关键路径。队列满或关键发送失败则累计 critical_dropped，保留生产者最新稳定状态。每轮扫描后尝试追加一条 events=0、key_id=KEY_ID_COUNT 的 SYNC，成功前保持待同步，多次溢出可合并。旧消息不覆盖，消费者按序用每条消息的位图更新 app_pressed_mask。即使丢失 RELEASE 后没有新按键，腾出空间后仍可纠正持键状态。不能恢复已丢失的离散动作。
- WatchApp_Wait 在启动 2000 tick 及之后每个 100 tick 窗口内以剩余时间阻塞接收，每处理一条就检查原期限。持续事件不会重启预算。实际设备周期还包含同步操作、调度延迟和最后一条日志耗时。设备执行期间不消费。日志正文含采样 tick、id、events、held，恢复消息为 SYNC held。USB 未枚举或 BUSY 允许丢日志，逻辑不依赖发送成功。
- 容量依据为默认双向消抖 20 ms，保守按每键每 20 ms 一个确认边沿，三键约 150 条/s。长期保持产生的 LONG 和 REPEAT 频率更低，但 LONG 可紧邻 RELEASE，按每键额外一个边界事件估算。对阻塞窗口 T，可用 3 × (floor(T/20 ms) + 2) 估计关键消息上界，再加原有积压。100 kHz OLED 全刷理论约 100.08 ms，约 21 条上界，空队列有余量。若已有 24 条积压，保留的 8 槽也无法保证无损。
- RTC 当前采用时间戳重试，5 秒重试间隔不等于连续阻塞 5 秒。HAL 同步仍可能等待约 1 秒，期间保守上界可到 156 条。初始化清屏加首帧全刷也可能超过 200 ms。32 槽只作为起始预算。优先缩短同步阻塞、在耗时操作之间消费事件，并测量连续不消费时间，再决定是否调整容量。不能只靠队列长度保证不丢键。

## 15. RAM 和 Flash

| sizeof，单位 B | Windows x64 MSVC | Cortex-M3 ARM GNU |
|---|---:|---:|
| Button_t | 24 | 16 |
| ButtonConfig_t | 10 | 10 |
| ButtonEvent_t | 4 | 4 |
| ButtonState_t | 4 | 1 |
| Button_t[3] | 72 | 48 |
| KeyEvent_t | 8 | 8 |

以上来自宿主和 ARM 布局探针。以下为本地 ARM GNU 14.3.1 对比 8d362aa 的链接结果，单位 B。Debug 使用 -O0 -g3，Release 使用 -Os -g0。

| 项目 | Debug 基线 | Debug Phase 5 | Release 基线 | Release Phase 5 |
|---|---:|---:|---:|---:|
| Flash | 59356 | 61952 | 31140 | 32544 |
| 静态 RAM 含预留 | 16832 | 18160 | 16824 | 18160 |
| .text | 57632 | 60124 | 29448 | 30756 |
| .rodata | 960 | 1064 | 920 | 1016 |
| .data | 484 | 484 | 484 | 484 |
| .bss | 14808 | 16136 | 14804 | 16132 |
| ._user_heap_stack | 1540 | 1536 | 1536 | 1540 |

MAP 按输入对象路径汇总 .text 至 .data，含只读数据和初始化镜像，不含向量表及未归属对齐。主要基线项 Debug / Release 分别为 HAL 驱动 26503 / 11313、FreeRTOS 12352 / 7561、USB 8815 / 4121、OLED 3281 / 1835、WatchRTC 1858 / 1160、App 818 / 499 B。Phase 5 的 App 为 2208 / 1377 B，组件合计由 1109 / 741 增至 1727 / 987 B。两组按键配置各 10 B，位于只读区。

ARM ELF 的新增静态对象由 nm -S 核对，以下均在 .bss 内，不再叠加到 RAM 总量。

| 符号 | 字节 | 含义 |
|---|---:|---|
| scan_stack | 768 | 8 字节对齐，192 个 StackType_t，原生创建按元素传参 |
| scan_tcb | 92 | StaticTask_t |
| queue_cb | 80 | StaticQueue_t |
| storage | 256 | 32 条消息 |
| keys | 48 | Button_t × 3 |
| queue | 4 | 句柄 |
| key_diag | 76 | 两个任务分别写自己的字段 |
| last_monitor | 4 | 运行时资源采样时刻 |

上述对象合计 1328 B。链接器另有段间对齐。ucHeap 的 5120 B、OLED 显存 1024 B、USB CDC RX/TX 各 1024 B、日志缓冲 128 B、Idle 和 Timer 栈 512 / 1024 B 已包含在基线 .bss。defaultTask 的 2048 B 栈和控制块来自 ucHeap。若改用动态创建，按键栈与 TCB 会占用该池至少 860 B，另计 heap_4 头部和对齐。现使用静态分配，不消耗这部分运行时池。链接器另预留 C 堆 512 B 和 MSP 栈 1024 B。运行期最低余量及 MSP 峰值均待板测。

## 16. TDD 与用例

[测试源码](../tests/host/test_button.c) 是逐采样输入及期望值清单。初始 IDLE，除 011 禁用连发、023 参数校验和 033 自定义参数外使用默认配置。P/R 为逻辑按下/释放，时间单位 ms。每个样本核对完整位掩码，失败返回非零。下表最后一列为重构后两种 MSVC 构建的实际结果，PASS 表示所有输出均匹配。

| ID | 输入和检查目标 | 预期 | 实测 |
|---|---|---|---|
|001|初始释放 0、100|无事件|PASS|
|002|按下 0、20，释放 100、120|PRESS，SHORT+RELEASE|PASS|
|003|按下至 820，释放 900、920|PRESS、LONG、RELEASE|PASS|
|004|按下反复抖动，20 后稳定|40 首次 PRESS|PASS|
|005|释放 100，反弹 105，110 再释放|130 短按释放|PASS|
|006|19 ms 脉冲|无事件|PASS|
|007|保持至 700|一次 PRESS|PASS|
|008|每 10 ms 扫至 5000|LONG 一次，后续仅按期重复|PASS|
|009|长按后释放|无 SHORT|PASS|
|010|LONG 后 149、150、299、300|仅 150、300 连发|PASS|
|011|禁连发保持至 3000|无 REPEAT|PASS|
|012|三键同步按下|各一次 PRESS|PASS|
|013|一个长按中另一键短按|互不影响|PASS|
|014|0xfffffff0 到 4|跨回绕确认 PRESS|PASS|
|015|按住跨 60 亿 ms，分六段采样|无重复 LONG，正常释放|PASS|
|016|按下和释放分别检查 19、20|均在 20 确认|PASS|
|017|按住 799、800、801|仅 800 发 LONG|PASS|
|018|0、13、27、100、127 不规则采样|27 按下，127 短按释放|PASS|
|019|连续两次独立短按|两组事件|PASS|
|020|释放候选 100，110 反弹|保持原 LONG 时间|PASS|
|021|上电按住，首采样 12000|12020 PRESS，12820 LONG|PASS|
|022|820 LONG 后跳到 3000|只发一次，3150 再发|PASS|
|023|空指针、零参数、禁连发零周期|非法拒绝，合法接受|PASS|
|024|短按释放|准确返回 0x06|PASS|
|025|LONG 后释放反弹|不重发 LONG，保留连发基准|PASS|
|026|790 释放，810 确认|SHORT+RELEASE|PASS|
|027|795 释放，805 反弹|反弹时 LONG，150 后连发|PASS|
|028|800 首次释放|LONG+RELEASE|PASS|
|029|连发跨回绕|第 150 ms 发一次|PASS|
|030|重复时间戳|事件不重复|PASS|
|031|799 首次释放|SHORT+RELEASE|PASS|
|032|801 首次释放|LONG+RELEASE|PASS|
|033|3、7、30、11 自定义计时|分别按配置触发|PASS|
|034|跨回绕确认释放及非法状态|长按释放，安全回空闲|PASS|

另有 ButtonLayout 一项。Red 使用可编译的空事件占位实现，Debug CTest 退出 8，35 项中 32 失败，仅 001、006、布局通过。002 在 20 ms 实际 0、期望 1，023 未拒绝非法配置。Green Debug 35/35。拆分时间差、释放、保持逻辑及布局探针后 Debug 和 Release 各 35/35。详细本地记录在 build/button-Debug/{red,green,refactor}.log 和 build/button-Release/refactor.log，构建目录不入库。

## 17. Host Test 与 CI

Phase 4 的 [BSP 测试](../tests/host/test_bsp_key.c) 编译真实 gpio.c、main.h 和 BSP_Key.c，仅 test_bsp_key 目标使用 [HAL 替身](../tests/host/mock/stm32f1xx_hal.h)。测试编号见[验收清单](TESTING.md)。Red 时占位函数返回 false 且 GPIO 尚未配置上拉，Debug 46 项中 9 项失败（001～006、008、009、011）。修正后 Debug 46/46，整理 CTest 注册后 MSVC Debug、Release 各 46/46。

Phase 4 历史结果使用同工具链 ARM GCC 14.3.1 对比 67f5e16，Debug / Release 的 BSP_Key 目标文件 text 为 116 / 52 B，data、bss 均为 0。最终 ELF 保留 MX_GPIO_Init，未引用的 BSP_Key_Read 和 Button 函数被回收。全工程 Flash 分别增加 72 / 52 B，RAM 不变。

宿主环境需提供 C11 编译器、CMake ≥ 3.22 和 Ninja，Windows 可在 VS x64 开发者命令行运行。不要传入 ARM 工具链。将 Debug 替换为 Release 可生成第二套独立目录。

~~~sh
cmake -S tests/host -B build/button-Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/button-Debug
ctest --test-dir build/button-Debug -V --no-tests=error
~~~

ARM 布局验证只编译对象，无需上板。

~~~sh
arm-none-eabi-gcc -std=c11 -Wall -Werror -mcpu=cortex-m3 -mthumb -IComponents/Button -IApp -DBUTTON_LAYOUT_PROBE -c tests/host/test_layout.c -o build/button-Debug/layout.o
arm-none-eabi-nm -S -t d build/button-Debug/layout.o
~~~

Phase 0.5 已在现有工作流中新增宿主 Job，使用系统 GCC 分别执行两套测试，保留失败日志并传递非零退出码。原有 ARM 两套构建、静态分析和资源统计保留。Release 使用显式 CHECK，不能依赖 assert。

Phase 0.5 依照本次接线要求恢复 PA7。主工程与独立索引副本的 Debug、Release 分别通过 66/66。详见[资源审计](MEMORY.md)。

## 18. 人工硬件验收

1. Phase 4 按[验收清单](TESTING.md)检查寄存器、接线和实测电平。Phase 4 验收时尚无按键日志或界面响应。以下第 2～5 项为 Phase 5 待执行的板测。
2. 三键分别短按、长按、快速连续按，核对 PRESS、SHORT/RELEASE 和 LONG 互斥。UP/DOWN 长按后每 150 ms 连发，OK 不连发。
3. 多键同按及交错释放，确认各自独立。App 按掩码整条打印，SHORT 与 RELEASE 同行显示 events=6。
4. 在 OLED 跨分钟全刷和 RTC 重试期间操作，检查表盘、走时、最大扫描间隔、队列水位及关键丢弃数。初始目标为正常场景最大扫描间隔不超过 20 ms、关键丢弃为零，需实测确认。
5. 拔掉 USB、模拟 BUSY，并持续运行。用调试器检查事件计数、日志丢弃、任务栈高水位、最低 Heap，无卡死或异常复位。不能用终端行数代替输入事件计数。

## 19. 已知限制

采样间隔决定边沿精度。两个采样点之间发生并结束的动作不可恢复。10 ms 是目标周期。扫描任务和 FIFO 已接入，PC 测试不证明实物电平和采样时序。没有双击、组合键或菜单。

## 20. 后续扩展

Phase 4 板测已由开发者执行，逐项结论见[测试记录](TESTING.md)。Phase 5 已完成软件集成，待实测调度、栈和 Heap。宿主 CI 已配置，云端运行待验证。后续独立审查和板测通过后再讨论页面映射、校时、EXTI 和低功耗时基恢复。
