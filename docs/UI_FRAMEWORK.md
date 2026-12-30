# 页面框架与 Gallery

`PageManager` 是纯 C11 的四层定长页面栈。页面表可选实现 Enter、Exit、Event、Update、Render。Push 暂停原顶层并进入下一页，Pop 恢复上一页，BackToHome 回到根页。根页拒绝 Pop，满栈拒绝 Push，同一页禁止重复入栈。Enter、Exit 只更新页面内状态。Event 可以切页，每个事件只交给收到事件时的顶层页。所有回调由现有 WatchApp 任务调用。

| 页面 | UP / DOWN 短按 | OK 短按 | OK 长按 |
|---|---|---|---|
| Home | 无操作 | 打开 Menu | 无操作 |
| Menu | 六项图标循环，支持连发 | 打开所选页 | 回 Home |
| Settings | 四行窗口，到端停止 | 打开所选页 | 回 Menu |
| System | 列表到端停止 | 进入详情或切换 Memory 分页 | 回列表或来源页 |
| Gallery | 上一张 / 下一张，循环 | 无操作 | 回 Menu |

切页后丢弃同一扫描时间戳剩余事件，旧页已按住的键等到释放或恢复消息后才重新接收。方向键短按或连发移动菜单，Gallery 只按短按翻图。唤醒时丢弃整组按键直到全部释放。Home 继续使用 WatchFace 的局部刷新。切页和显示恢复时作废快照，回 Home 首帧全刷。

Gallery 进入时识别芯片，分批读取槽位头并显示扫描提示，每轮最多 8 个头，在两个槽之间检查是否已耗时 2 ms。切换只在位图中导航。读取分为每轮一页，通过 OLED_SetPage 复制 128 B 到私有显存。所有页的 CRC 确认后才同步到 OLED。空分区、Flash 离线、图片头错误及 CRC 错误各有文字提示。OLED I2C 写失败后重试整帧，重新初始化清空显存时重新读图。Gallery 离开后再次进入会重新扫描。

扫描、加载及演示安装在进行时使用 10 ms 等待预算，每轮仍收按键并更新 RTC。器件内部擦除期间每轮采一次状态，轮间应用可以工作。HAL SPI、现有 I2C 全刷仍是同步调用，设备异常、调度及总线等待可能增加实际延迟。以 `key_diag` 的队列峰值、关键丢弃、最大间隔、最大耗时和栈水位进行板测。

## 显式安装演示图片

日常固件的 CMake 选项 `WATCH_GALLERY_DEMO` 默认为 OFF。使用独立构建目录生成演示固件。

~~~powershell
cmake --preset Debug -B build/GalleryDemo -D WATCH_GALLERY_DEMO=ON
cmake --build build/GalleryDemo
~~~

在准备好的开发板上由操作人烧录 `build/GalleryDemo/Watch.elf`。先正常开机，保持 Home，连接调试器并将 `gallery_demo_request` 写成 `0x47414C31`，然后继续运行。观察 `gallery_demo_result`。0 为 IMAGE_OK，1 为 IMAGE_PENDING，8 为 IMAGE_OCCUPIED。其他值见 ImageStore.h。安装器每次上电最多尝试一次，启动时请求清零。它重新核对 JEDEC ID，只接受整扇区空白的槽 0，流程不发擦除指令。成功后打开 Gallery 查看像素机器人。断电重启后直接进入 Gallery 验证持久化，可换回日常固件继续读取。

目标槽占用时保留原内容，使用人工确认的空白 Flash 执行样图验收。通过逻辑分析仪可识别 `06`、`05`、`02`、`03`，最后一条编程应写槽首加 0x14 处的提交标记。正常启动和浏览只使用读取命令。

## 导航与输入

- [UIEvent](../App/Pages/UIEvent.h) 位于应用输入边界。UIEvent_Accept 先处理每条 FIFO 消息，切页成功后调用 UIEvent_OnTransition。屏障包含切页时以及同 tick 后续消息中的按住键，直至 RELEASE 或 SYNC 修复状态。释放包按更新前的屏障判断，避免连带 SHORT/LONG 穿透。SYNC 自身不产生动作。WatchPages 负责把通过过滤的消息交给当前页面。
- 通用 UIEvent_Map 将一条获准的 KeyEvent_t 映射为至多一个枚举值。UP/DOWN 的 PRESS 对应 PREV/NEXT，REPEAT 对应 PREV_REPEAT/NEXT_REPEAT，SHORT、LONG 和释放不再移动。OK 的 LONG 优先于 SHORT，同时带 RELEASE 仍产生 BACK 或 CONFIRM。普通释放、无效编号和空消息返回 NONE。实际菜单通过 move_cursor 单独判定方向键 SHORT 和 REPEAT，忽略 PRESS，防止重复步进。
- [MenuModel](../Components/MenuModel/MenuModel.h) 只依赖标准 C。static const MenuDef 引用 MenuItem 表，每项包含 label、id 和 disabled。MENU_ICONS 最多六项，循环移动。MENU_LIST 最多 255 项，窗口四行，边界停止。MenuModel_Move 只接受 −1/+1，跳过禁用项，至多查 count−1 项，返回 true 才需重绘。MenuModel_Current 在无可用选择时返回 NULL。
- 首次创建菜单会话调用 MenuModel_Init 选择首个启用项。每张固定表单独保存 MenuCursor 的 selected 和 first 两个索引，退出时保留。父页再次 enter 时复用游标或用 MenuModel_Restore 恢复快照，修正窗口并保证选项可见。选项失效回退至首个可用项，空表或全部禁用时返回 false。快照仅适用于同一张表。一级菜单、Settings 和 About 各保存一份游标。About 内切换列表和详情视图，复用页面过渡和输入屏障。
- 复用四层 PageManager。PageManager_Event 现在需要可写管理器，拒绝嵌套派发，同一回调最多成功导航一次。PageManager_PushById 接收页面指针表、实际项数和索引，拒绝越界和空入口。enter/exit 仍不得发起导航。
- ARM GCC 14.3.1 的 sizeof 单位为 B。MenuItem 8，MenuDef 8，MenuCursor 2，UIEvent 1，UIEventGate 8，KeyEvent_t 8，Page 和 PageManager 各 20。枚举大小与工具链有关，不用于传输。详见[本地回归](TESTING.md)。

## 后续 UI 扩展设计

[路线图](ROADMAP.md) · [像素布局](UI_DESIGN.md) · [现有 PageManager](../Components/PageManager/PageManager.h) · [页面调用方](../App/Pages/WatchPages.c)

现有栈适合 Home → 一级菜单 → 二级菜单 → 业务页。当前 Menu 使用静态菜单表与游标，Gallery 每次进入重建索引。现有回调没有页面实例参数、恢复原因或局刷矩形，且禁止相同 Page 指针重复进栈。保留四层上限。更深分类用同一列表内的有限目录历史，超出产品深度的配置在测试时拒绝。

~~~mermaid
flowchart TD
    K[现有 KeyScanTask] --> Q[现有 FIFO]
    Q --> W[WatchApp_Wait]
    W --> E[WatchPages 输入过滤与 UIEvent]
    E --> O{有模态框}
    O -->|是| D[Dialog]
    O -->|否| P[现有 PageManager 顶页]
    P --> M[MenuModel 与 ValueEditor]
    M --> V[IconMenu 或 ListMenu]
    A[WatchApp_Step] --> U[时间服务及顶页 Update]
    U --> R[Render 与覆盖提示]
    V --> R
    R --> B[现有 OLED 显存及统一刷新]
    G[ImageStore 分页读取] --> R
~~~

### 职责与拟议数据

| 单元 | 建议形式 | 状态或操作 |
|---|---|---|
| PageManager | 直接复用 | Init、Current、Push、Pop、BackToHome、Event、Update、Render。导航返回 false 时保持原页 |
| UIEvent | WatchPages 入口的可测试转换函数 | 动作由枚举表示，时间戳与来源键仍由 8 B KeyEvent_t 携带 |
| MenuModel | 独立纯 C 逻辑 | static const 菜单表，每张表仅保存选择和首个可见项 |
| IconMenu / ListMenu | 同一菜单绘制文件的两个视图 | 共用选择模型，前者画相邻项，后者画可见窗口。一级和二级各一个不同的静态 Page |
| ValueEditor | 纯 C 编辑器 | 原值、草稿、范围、步长和当前字段。按字段校验，提交由 App 执行 |
| ProgressBar / Switch | 无状态绘制函数 | 范围为零时画空条，进度先钳位再扩大整型计算。开关同时标 ON/OFF |
| Dialog / Toast | WatchPages 内单个覆盖层 | 模态框独占输入，默认取消。提示按时间自动消失，不抢键，模态框优先 |
| Animation | 小型时间插值函数 | 起始时间、时长和起止位置。到期直接落到目标，不建引擎 |

### Phase 2 渲染接口建议

Phase 2A 共享的图形路径为 `UIWidgets → OLED_GFX / OLED_Text → OLED_Pixels`。OLED_Pixels 持有一份 1024 B 显存。OLED.c 单独管理 SH1106 页游标及 I2C，WatchApp 负责何时同步到屏幕。宿主测试调用同一绘制路径，另用 I2C 模拟器验证表盘全刷、秒位局刷和 Gallery 原生页写出。[PixelSoft 规范](UI_DESIGN.md)

IconMenu_Draw 和 ListMenu_Draw 只读 MenuDef 与 MenuCursor，由 App 传入上次成功展示的游标及是否强制刷新标记。输出变化区域，交由 WatchApp 统一写屏。首次显示或快照失效重绘整页，焦点变化只更新受影响的区域，窗口滚动重画列表区。空表显示 Empty 并允许返回。后续再补 Editor_Adjust 和 Animation_Step。

### 生命周期与输入顺序

1. Push 先检查深度及重复页，再调用旧页 exit、新页 enter。Pop 调用顶页 exit，随后对恢复页再次 enter。BackToHome 只退出当前顶层并再次进入根页，已被覆盖页此前已 exit。enter/exit 不发导航。前台临时内存在 exit 时释放所有权，菜单游标独立保留，恢复时重绘。新会话从第一项开始，同次开机重开一级菜单建议保留选择。
2. 沿用同 tick 屏障和旧页按住位图。先处理 RELEASE/SYNC 对屏障的修复，再给原顶页至多一个动作。SHORT 与 RELEASE 同包时保留 SHORT，LONG 优先。OK 长按仅返回一次，后续释放不确认。弹窗开闭和唤醒也应用屏障，唤醒首键只亮屏。Dialog 消费后无下传。
3. 新菜单 UP/DOWN 短按在 SHORT 时步进，800 ms 的 LONG 不移动，默认 950 ms 首次 REPEAT，后续间隔 150 ms。未来连续积压时可合并相邻同方向 REPEAT，不跨确认或返回。Gallery 沿用短按。切页清除待执行动画与合并动作。无第二队列。
4. 编辑时操作副本。OK 短按前进一个字段，最后一项显示确认框。长按取消并还原亮度预览。合法日期经 WatchApp 调用 WatchRTC_Set 并读回，失败保留草稿并提示。明确设置前不写 RTC。秒表与倒计时用单调 tick 差累计，闹钟用 RTC 日历并记录已触发日期，离页服务由 WatchApp 持有。
5. WatchApp 仍在 defaultTask 串行执行。当前非 Home 页面 Render 返回 true 后整屏写入。拟增加 App 层脏区累积器，初次进入、跨页、覆盖层消失后无法还原、显示失败及重连走全帧。只有成功才提交显示状态。Home 保留 WatchFace 的快照与秒位局刷。Gallery 在整图 CRC 通过前禁止覆盖层触发刷屏，覆盖后需要重新加载原图。
6. 更新时按时间戳计算进度，使用 uint32_t 无符号差处理回绕。等待取设备、计时服务、动画和提示到期的最短剩余时间，沿用 FIFO 等待和固定截止时间。切页或可见操作提前返回 Step。每轮最多一帧，过期跳帧，禁止 HAL_Delay、忙等及补播。同步 I2C 期间按键扫描继续，消费会延后。

### 资源预算与回归门槛

v0.4.0 链接结果，单位 B。容量为 Flash 65536、SRAM 20480。数值含链接预留，已包含 FreeRTOS 堆数组。

| 构建 | Flash | SRAM | 剩余 Flash / SRAM |
|---|---:|---:|---:|
| 本地 Debug | 43072 | 18488 | 22464 / 1992 |
| 本地 Release | 36880 | 18480 | 28656 / 2000 |
| main CI Debug | 44720 | 18488 | 20816 / 1992 |
| main CI Release | 38704 | 18480 | 26832 / 2000 |

v0.4.0 本地 DebugFull 请求 69060 B，超限 3524 B。Phase 2 总目标为新增 Release Flash ≤ 6 KiB、静态 SRAM ≤ 256 B。旧草案估算的 272 B 含后续编辑及动画状态，按阶段引入，并在实现前重新核预算。现有 Gallery 索引保留。菜单表放只读段，核对 MAP 和 sizeof。阶段实测见[资源基线](MEMORY.md)。

堆配置 5120 B，defaultTask 栈请求 2048 B，KeyScanTask 静态栈 768 B。优化前的运行时采样见[资源基线](MEMORY.md)，优化后水位与刷屏时间待测。真机分别在导航连发、读图、计时和 OLED 故障恢复时读取 key_diag 的 heap_free_bytes、heap_min_bytes、app_stack_min_words 和 key_stack_min_words，栈水位乘 sizeof(StackType_t) 才是字节。记录 queue_high_watermark、critical_dropped、max_event_latency_ms、max_device_step_ms。用逻辑分析仪单独计量 I2C 首次 START 到最后 STOP，区分全刷和局刷。关键丢弃应为零。

- Host 回归已覆盖弹窗和唤醒隔离，数量及硬件状态见[验收记录](TESTING.md)。
- 用假时钟验证 tick 回绕、跳帧、取消、日期边界与计时离页。用模拟 OLED 比较像素边界、区域和失败后全刷，验证坏图无中间帧。先失败再实现。
- 固件两套默认构建复查静态分析和 CubeMX 配置。实板检查返回 Home 首帧、秒局刷、长按取消、亮度恢复、RTC 连续性与故障提示。新设计尚无实测结论。
