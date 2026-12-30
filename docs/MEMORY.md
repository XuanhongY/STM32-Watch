# STM32F103C8T6 资源基线

## v0.6.0 发布候选对照

使用 GNU Tools for STM32 14.3.1 在隔离源码副本干净构建。各副本使用同一无 Git 元数据回退，避免版本字符串长度影响对照。Debug 为 `-Og -g3`，Release 为 `-Os -g0`，仅最终 Release 候选默认开启 LTO。数据为链接器内存区占用，单位 B。

|阶段|Debug Flash|Debug SRAM|Release Flash|Release SRAM|
|---|---:|---:|---:|---:|
|v0.5.0 · `4a84e92`|56808|16328|49424|16320|
|400 kHz 与诊断，动画前 · `84069e2`|57252|16456|49852|16448|
|微动画完成 · `d3bcb1a`|62968|16752|55244|16728|
|USB 移除 · `1cd6482`|45176|13592|40580|13576|
|v0.6.0 候选，普通 Release 对照|45032|13592|40464|13576|
|v0.6.0 候选，默认预设|45032|13592|34900|13568|

- 动画前后独立相减，Debug 增加 5716 B Flash、296 B SRAM，Release 增加 5392 B Flash、280 B SRAM。I2C 400 kHz 与性能统计单独计入上一行。
- USB 移除释放 Debug 17792 B Flash、3160 B SRAM，Release 14664 B Flash、3152 B SRAM。候选源码开启 LTO 后再释放 Release 5564 B Flash 和 8 B SRAM。
- 候选相对 v0.5.0 净释放 Debug 11776 B Flash、2736 B SRAM，Release 14524 B Flash、2752 B SRAM。
- 标准工作区固件带真实版本信息，Debug 实占 45064 B Flash、13592 B SRAM，余 20472 B 与 6888 B。Release 实占 34936 B Flash、13568 B SRAM，余 30600 B 与 6912 B。SRAM 余量按链接边界统计，运行期栈及堆仍需实板复验。

## Phase 4.9 菜单精简

标准 Debug 使用 Flash 45064 B、SRAM 13592 B，分别剩余 20472 B 和 6888 B。标准 Release（LTO）使用 Flash 34936 B、SRAM 13568 B，分别剩余 30600 B 和 6912 B。与 Phase 4.8 标准构建相比，Debug 释放 144 B Flash，Release 释放 136 B Flash，两套 SRAM 占用相同。六组菜单图标位图仍为 624 B。

## Phase 4.8 Flash 与 LTO

在封存的 Phase 4.7 `1cd6482` 上，使用 ARM GNU 14.3.1 和同一套源码隔离构建。四组均通过链接，最终构建无编译告警。数据单位 B，Flash 与 SRAM 使用链接器内存区口径。相同的版本字符串和工作区状态用于隔离对比。

|方案|.text|.rodata|.data|.bss|Flash|SRAM|相对 A 节省 Flash / SRAM|
|---|---:|---:|---:|---:|---:|---:|---:|
|A · Debug -Og -g3|41824|3052|40|12012|45204|13592|0 / 0|
|B · Release -Os -g0|37388|2888|40|12000|40604|13576|4600 / 16|
|C · Release -Os -g0 -flto|31884|2860|36|11988|35068|13568|10136 / 24|
|D · Release -Oz -g0 -flto|31884|2860|36|11988|35068|13568|10136 / 24|

C 比 B 节省 5536 B Flash 和 8 B 静态 SRAM。D 的编译与链接命令使用 `-Oz`，输出与 C 的 ELF SHA256 一致。正式 Release 选择 C。标准工作区构建带修改标记，Debug 占 Flash / SRAM 45208 / 13592 B，余 20328 / 6888 B；Release 占 35072 / 13568 B，余 30464 / 6912 B。FreeRTOS Heap 和链接预留沿用 Phase 4.7。

首次全 C LTO 在 PendSV 的汇编调用处报 `undefined reference to vTaskSwitchContext`，随后出现 Thumb 重定位错误。根 CMake 显式保留 `vTaskSwitchContext` 和 `pxCurrentTCB`。生成的 `freertos.c` 单文件使用 `-fno-lto`，保留两个空诊断钩子的实际调用和调试断点。启动汇编保持原配置。检查了向量实际地址、PendSV 跳转、SVC/PendSV 的当前任务指针、TIM4 递增 HAL tick、FreeRTOS 的钩子调用、按键和显示诊断符号。LTO 会内联 HAL 回调，并改变部分函数名、断点和单步行为。Debug 保留原调试参数。

### Release 最大符号

以下为方案 C 的 ELF 符号大小。排序忽略零大小别名，按符号归属统计。跨文件内联会把代码计入调用方。资源列为可识别名称的只读对象，字符串池和段对齐另计。

|序号|函数|字节|只读对象|字节|
|---:|---|---:|---|---:|
|1|`WatchApp_Step`|4072|`font`|475|
|2|`main`|1932|`main_icons`|432|
|3|`menu_render`|968|`side_icons`|192|
|4|`__udivmoddi4`|754|`decorations`|56|
|5|`draw_system_detail`|716|`glyphs`|55|
|6|`scan_task`|652|`items`|48|
|7|`WatchApp_Init`|596|`settings_items`|48|
|8|`prvTimerTask`|564|`months.0`|37|
|9|`HAL_I2C_Mem_Write.constprop.0`|532|`defaultTask_attributes`|36|
|10|`gallery_update`|520|`entries`|32|
|11|`transfer`|508|`titles.0`|24|
|12|`Motion_Update`|504|`init_cmd.0`|22|
|13|`date_time_event`|444|`brightness`|20|
|14|`WatchPages_Event`|436|`date_time`|20|
|15|`xQueueReceive`|424|`gallery`|20|
|16|`UIDateTime_Draw.constprop.0`|404|`home`|20|
|17|`HAL_GPIO_Init`|400|`menu.lto_priv.0`|20|
|18|`WatchApp_Wait`|388|`placeholder`|20|
|19|`UIBrightness_DrawFrame`|372|`reset_page`|20|
|20|`menu_event`|356|`screen_off`|20|

### 后续优化候选

- **显示性能统计**。独立关闭已有 `WATCH_UI_TIMING` 选项，实测少用 696 B Flash 和 272 B SRAM。会失去 DWT 帧时序与掉帧信息，正式预设保留。
- **定点除法**。`__udivmoddi4` 的有名实现占 754 B，Release 中由 `Motion_Update` 和 `UI_DrawProgressBar` 路径调用。若能在保持通用 API 范围和边界测试的前提下消除最后一处 64 位除法，可望回收该实现和分发开销。当前仅为符号级估算，不能与两条调用路径体积简单相加。
- **图标与字号**。大、小图标和装饰共 680 B，ASCII 和大字形共 530 B。复用小图标编码理论最多减少大图标表的 432 B，扣除解码和放大代码后才是净收益。静态轮播、动画轮播及大数字裁剪已共享资源，任何合并都需复跑 Golden、动画终帧及裁剪测试。
- **可选页面**。System 详情绘制与 Gallery 更新的独立链接符号为 716 B 和 520 B，提供数量级参考。完整裁剪会同时改变内联及共享依赖，未测得净收益。内部 Flash 余量允许保留现有页面。
- **库依赖**。ELF 无 `printf`、`sprintf`、`snprintf` 或浮点运算助手。保留整数 UI 绘制、`memcpy`、`memcmp`、`memset`、`strlen` 和 FreeRTOS 的 `pvPortMalloc`。MAP 确认仅宿主的菜单备选布局、Gallery 演示安装入口及未引用 HAL 函数未占用正式 Flash。参与编译的供应商文件大小不能折算为可回收 Flash。

## Phase 4.7 移除 USB CDC

以 Phase 4.6 本地封存 `d3bcb1a` 的源码为基线，使用同一套 ARM GNU 14.3.1 干净构建。Debug 为 `-Og -g3`，Release 为 `-Os -g0`。下表来自同一口径的 ELF、MAP 和链接器内存区，单位 B。Flash 总量包含向量及链接对齐，SRAM 总量包括静态 FreeRTOS Heap 和链接预留。

| 预设 | .text 前 → 后 | .rodata 前 → 后 | .data 前 → 后 | .bss 前 → 后 | Flash 前 → 后 | SRAM 前 → 后 |
|---|---:|---:|---:|---:|---:|---:|
| Debug | 58816 → 41824 | 3408 → 3056 | 488 → 40 | 14724 → 12012 | 63000 → 45208 | 16752 → 13592 |
| Release | 51276 → 37388 | 3220 → 2892 | 488 → 40 | 14704 → 12000 | 55272 → 40608 | 16728 → 13576 |

Debug 释放 Flash 17792 B、SRAM 3160 B，剩余 20328 B 和 6888 B。Release 释放 Flash 14664 B、SRAM 3152 B，剩余 24928 B 和 6904 B。释放来源包括 USB 中间件、HAL PCD、描述符和收发缓冲、CDC 类内存、日志缓冲及格式化代码。ELF 中仍有三个指向 `Default_Handler` 的芯片向量弱别名。FreeRTOS Heap、任务栈、链接预留均沿用前一阶段，实际栈水位与冷启动时间待实板采样。历史表格保留在下文。

## v0.5.0 发布准备

Phase 3G 在独立空目录构建，使用 ARM GCC 14.3.1。提交前工作区标记为 Modified，Debug 和 Release 的占用与下表 3F 优化后一致。DebugFull（-O0 -g3）请求 88196 B Flash、16328 B SRAM，超出 65536 B Flash 上限 22660 B，链接失败，不能用于上板。版本字符串、工作区标记和编译器版本可能影响最终 Flash 字节数。以同次 ELF 和 MAP 为准。

## Phase 3F SRAM 审计

基线为 Phase 3E-2 软件内容（本地提交 `46496fc`，实板功能验收 PENDING）。ARM GCC 14.3.1，单位 B。比较标准预设的 Watch.elf 和 Watch.map，使用 `arm-none-eabi-size -A`、`arm-none-eabi-nm -S --size-sort` 和链接符号 `__watch_flash_used`、`__watch_ram_used`。以下为链接占用，包含预留。下文其他阶段的数字仅作历史对照。

|构建|Flash|.data|.bss|._user_heap_stack|SRAM / 20480|余量|
|---|---:|---:|---:|---:|---:|---:|
|Debug 前|56844|488|16608|1536|18632 (90.98%)|1848|
|Debug 后|56840|488|14304|1536|16328 (79.73%)|4152|
|Release 前|49456|488|16596|1540|18624 (90.94%)|1856|
|Release 后|49452|488|14292|1540|16320 (79.69%)|4160|

两种构建的 .tdata、.tbss 都为 0。Release 预留段含 4 B 对齐。Flash 减少的 4 B 对应 `CDC_Transmit_FS` 指令长度变化，剩余 Debug 8696、Release 16084 B。两个预设的 RAM 符号均仅下列三项变小。

|对象|前 → 后|节省|依据与限制|
|---|---:|---:|---|
|UserRxBufferFS|1024 → 64|960|CDC FS 初始化和重新挂接均收一个 OUT 包，接收回调立即复用。配置检查要求 PCD_SPEED_FULL。|
|UserTxBufferFS|1024 → 128|896|唯一调用方 Log_Printf 一次最多 127 B（含换行），保留独立在途副本、BUSY 与长度检查。超过 128 B 的单次调用会失败，新增发送方须复核。|
|USBD_StrDesc|512 → 64|448|四个 ASCII 字符串按 2 × 字符数 + 2 转换，最长产品名占 44 B，序列号另有 26 B。|

在 CubeMX USER CODE 中覆盖默认值，保留生成标记。编译断言约束日志容量和四个描述符。隔离副本用 129 B 日志配置和 32 字符产品名验证，均触发预期编译错误。重新生成后需核对上述三个 ELF 符号及 USB 枚举，实际 CubeMX 再生成待验证。

### SRAM 对象排名

按符号大小排序，Debug 和 Release 相同。同大小顺序可互换，未把堆内对象或链接器预留另列入排名。

|排名|优化前（B）|优化后（B）|
|---:|---|---|
|1|ucHeap 5120|ucHeap 5120|
|2|pxReadyTasksLists 1120|pxReadyTasksLists 1120|
|3|UserTxBufferFS 1024|Timer_Stack.0 1024|
|4|UserRxBufferFS 1024|oled_pixel_store 1024|
|5|Timer_Stack.0 1024|scan_stack 768|
|6|oled_pixel_store 1024|hpcd_USB_FS 728|
|7|scan_stack 768|hUsbDeviceFS 708|
|8|hpcd_USB_FS 728|mem.0（CDC 类静态内存）544|
|9|hUsbDeviceFS 708|Idle_Stack.2 512|
|10|mem.0 544|__sf 312|
|11|USBD_StrDesc 512|storage（按键 FIFO）256|
|12|Idle_Stack.2 512|ucStaticTimerQueueStorage.1 160|
|13|__sf 312|index（Gallery）132|
|14|storage 256|UserTxBufferFS 128|
|15|ucStaticTimerQueueStorage.1 160|log_buffer 128|
|16|index 132|Timer_TCB.1 92|
|17|log_buffer 128|scan_tcb 92|
|18|Timer_TCB.1 92|Idle_TCB.3 92|
|19|scan_tcb 92|hspi2 88|
|20|Idle_TCB.3 92|hi2c1 84|

### 分配口径与调用链

|任务|栈元素 × 4 B（前后相同）|TCB（净大小）|来源|优化前实板最低剩余栈|
|---|---:|---:|---|---:|
|defaultTask / WatchApp|512 × 4 = 2048|92|heap_4 动态|1504|
|KeyScanTask|192 × 4 = 768|92|静态|616|
|Idle|128 × 4 = 512|92|静态|PENDING|
|Timer|256 × 4 = 1024|92|静态|PENDING|

- `configTOTAL_HEAP_SIZE` 前后均 5120，ucHeap 已计入 .bss。按 heap_4 的 8 B 分配头及 8 B 对齐，defaultTask 栈 2056、TCB 104、日志互斥量 88，合计 2248。Debug 起点 0x20000F54，首尾对齐及哨兵占 16，推算余 2856，与实板相符。Release 起点 0x20000F50，哨兵占 8，同等分配推算余 2864，未实测。不可重复加算这些堆内对象。
- 静态按键队列 32 × 8 + 80 控制块，句柄 4，三键状态 48，key_diag 76。Timer 命令队列 10 × 16 + 80 控制块。56 个就绪链表 1120，队列注册表 64，两个定时器链表 40，两个延时、挂起、待就绪和待清理链表共 100。对象均已在静态用量内。栈溢出检查级别 2，分配失败钩子启用，两处回调目前没有故障处置逻辑。
- 链接脚本预留 newlib 堆 512 和 MSP 1024。_sbrk 从 _end 向上增长，限制为 _estack 减去 MSP 预留。newlib-nano 格式化路径链接了 _malloc_r 和 _sbrk，本次 __sbrk_heap_end 读到空指针，仍保留预留。
- OLED 只有一份显存。Gallery 读状态 16、索引 132，按页使用已有局部 128 B，未缓存整扇区。日志格式化和异步发送生命周期不同，不能合并。菜单、图标和字库已使用只读资源。USB 回调表和配置描述符沿用中间件可写接口。两份编辑器状态各 24 B，复用涉及跨页恢复，收益小。未改变诊断、任务配置、链接脚本或栈上缓冲。

分别复用两个 compile_commands.json 的 82 条 C 编译命令，加 `-fstack-usage` 并重定向对象到 `build/3f-su/<预设>`。对照 `arm-none-eabi-objdump -d` 的直接 BL 调用，以下是路径示例的 .su 帧相加，不代表最坏栈深。

|调用路径或单帧|Debug|Release|
|---|---:|---:|
|StartDefaultTask → WatchApp_Step → 设置存储 → W25QXX → SPI 等待（Debug 保存，Release 轮询）|400|360|
|scan_task → 队列发送 → xTaskResumeAll → xTaskIncrementTick → 链表操作|160|176|
|gallery_update 单帧|144|152|
|Log_Printf 单帧|28|44|
|Idle / Timer 入口单帧|8 / 16|8 / 56|

回调、尾调用、库内部帧、内联汇编、异常入栈和上下文切换需另核。USB 中断主要使用 MSP，Debug 从 USB_LP_CAN1_RX0_IRQHandler 到 USB_WritePMA 的一条直接路径为 160 B。静态路径不保证实际触发，栈填充水位也可能漏计未写入的局部空间。

### 实板采样与复验

优化前通过 ST-Link SWD HOTPLUG 只读采样。板上 56844 B 与原 Debug BIN 仅偏移 0x10C～0x10F 的向量表后对齐空隙不同。采样时 10060 次扫描，最大间隔 10 ms，超期 0，生成、入队、消费各 47，队列峰值 1/32，连发丢弃和关键丢弃均 0，没有独立的队满计数。Heap 当前 / 历史最小均 2856 B，任务栈见上表。运行中各字段非原子快照，负载覆盖未知。优化后实测均为 PENDING，变量地址已变，必须使用对应 ELF。

1. 用匹配的固件与符号，在 VS Code WATCH 观察 `key_diag.app_stack_min_words * 4`、`key_diag.key_stack_min_words * 4`、`key_diag.heap_free_bytes`、`key_diag.heap_min_bytes`，启动采样稳定后取值。
2. 分别进行至少 10 分钟正常和故障压力。覆盖 USB 枚举、读取设备字符串、连续发送 63/64/65/128 B 到设备、日志连发、主机停止读取和断连重连。检查无异常重启、无日志内容串改、重连可恢复。
3. 同时操作三键、切换 Gallery、熄屏唤醒、日期编辑取消、设置与复位弹窗，覆盖 OLED 和存储离线恢复。记录 `key_diag.queue_high_watermark`、`key_diag.repeat_dropped`、`key_diag.critical_dropped`、`key_diag.scan_deadline_miss`。要求关键事件零丢失、堆无持续下降、无栈溢出和显示回退。保留每轮水位与持续时间，未完成压力复验前不缩减堆栈。

## 当前固件预设

以下均为本地 ARM GCC 14.3.1 干净构建结果，单位 B。默认 Debug 使用 -Og -g3，DebugFull 使用 -O0 -g3，Release 使用 -Os -g0。实际编译数据库与 Ninja 命令均已核对，C 与 ASM 各只有一个优化等级。两种调试配置定义 DEBUG，Release 仅 ASM 沿用 NDEBUG。FreeRTOS configASSERT 未改。DebugFull 仍受原链接脚本限制，CI 保持 Debug 和 Release 两套。

|阶段与预设|Flash|SRAM|.text|.rodata|.data|.bss|
|---|---:|---:|---:|---:|---:|---:|
|v0.3.0 Debug|61952|18160|60124|1064|484|16136|
|v0.3.0 Release|32544|18160|30756|1016|484|16132|
|调整后 Debug|38256|18168|36428|1064|484|16140|
|调整后 DebugFull|61952|18160|60124|1064|484|16136|
|调整后 Release|32544|18160|30756|1016|484|16132|
|SPI2 Debug|38664|18256|36836|1064|484|16228|
|SPI2 DebugFull|62528|18248|60700|1064|484|16224|
|SPI2 Release|32956|18248|31168|1016|484|16220|

仅恢复 SPI2 及片选初始化后，三套固件分别增加 408、576、412 B Flash，SRAM 均增加 88 B。Debug 剩余 26872 B Flash 和 2224 B 静态 SRAM，DebugFull 仅余 3008 B Flash。以上未包含外置 Flash 收发或缓存。

[main CI 52057086423](https://github.com/Zeppel11111/STM32-Watch/actions/runs/52057086423) 对 v0.3.0 的旧 Debug、Release 分别使用 63552、34364 B Flash，均占 18160 B SRAM。工具链版本、预编译库和链接布局可能影响差异，尚未逐对象归因。不能据此推断新预设的云端数字。

GCC -fstack-usage 对 Debug / DebugFull / Release 给出的单函数帧分别为 scan_task 40 / 64 / 64 B、WatchApp_Step 24 / 24 / 40 B、Log_Printf 28 / 44 / 44 B。内联和调用链会改变总深度，须按下文方法实测。优化可能使单步跳行、局部变量不可见。板测要复核断点、RTC 复位、OLED 局刷、USB 断连、按键长按及扫描间隔。

## 历史数据 · v0.3.0

下列状态 A、B、符号排名和实验均使用调整前的预设名称。原 Debug 对应现在的 DebugFull。

## 状态 A · Button Phase 5，PA7，无 SPI2

本地 ARM GCC 14.3.1，根预设干净构建。下表单位均为 B，容量来自 STM32F103XX_FLASH.ld。数字是链接结果，不能推算运行时最小可用堆或栈。

|项目|Debug|Release|
|---|---:|---:|
|Flash 已用 / 65536|61952 (94.53%)|32544 (49.66%)|
|Flash 剩余|3584|32992|
|SRAM 已用 / 20480|18160|18160|
|SRAM 剩余|2320|2320|
|.isr_vector|268|268|
|.text|60124|30756|
|.rodata|1064|1016|
|.init_array + .fini_array|8|8|
|.data，Flash 初值和 RAM 运行副本|484|484|
|.bss|16136|16132|
|._user_heap_stack|1536|1540|

用 objdump 的 LMA 核对 Flash 末端，向量表后有 4 B 对齐。RAM 在 .data 后有 4 B 对齐，链接脚本预留 C 堆 512、MSP 1024，Release 预留段还含 4 B 对齐。GNU size 汇总的 bss 包括预留段，不能直接当作 .bss。MSP 从 0x20005000 向下增长，链接预留不强制限制峰值。相比同工具链 Phase 4，Debug 增加 2596 Flash / 1328 RAM，Release 增加 1404 / 1336。

## 为什么 Debug 更大

编译数据库和 Ninja 链接命令使用 Cortex-M3、-ffunction-sections、-fdata-sections、nano.specs、--gc-sections。Debug 为 -O0 -g3，Release 为 -Os -g0。调试信息不烧入 Flash。回收未引用段仍会保留被调用函数中的展开代码。两者 .text 相差 29368 B，尤其是 USB 寄存器操作。优化还会内联并改变符号归属，不能逐一把函数差额累加成优化收益。

MAP 中按输入对象路径统计从 .text 到 .data 的匹配项，Debug / Release 分别为 Drivers 26549 / 11325、FreeRTOS 12766 / 7853、USB 8815 / 4121、BSP/OLED 3281 / 1835、App 2208 / 1377、BSP/RTC 1858 / 1160、Components 1727 / 987、Core 1354 / 900、其余 3057 / 2983。此口径含初始化镜像，排除向量表及未归属填充。

隔离副本只替换 Debug 的 -O0 为 -Og，保留 -g3，实链 38256 / 18168，Flash 减少 23696，RAM 增加 8。可作为独立调试预设候选，仍需检查单步、变量可见性、扫描时序及栈峰值。正式预设未变。

## 最大符号

按 ELF 的 VMA 和 nm -S --size-sort，按地址合并别名，排除无大小标号。RAM 两套前 20 相同。Flash 仅列常驻 Flash 的符号，.data 初值已计入总量。局部符号数字后缀可能随编译器变化。

|#|RAM Debug / Release|Flash Debug|Flash Release|
|---:|---|---|---|
|1|`ucHeap` 5120|`USB_EPStartXfer` 5986|`HAL_PCD_IRQHandler` 2484|
|2|`pxReadyTasksLists` 1120|`HAL_PCD_EP_DB_Transmit` 2036|`USB_EPStartXfer` 1122|
|3|`UserTxBufferFS` 1024|`PCD_EP_ISR_Handler` 1950|`HAL_RCC_OscConfig` 824|
|4|`UserRxBufferFS` 1024|`USB_ActivateEndpoint` 1918|`USB_ActivateEndpoint` 704|
|5|`Timer_Stack.0` 1024|`HAL_RCC_OscConfig` 1284|`USBD_StdDevReq` 656|
|6|`oled_buffer` 1024|`USB_DeactivateEndpoint` 984|`_printf_i` 588|
|7|`scan_stack` 768|`HAL_GPIO_Init` 776|`prvTimerTask` 496|
|8|`hpcd_USB_FS` 728|`USBD_GetDescriptor` 718|`_svfprintf_r` 496|
|9|`hUsbDeviceFS` 708|`USBD_StdEPReq` 710|`font` 475|
|10|`mem.0` 544|`HAL_I2C_Init` 648|`HAL_GPIO_Init` 424|
|11|`USBD_StrDesc` 512|`HAL_PCD_IRQHandler` 608|`USB_DeactivateEndpoint` 422|
|12|`Idle_Stack.2` 512|`HAL_I2C_IsDeviceReady` 604|`WatchRTC_Init` 420|
|13|`__sf` 312|`_printf_i` 588|`WatchApp_Step` 420|
|14|`storage` 256|`xQueueSemaphoreTake` 544|`xQueueSemaphoreTake` 384|
|15|`ucStaticTimerQueueStorage.1` 160|`HAL_PCD_EP_DB_Receive` 538|`xQueueGenericSend` 356|
|16|`log_buffer` 128|`xQueueGenericSend` 516|`scan_task` 352|
|17|`Timer_TCB.1` 92|`HAL_I2C_Mem_Write` 500|`HAL_I2C_IsDeviceReady` 344|
|18|`scan_tcb` 92|`_svfprintf_r` 496|`HAL_I2C_Init` 336|
|19|`Idle_TCB.3` 92|`HAL_PCD_Init` 492|`xQueueReceive` 318|
|20|`hi2c1` 84|`HAL_TIM_IRQHandler` 480|`HAL_RCC_ClockConfig` 312|

mem.0 归属 USB_DEVICE/Target/usbd_conf.c。CDC 两个 1024 B 缓冲分别用于接收和异步发送，128 B 日志格式化区会复制至 TX，传输期间不能复用在途数据。OLED 1024 B 单显存、只读 ASCII 字库 475 B。日志引入 newlib-nano 的 snprintf / vsnprintf 和整数格式化，ELF 可见 _malloc_r，未见浮点 printf 实现。符号存在不证明某条路径实际分配内存。

## FreeRTOS 与实测方法

- heap_4 的 ucHeap 已包含在 .bss。defaultTask 请求 512 个 32 位元素即 2048 B 和动态 TCB，还涉及分配头及对齐。不能把 5120 减去栈大小当实际剩余。Idle 和 Timer 的静态栈分别为 512、1024。
- KeyScanTask 静态栈 192 个元素即 768 B，TCB 92，FIFO 控制块 80，数据 32 × 8 = 256，三个按键共 48，队列句柄 4，key_diag 76。其他状态、对齐和符号见 [Button 资源表](BUTTON.md)。56 个优先级的就绪链表占 1120 B，调整会影响 CMSIS 兼容性。
- Debug 启动至少 5 秒，正常操作、三键连发、跨分刷新、USB BUSY、OLED 失联及 RTC 重试各记录负载和时长，正常与故障压力各至少 10 分钟。暂停后看 key_diag.heap_free_bytes、heap_min_bytes，分别来自 xPortGetFreeHeapSize 和 xPortGetMinimumEverFreeHeapSize。用 key_diag.key_stack_min_words 和 key_diag.app_stack_min_words 各乘 4 得历史最低剩余字节，来自 uxTaskGetStackHighWaterMark。首次采样前的 0 无效。
- 同时记录 key_diag.queue_high_watermark、critical_dropped、repeat_dropped、max_scan_interval_ms、scan_deadline_miss、max_device_step_ms。详见 [H5 用例](TESTING.md)。调试器暂停会扰动时序，字段各自单写，整组并非原子快照。MSP 峰值需独立跟踪。上述运行时值均待板测。

## 状态 B 和预算

隔离再生成的 SPI2 初始化实链 Debug 62528 / 18248，Release 32956 / 18248。相对 A 增量分别为 576 / 88 和 412 / 88。仅含外设初始化，未实现 Flash 通信。B 剩余 Debug Flash 3008，Release 32580，静态 SRAM 2232。

- P0 保留真实容量与链接检查。未发现可直接删除的闲置大对象或已证实多余的 HAL 模块。若 Debug 超限、堆栈接近耗尽或关键事件丢失，先定位再扩展。不得挪用 MSP 或凭静态结果削减 5120 B 堆。
- P1 建议只读识别阶段新增静态 RAM 不超过 64 B、Debug Flash 目标 2 KiB，实际以引入 HAL 收发后的 MAP 为准。先测堆栈和 CDC 最大报文长度。缩减两个 1024 B 缓冲到 512 B 理论释放 1024 B，但会改变协议容量，须验证分包、断连、重枚举和在途数据。先审计日志格式化调用，再评估精简收益。
- P2 建议 PageManager 控制状态 128 B，后续设置一个互斥使用的 256 B 工作区，供 32 B 字模、128 B OLED 页或 256 B Flash 页分时使用。小游戏场景可试算 512 B 共用区替代该 256 B 区，退出后归还，禁止 DMA 在途切换。按 64 + 128 + 512 试算 B 还余 1528 B，未含代码引入的新静态对象、对齐和栈峰值。只读表用 const 并核对 .rodata。按需流式绘制到已有 OLED 接口，不复制全屏或整扇区。

## UI Phase 2A · ARM GCC 14.3.1

Phase 1 基线为 `3dd42fa`。下表为同一工具链干净链接的字节数。Flash 和 SRAM 总量以链接器为准，含相应的向量、对齐和预留。

| 构建 | .text | .rodata | .data | .bss | Flash | SRAM |
|---|---:|---:|---:|---:|---:|---:|
| Phase 1 Debug | 41036 | 1368 | 484 | 16464 | 43168 | 18488 |
| Phase 2A Debug | 41040 | 1368 | 484 | 16464 | 43172 | 18488 |
| Phase 1 Release | 34876 | 1308 | 484 | 16456 | 36956 | 18480 |
| Phase 2A Release | 34876 | 1308 | 484 | 16456 | 36956 | 18480 |
| Phase 2A Release，保留图形入口 | 35452 | 1308 | 484 | 16456 | 37532 | 18480 |

默认 Debug 余 22364 B Flash、1992 B SRAM，Release 余 28580 B Flash、2000 B SRAM。可选诊断目录 `build/ui2a-linked` 通过链接器 `-u` 保留 UI_DrawListItem、UI_DrawPageIndicator、OLED_DrawBitmap、OLED_GetPixel、OLED_InvertArea，用于测量尚未接入页面的代码。该 Release 增量为 576 B Flash、0 B SRAM，余 28004 B Flash、2000 B SRAM。实际接入页面后仍需统计图标、菜单表及应用代码。

唯一 1024 B OLED 显存移动到 OLED_Pixels.c，最终 ELF 中符号为 `oled_pixel_store`。新增绘制路径无静态缓冲或局部数组。已有路径的显式局部数组包括 Gallery 的 128 B 页缓冲、ImageStore 的 128 B 擦除检查缓冲及 OLED_DrawUInt 的 11 B 数字缓冲。上述大小不代表调用栈峰值。任务栈运行时水位为 PENDING。

Phase 1 和 Phase 2A DebugFull 均请求 69280 B Flash，超限 3744 B，RAM 请求 18488 B。失败诊断位于 `build/DebugFull/phase2a-build.log`。

## UI Phase 2B · 单套菜单资源

Phase 2A 提交 `b9ff648` 作为基线。ARM GCC 14.3.1 的默认 Debug 和 Release 链接用量与 Phase 2A 完全一致。默认固件裁剪未调用的菜单和图标。DebugFull 仍请求 Flash 69280 B、SRAM 18488 B，Flash 超限 3744 B，见 `build/DebugFull/ui2b-build.log`。

| Release 诊断构建 | .text | .rodata | .data | .bss | Flash | SRAM |
|---|---:|---:|---:|---:|---:|---:|
| Phase 2A 强制保留绘图入口 | 35452 | 1308 | 484 | 16456 | 37532 | 18480 |
| Phase 2B 加单套 B 菜单和图标 | 36188 | 2116 | 484 | 16456 | 39076 | 18480 |
| 增量 | +736 | +808 | 0 | 0 | +1544 | 0 |

同口径诊断链接为 Phase 2A 原有强制保留符号再加 `UIMainMenu_Draw`、`UIMainMenu_Definition`。相比默认 Release，提前保留绘图和菜单共增加 Flash 2120 B。三套对比入口由 Host 专用编译定义启用，诊断 ELF 核对无该入口。余量为 Flash 26460 B、SRAM 2000 B。

通过 ELF 符号验证主图 432 B、侧图 192 B，净尺寸 624 B。七枚装饰净尺寸 33 B，装饰描述表 56 B，均为只读数据。新增绘图没有大局部缓冲。GCC `-fstack-usage` 报告 UIMainMenu_Draw 单帧 32 B、OLED_DrawBitmap 单帧 56 B，此数据不代表调用链深度或任务高水位。运行时栈和 OLED 实板时序为 PENDING。

## UI Phase 2C · 正式页面

ARM GCC 14.3.1，Phase 2B 基线 `2d60b8b`。默认开启 WATCH_UI_TIMING。

| 固件 | .text | .rodata | .data | .bss | Flash | SRAM |
|---|---:|---:|---:|---:|---:|---:|
| Debug | 42664 | 2200 | 484 | 16484 | 45636 | 18512 |
| Release | 36240 | 2120 | 484 | 16480 | 39132 | 18504 |

Release 相对 Phase 2B 保留单套 B 菜单的参考构建，Flash 增加 56 B，SRAM 增加 24 B，符合本阶段预算。相比裁剪菜单的 Phase 2B 默认固件，正式 Release 增加 2176 B Flash 和 24 B SRAM。24 B 包括 20 B 显示计时快照、菜单游标替换及链接对齐的净变化。Flash / SRAM 余量为 Debug 19900 / 1968 B，Release 26404 / 1976 B。

DebugFull 请求 Flash 72792 B、SRAM 18512 B，比封存基线增加 3512 / 24 B。Flash 超限 7256 B，未生成该配置的可用固件。RTOS 堆和栈的真实低水位、总线耗时均待测。诊断步骤见 [HUI 验收表](TESTING.md#hui-硬件验收)。

## Settings 二级导航

本地 ARM GCC 14.3.1 独立构建。相对 Phase 2C，Debug 为 46168 B Flash、18512 B SRAM（+532 / 0 B），Release 为 39640 B Flash、18512 B SRAM（+508 / +8 B）。新增状态为一份 Settings 游标，静态 SRAM 净增量包含链接布局影响。DebugFull 请求 73548 B Flash，超限 8012 B。运行时水位待测。

## 复核

对 Debug、DebugFull、Release 依次执行以下命令，替换对应目录名。结合 build/Debug/Watch.map 的 Memory Configuration 和输出段复核。

~~~sh
cmake --preset Debug
cmake --build --preset Debug --clean-first --verbose
arm-none-eabi-size -A build/Debug/Watch.elf
arm-none-eabi-objdump -h build/Debug/Watch.elf
arm-none-eabi-nm -S --size-sort build/Debug/Watch.elf
~~~
