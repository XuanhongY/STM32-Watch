# 页面框架与 Gallery

`PageManager` 是纯 C11 的四层定长页面栈。页面表可选实现 Enter、Exit、Event、Update、Render。Push 暂停原顶层并进入下一页，Pop 恢复上一页，BackToHome 回到根页。根页拒绝 Pop，满栈拒绝 Push，同一页禁止重复入栈。Enter、Exit 只更新页面内状态。Event 可以切页，每个事件只交给收到事件时的顶层页。所有回调由现有 WatchApp 任务调用。

| 页面 | UP / DOWN 短按 | OK 短按 | OK 长按 |
|---|---|---|---|
| Home | 无操作 | 打开 Menu | 无操作 |
| Menu | 在 Gallery 和 Home 两项间切换 | 打开所选页 | 回 Home |
| Gallery | 上一张 / 下一张，循环 | 无操作 | 回 Menu |

切页后丢弃同一扫描时间戳剩余事件，旧页已按住的键等到释放或恢复消息后才重新接收。只按 SHORT、LONG 派发动作，普通释放和 REPEAT 不触发 UI。Home 继续使用 WatchFace 的局部刷新。切页和显示恢复时作废快照，回 Home 首帧全刷。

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
