# 10_Watch 项目地图（人 + AI 共用）

> 快照：`master` 分支 `a8a4a8d` + 工作区未提交改动，2026-11-20。
> 用途：给后续对话提供准确上下文，方便用户直接提问“XX 是怎么跑的 / 为什么这么写”。
> 约定：`路径:行号` 指向当前实现；**【事实】**表示代码可直接验证，**【推断】**表示由代码推理得出。
> 维护：改动任务、IPC、存储格式、页面注册后，同步更新对应小节。

---

## 0. 30 秒速览

STM32F411 + FreeRTOS + LVGL 的智能手表。主要功能：

- 表盘：RTC 时间/日期/星期，每 500ms 刷新
- 页面：菜单、控制中心、环境（DHT20）、计步（MPU6050 DMP）、秒表、消息收件箱、设置（时间/日期/熄屏）、关于
- 交互：CST816 触摸 + 一个物理按键（PA0）做“返回”
- 通信：UART1 蓝牙模块，接收消息 + 简单文本命令
- 存储：W25Q64 SPI Flash，日志式分区保存“时间快照”和“收件箱消息”，上电恢复
- 低功耗：空闲降亮度 → STOP 模式，按键唤醒
- 升级：独立 Bootloader（Ymodem 串口 IAP），App 从 `0x0800C000` 运行

**代码阅读入口**：`Core/Src/freertos.c`（对象创建）→ `APP/Tasks/Src/HardwareInitTask.c`（初始化时序）→ `Mid_Function/Pages.c`（页面注册）→ `Mid_Function/PageManager.c`（页面栈）。

---

## 1. 硬件与资源

### 1.1 MCU 与时钟

| 项 | 值 | 依据 |
|---|---|---|
| MCU | STM32F411RETx，LQFP64，512KB Flash / 128KB RAM | `10_Watch.ioc` |
| 系统时钟 | 100 MHz（HSE 25MHz，PLLM=12/N=96/P=2） | `Core/Src/main.c:130` |
| FreeRTOS 时基 | SysTick 1 kHz | `Core/Inc/FreeRTOSConfig.h:68` |
| HAL 时基 | TIM11（不是 SysTick） | `Core/Src/main.c:184` |
| RTC 时钟源 | **LSI 32kHz**（精度差，靠 Flash 快照恢复） | `Core/Src/rtc.c:101` |

### 1.2 外设与引脚

| 外设 | 接口 | 引脚 | 备注 |
|---|---|---|---|
| ST7789 LCD | SPI1 @50MHz + DMA2_Stream2(TX) | SCK PB3, MOSI PB5, CS PD2, DC PC12, RES PB4 | CS/DC/RES 在 `LCD_GPIO_Init()` 里配置 |
| LCD 背光 | TIM2_CH1 PWM | PA15 | 周期 300，预分频 99 |
| CST816 触摸 | 软件 I2C | SCL PB6, SDA PB7, RST PB8, INT PB9 | INT 未接 EXTI |
| W25Q64 | SPI2 @781.25kHz | SCK PB10, MISO PC2, MOSI PC3, CS PC0 | 阻塞式 HAL_SPI |
| DHT20 | 软件 I2C | SCL PC4, SDA PC5 | |
| MPU6050 | 软件 I2C | SCL PA6, SDA PA7 | 使用 eMPL DMP + 计步器 |
| 蓝牙串口 | USART1 @115200 + DMA | TX PA9, RX PA10；DMA2_Stream7/Stream5 | |
| 按键 Key1 | EXTI0 下降沿 | PA0 | 唯一的睡眠唤醒源 |
| 调试 | SWD | PA13/PA14 | |

软件 I2C 每 bit `delay_us(10)`，见 `BSP/IIC/iic_hal.c:4`。

### 1.3 内存 / Flash 布局

```
MCU Flash
0x08000000 ┌──────────────────┐
           │ Bootloader       │  Ymodem IAP
0x08008000 │ "APP FLAG" 标志   │  字符串，判断 App 是否有效
0x0800C000 ├──────────────────┤
           │ 10_Watch App     │  464KB（STM32F411XX_FLASH.ld:59）
0x08080000 └──────────────────┘

W25Q64（8MB，日志分区，与 MCU Flash 无关）
0x001000  区段1：DATETIME，slot 16B × 256
0x002000  区段2：MSG_INBOX，slot 256B × 16
```

FreeRTOS 堆：32KB（`configTOTAL_HEAP_SIZE`），存放 11 个任务栈（按字节计，合计约 17.5KB）、队列（约 6.7KB）和 TCB/同步对象。
LVGL 使用**独立的 24KB 静态内存池**（`LV_MEM_CUSTOM 0` + `LV_MEM_SIZE 24KB`，`LVGL/lv_conf.h`），不占 FreeRTOS 堆；显示双缓冲另占约 27KB 静态 BSS。

---

## 2. 构建与运行

- 构建：CMake + Ninja/GCC（`CMakePresets.json`）；产物 `build/Debug/10_Watch.elf` 和自动生成的 `.bin`（`CMakeLists.txt` 末尾 POST_BUILD）。
- 源文件分组：`BSP_SOURCES / SYSTEM_SOURCES / GUI_SOURCES / TASKS_SOURCES / APP_SERVICES_SOURCES / LVGL_PORT_SOURCES / LVGL_SRC_SOURCES / MID_FUNCTION_SOURCES / UI_FUNCTION_SOURCES`。
- `APP/GUI/ui_set` 与 `LVGL/src` 用 `GLOB_RECURSE CONFIGURE_DEPENDS`，且加 `-Os`；SquareLine 自带的 `ui_set/CMakeLists.txt` **不参与构建**。
- 烧录：SWD 直接烧 App；整机升级用 Bootloader 的串口 Ymodem（`Bootloader/README.md`）。
- 调试陷阱：睡眠时需 `HAL_DBGMCU_EnableDBGStopMode()` 才能 halt（`main.c:84` 默认注释掉）。

---

## 3. 分层架构

```
┌─────────────────────────────────────────────────────────────┐
│ APP/GUI/UI_Function  事件层：页面生命周期、LVGL 回调、业务逻辑 │
├─────────────────────────────────────────────────────────────┤
│ APP/GUI/ui_set       SquareLine 生成的控件/屏幕（勿手改）      │
├─────────────────────────────────────────────────────────────┤
│ APP/Tasks            11 个 FreeRTOS 任务 + 启动时序/标志位     │
│ APP/Services         Flash_Store / Message_Inbox / Serial_Cmd │
├─────────────────────────────────────────────────────────────┤
│ Mid_Function         HWInterface 函数表（BSP 抽象） + 页面栈   │
├─────────────────────────────────────────────────────────────┤
│ BSP                  LCD/TOUCH/DHT20/MPU6050/W25Q64/KEY/BT    │
│ LVGL/Port            disp/indev 移植层                        │
├─────────────────────────────────────────────────────────────┤
│ Core (CubeMX)        HAL 初始化、FreeRTOS 对象、中断          │
└─────────────────────────────────────────────────────────────┘
```

关键约束（来自提交 `a8a4a8d`）：**BSP 不依赖上层**，UI 不直接调用 BSP，统一走 `HWInterface` 函数表。

---

## 4. 目录职责

| 路径 | 职责 | 备注 |
|---|---|---|
| `Core/` | CubeMX 生成：GPIO/DMA/SPI/RTC/TIM/USART + `freertos.c` | 对象在 CubeMX 里统一创建 |
| `System/` | `delay.c`（us/ms 延时） | |
| `BSP/` | 各外设驱动，HAL 之上、业务之下 | `W25Q64.c` 有递归互斥锁 |
| `BSP/MPU6050/eMPL/` | InvenSense DMP 官方库 | 不要改 |
| `Mid_Function/HardWare_DataAccess.*` | `HWInterface` 全局函数表，把 BSP 压平成统一接口 | 用宏 `HW_USE_xxx` 做编译期裁剪 |
| `Mid_Function/PageManager.*` | 页面栈（最大深度 6） | |
| `Mid_Function/Pages.*` | **页面注册表**：每个 `Page_t {init, deinit, page_obj}` | 重新导出 SquareLine 不会丢 |
| `APP/Services/Flash_Store.*` | W25Q64 日志分区：追加/读最后一条/遍历/擦除 | 业务唯一直接碰 Flash 的地方 |
| `APP/Services/Message_Inbox.*` | 收件箱 RAM 模型 + ISR→队列 | 5 条窗口，10 条队列 |
| `APP/Services/Serial_Command.*` | 文本命令表，当前 2 条重置命令 | |
| `APP/Tasks/` | 任务实现与线程标志位定义 | 头文件很薄 |
| `APP/GUI/UI_Function/` | 每页一个 `*_Event.c`：注册控件事件 + 刷新逻辑 | |
| `APP/GUI/ui_set/` | SquareLine 生成 | `ui_HomePage` 等全局 `lv_obj_t*` 会被重建 |
| `LVGL/Port/` | `disp_flush` 接 ST7789，`indev` 接 CST816 | |
| `Bootloader/` | 独立 Keil 工程，串口 IAP | 不参与主 CMake |
| `build/` | 构建产物 | 忽略 |

---

## 5. 启动时序

```
main()
 ├─ HAL_Init() / SystemClock_Config()
 ├─ MX_GPIO/DMA/SPI1/USART1/RTC/TIM2/SPI2_Init()
 ├─ osKernelInitialize() + MX_FREERTOS_Init()
 │    ├─ 创建 Mutex/Semaphore/Timer/Queue（部分在 USER CODE 区）
 │    ├─ 创建 11 个任务（此时都未真正运行）
 │    └─ 创建 BootEvent 事件标志组
 └─ osKernelStart()
      ↓ 调度器开始，按优先级
HardwareInitTask (High7) 独占执行：
 1. delay_init()
 2. TIM2 PWM 启动（背光）
 3. DHT20.Init()
 4. MPU6050.Init() 最多重试 3 次 → 置 BOOT_EVT_SENSOR_READY（即使失败也置）
 5. MessagePage_Inbox_Init()（RAM + 队列）
 6. Bluetooth.Set(true)
 7. W25Q64.Init() → W25Q64_Log_Init_AllRegion()（扫描/必要时擦除）
 8. W25Q64_RestoreDateTime()
 9. Foreach 读最近 5 条消息 → message_page_inbox
    → 置 BOOT_EVT_STORAGE_READY
10. vTaskSuspendAll(); lv_init(); lv_port_disp_init(); lv_port_indev_init();
    Page_Init(); xTaskResumeAll();
    → 置 BOOT_EVT_UI_READY
11. vTaskDelete(NULL)
```

其他任务开头都用 `osEventFlagsWait(BootEventHandle, 所需位, osFlagsWaitAll|osFlagsNoClear, osWaitForever)` 等待依赖：

| 任务 | 等待的位 |
|---|---|
| LvHandlerTask | `UI_READY` |
| PageBackTask | `UI_READY` |
| SensorTask | `SENSOR_READY | UI_READY` |
| MsgInbox_Task | `STORAGE_READY | UI_READY` |
| W25Q64Task | `STORAGE_READY` |
| KeyTask / SerialTask / Sleep / IdleMonitor | 不等待 |

**注意**：事件位从不清除（`osFlagsNoClear`），后启动的任务也能立即看到历史置位。

---

## 6. 任务与 IPC

### 6.1 任务表（`Core/Src/freertos.c`）

| 任务 | 优先级 | 栈(B) | 周期/阻塞点 | 职责 |
|---|---|---|---|---|
| HardwareInitTask | High7 (47) | 4096 | 一次性，结束后自删 | 全部初始化 + 启动屏障 |
| LvHandlerTask | High6 (46) | 4096 | `lv_timer_handler` 返回值，上限 30ms | 唯一跑 LVGL 的业务线程；处理回退/消息刷新/唤醒重绘 |
| KeyTask | High1 (41) | 256 | 10ms | 扫描 Key1，通知 PageBackTask 和 IdleMonitor |
| PageBackTask | High (40) | 512 | 等线程标志 | 回退防抖（300ms），转发给 LvHandlerTask |
| SerialTask | AboveNormal (32) | 512 | 最多 1s | 蓝牙开关时启停 RX DMA；执行 `pending_cmd` |
| MsgInbox_Task | Normal (24) | 1024 | 20ms | 队列→RAM 收件箱，再投递到 W25Q64 队列 |
| SensorTask | Normal (24) | 2048 | 2s | 仅在对应页面读 DHT20 / MPU6050 |
| W25Q64Task | BelowNormal (16) | 4096 | 阻塞等队列 | 唯一执行日志追加的任务 |
| IdleMonitorTask | Low7 (15) | 512 | 等线程标志 | 空闲降亮度/恢复亮度 |
| defaultTask | Low (8) | 256 | 5s | 空转（内存监控代码已注释） |
| Sleep_Task | Low (8) | 512 | 等线程标志 | 关外设 → STOP → 恢复外设 |

`WWDG_Task.h` 是空壳，没有实现、也没进 CMake。

### 6.2 同步原语

| 对象 | 类型 | 用途 |
|---|---|---|
| `SerialMutexHandle` | Mutex | 保护 UART1 发送（`Serial_Printf` 全局缓冲） |
| `W25Q64_RecursiveMutexHandle` | **递归** Mutex | W25Q64 驱动内部函数互相调用（Page_Program→WriteEnable→Wait_Busy） |
| `SerialBinarySemHandle` | Binary Sem | DMA TX 完成，由 `HAL_UART_TxCpltCallback` 释放 |
| `SPI2_tx/rx_BinarySem` | Binary Sem | **未使用**，CubeMX 遗留 |
| `BootEventHandle` | Event Flags | 启动屏障 |
| `IdleTimerHandle` | Periodic Timer 100ms | 空闲计数，回调运行在 Timer 服务任务 |

### 6.3 线程标志位（每任务自己的 flags，不共享命名空间）

| 标志 | 值 | 发送方 → 接收方 | 含义 |
|---|---|---|---|
| `PAGE_BACK_FLAG` | bit0 | KeyTask → PageBackTask → LvHandlerTask | 请求回退 |
| `IDLE_ENTRY_FLAG` | bit0 | IdleTimer → IdleMonitorTask | 降低亮度 |
| `IDLE_EXIT_FLAG` | bit1 | 触摸/按键/传感器 → IdleMonitorTask | 恢复亮度并清零 |
| `SLEEP_ENTRY_FLAG` | bit0 | IdleTimer → Sleep_Task | 进入 STOP |
| `MSG_INBOX_CHANGED_FLAG` | bit2 | MsgInbox_Task → LvHandlerTask | 消息列表变化 |
| `UI_MAINPAGE_WAKE_REFRESH_FLAG` | bit3 | Sleep_Task → LvHandlerTask | 唤醒后强制重绘 |
| `BT_STATE_CHANGED_FLAG` | — | `Bluetooth_Set` → SerialTask | 蓝牙开关变化 |

`TaskTickHook()`（SysTick 中断，1ms）：`lv_tick_inc(1)` + `Stopwatch_TimeRefresh()`。

### 6.4 消息队列

| 队列 | 长度 | 元素 | 生产者 → 消费者 |
|---|---|---|---|
| `message_page_inbox.queue_id` | 10 | `Msg_t`(256B) | UART RX ISR → MsgInbox_Task |
| `W25Q64QueueHandle` | 16 | `StorageReq_t`(260B) | MsgInbox_Task / 设置页 → W25Q64Task |

`StorageReq_t` 按值拷贝（`Flash_Store.h:26`），避免跨任务指针生命周期问题。

---

## 7. 页面系统

### 7.1 数据结构（`Mid_Function/PageManager.h`）

```c
typedef struct {
    void (*init)(void);
    void (*deinit)(void);
    lv_obj_t** page_obj;   // 二级指针！
} Page_t;
```

**为什么用二级指针**：SquareLine 的 `ui_HomePage_screen_init()` 每次都 `lv_obj_create(NULL)` 并给全局 `ui_HomePage` 赋新值；若 `Page_t` 存一级指针，页面重建后就是悬空旧地址。存 `&ui_HomePage` 则永远读到最新控件。

页面栈 `PageStack_t`：`Page_t* pages[6]` + `int8_t top`（-1 空栈）。

### 7.2 生命周期语义

| 操作 | 行为 |
|---|---|
| `Page_Init()` | 初始化主题 → 入栈 HomePage → `init()` → `lv_disp_load_scr` |
| `Page_Load(new)` | 当前页 `deinit()`（不弹栈）→ 入栈 → `init()` → 150ms `LV_SCR_LOAD_ANIM_OVER_RIGHT` 动画并删除旧屏幕 |
| `Page_Back()` | 当前页 `deinit()` → 弹栈（**又 deinit 一次**）→ 上一页 `init()` → 切屏 |
| `Page_Back_to_Bottom()` | 弹到只剩首页 → `init()` → 无动画切屏 |

- `init()` 每次都会调用 `ui_Xxx_screen_init()` **重新建屏**，所以 `deinit()` 不需要删控件，只需停 timer / 恢复全局状态。
- 页面栈满（6 层）时 `Page_Load` **静默返回**，没有错误提示。
- `Page_Back` 对当前页调用了两次 `deinit()`（`PageManager.c:143` 和 `:67`）。目前各 `deinit` 都幂等（`Stop` 里有 NULL 判断），属于潜在隐患。

### 7.3 页面注册表（`Mid_Function/Pages.c`）

每个页面一行：

```c
Page_t EnvironmentPage = {EnvironmentPage_Init, EnvironmentPage_Destroy, &ui_EnvironmentPage};
```

新增页面步骤：SquareLine 生成 screen → `Pages.h` 声明 `extern Page_t` → `Pages.c` 写 init/deinit + 定义 → 在入口页的按钮映射表里加一行。

### 7.4 导航图

```
                ┌─────────── 右滑 ──────────┐
                │                           ▼
HomePage ◄── Key1 ──► MenuPage ──► Environment / Stopwatch / Steps / Message / Settings / About
   │                     ▲                                        │
   └── 下滑 ──► ControlCenter ──► Settings ──► SetTime / SetDate / ScreenOff
```

所有导航最终都调用 `Page_Load` / `Page_Back`，且都运行在 **LvHandlerTask** 上下文（LVGL 回调或该任务的标志处理），因此页面栈无需加锁。

### 7.5 页面速查卡

| 页面 | 事件文件 | 数据源 | 刷新机制 |
|---|---|---|---|
| HomePage | `HomePage_Events.c` + `HomePage_RTC.c` | RTC | 500ms `lv_timer`，影子变量做脏检查 |
| MenuPage | `MenuPage_Event.c` | — | 按钮↔页面映射表批量注册 |
| ControlCenterPage | `ControlCenterPage_Event.c` | 蓝牙状态、背光值 | 进页回显；点击直接调 `HWInterface` |
| SettingsPage | `SettingsPage_Event.c` | — | 映射表 |
| SetTimePage | `SetTimePage_Event.c` | RTC | 进页 roller 定位；确认后 SetTime + 存 Flash + 返回 |
| SetDatePage | `SetDatePage_Event.c` | RTC | 同上 |
| ScreenOffPage | `ScreenOffPage_Event.c` | — | 字符串 roller → `Idle_Monitor_*` |
| EnvironmentPage | `EnvironmentPage_Event.c` | `HWInterface.DHT20` | 500ms timer，只在当前页由 SensorTask 更新 |
| StepsCountPage | `StepsCountPage_Event.c` | `HWInterface.MPU6050` | 500ms timer |
| StopwatchPage | `StopwatchPage_Event.c` | SysTick 钩子 | 10ms timer 刷标签；开始时关闭空闲监测 |
| MessagePage | `MessagePage_Event.c` | `message_page_inbox` | 页内 render + 收到新消息时由 LvHandlerTask 重绘 |
| AboutPage | 无 | — | 纯静态 |

---

## 8. 关键功能数据流

### 8.1 时间：设置 → 显示 → 掉电恢复

```
用户设置 ─► HWInterface.RealTimeClock.SetTime/SetDate ─► HAL RTC
        └► W25Q64_Saved_Current_DateTime()
              └─ 快照压入 StorageReq_t → W25Q64Queue → W25Q64Task → 日志追加到 DATETIME 区

上电 ─► W25Q64_Log_Init_AllRegion() ─► W25Q64_RestoreDateTime()
        └─ 读 DATETIME 最后一条 → 校验范围 → SetDate/SetTime
```

- 保存是**事件驱动**的，只在设置页确认时发生；运行中不周期保存。
- 恢复前做字段范围校验（月 1-12、日 1-31、时分秒范围）。
- 星期不存储，由基姆拉尔森公式现算（`HardWare_DataAccess.c:15`）。

### 8.2 消息收件箱（串口 → RAM → Flash → UI）

```
UART RxEvent ISR
 ├─ MessagePage_Inbox_CopyMsgFromISR() → inbox.queue（满则丢）
 └─ SerialCommand_CopyFromISR()        → pending_cmd（只保留最新一条）

MsgInbox_Task（20ms 轮询）
 ├─ 清空队列 → PushNewMsg 到 RAM 列表（头部最新，最多 5 条）
 ├─ 通知 IdleMonitor（打断空闲）
 ├─ 通知 LvHandlerTask（MSG_INBOX_CHANGED_FLAG）
 └─ 从旧到新压入 W25Q64Queue

W25Q64Task（阻塞）
 └─ W25Q64_Log_Append(MSG_INBOX, ...)

上电
 └─ Foreach 从新到旧读 5 条 → message_page_inbox
```

**注意**：同一次串口接收会**同时**进入“消息”和“命令”两条路径。如果蓝牙开着发命令，命令文本也会作为一条消息出现在收件箱里。

### 8.3 环境与计步

- SensorTask 每 2s 醒一次，但**只在当前页面匹配时才读传感器**，节省 I2C 时间。
- DHT20 读到后写 `HWInterface.DHT20.temperature/humidity`（volatile），页面 500ms timer 做脏检查刷新。
- MPU6050 在计步页才调用 `GetSteps()`；跨天（日期或月份变化）时清零并 `SetSteps(0)`。
- MPU 初始化失败时 `connection_error != 0`，所有 get/set 直接返回 0/-1，UI 显示 0。

### 8.4 秒表

- 时间累加在 **SysTick 中断钩子**里（`Stopwatch_TimeRefresh()`），不依赖 LVGL timer。
- 页面 10ms timer 只负责把变量刷到标签。
- 开始计时时 `Idle_Monitor_Switch(false)`，停止/重置/离页时恢复。
- 重置时需手动把按钮图标换回“开始”，因为 `lv_obj_clear_state()` 不触发 `CLICKED`。

---

## 9. 存储子系统（`APP/Services/Flash_Store.*`）

### 9.1 模型

两个日志分区，每个分区的配置写死在 `logs[]`（`Flash_Store.c:29`）：

| region | sector 地址 | slot 大小 | slot 数 | 数据 |
|---|---|---|---|---|
| `DATETIME (0x0001)` | `0x001000` | 16B | 256 | 8B 日期时间 |
| `MSG_INBOX (0x0002)` | `0x002000` | 256B | 16 | 消息正文 |

### 9.2 槽格式（小端）

```
偏移 0  2  4  6  7  8 ................ slot_size-1
     magic seq region len ck payload... padding(0x00)
     0x5AA5
```

- `len` 只有 1 字节 → payload 最大 255；再受 `slot_size - 8` 限制。
- `checksum` = 帧头前 7 字节 + payload 的字节和。
- 擦除后全 `0xFF` 视为空槽；写过但无效的槽会被跳过。
- **MSG_INBOX 槽 256B，头部占 8B → 单条消息最多 248B**；而收件箱接收上限是 255B，249~255B 的消息会追加失败（日志打印 `append reject`）。

### 9.3 上电扫描（`Log_Init_oneRegion`）

1. 遍历整个扇区所有槽，记录 `last_valid_idx` 和 `seq`。
2. 从 `last_valid_idx+1` 往后找第一个空槽作为写指针。
3. 若没有任何有效数据但扇区被写过 → 擦除该扇区（兼容旧格式）。
4. 写满时（`slot_idx >= slot_count`）擦除整个扇区，从 0 重写，`seq` 重置为 1（环形日志，旧数据丢失）。

### 9.4 API

| 函数 | 语义 |
|---|---|
| `W25Q64_Log_Append` | 追加一条；失败返回 0 |
| `W25Q64_Log_Read_LastSlot` | 读“最后一条有效” |
| `W25Q64_Log_Foreach_Read` | 从新到旧遍历，回调返回 0 停止；返回值无法区分“读失败”和“没数据” |
| `W25Q64_Log_Reset_Region` | 擦除整个 region 并重置指针 |
| `W25Q64_Saved_Current_DateTime` | RTC 快照入队列（非阻塞） |
| `W25Q64_RestoreDateTime` | 读最后一条并写回 RTC |

底层 `W25Q64_Page_Program` 要求**不跨页**，slot 大小都整除 256 正是为了保证这一点。

### 9.5 串口命令

命令表在 `Serial_Command.c:27`，当前两条：

```
W25Q64:Reset datetime region
W25Q64:Reset msg inbox region
```

命令在 SerialTask 中执行（不在 ISR 中）。`pending_cmd[64]` 只保留最新一条，`cmd_pending_flag` 表示有待处理命令。

---

## 10. 串口与蓝牙

- UART1 115200 8N1，RX 用 `HAL_UARTEx_ReceiveToIdle_DMA`，并关闭 DMA 半传输中断。
- 蓝牙“开关”**不是硬件断电**，只是 `Bluetooth` 的软件状态：
  - 开：SerialTask 重新挂 RX DMA；
  - 关：`HAL_UART_AbortReceive`。
- `Serial_Printf` 是全局日志出口：Mutex + 静态缓冲 + DMA + 二值信号量等待；拿不到锁或超时则丢弃本条日志。调度器启动前调用直接返回。
- 每次发送前先非阻塞清一次信号量，防止上一次超时残留的“迟到信号”污染本次等待（`Serial.c:82`）。

---

## 11. 低功耗链路

```
IdleTimer（100ms）
 └─ IdleTimerCount_100ms++
     ├─ == ui_lightOff_value → IDLE_ENTRY_FLAG → 降亮度
     └─ == ui_sleep_value    → SLEEP_ENTRY_FLAG → Sleep_Task

任何触摸(1s 内)、Key1、传感器读 → IDLE_EXIT_FLAG → 恢复亮度 + 计数清零
```

`Sleep_Task` 流程：

1. 停 UART RX（先 Abort 再 MspDeInit）
2. LCD 复位脚拉低（`LCD_RES_Clr`）+ 关背光
3. CST816 进入 sleep
4. `vTaskSuspendAll()`
5. 关 SysTick 中断 → `HAL_PWR_EnterSTOPMode(..., WFI)`
6. 唤醒后：恢复 SysTick → `SystemClock_Config()` 重配 PLL
7. 若 `KEY1` 仍按下或 `g_key1_flag` → 真唤醒；否则继续睡
8. 真唤醒时**趁调度器仍挂起**恢复 UART/LCD/触摸，最后 `xTaskResumeAll()`
9. 通知 LVGL 强制重绘（`UI_MAINPAGE_WAKE_REFRESH_FLAG`）

**唤醒源**：只有 Key1（PA0 EXTI，`stm32f4xx_it.c:281`）。触摸 INT 未接 EXTI，所以触摸不能唤醒。

**为什么最后才放开调度器**：若先 `xTaskResumeAll`，高优先级的 LvHandlerTask 会立刻去读还在睡眠的触摸芯片，I2C 忙等把 Sleep_Task 饿死在 `LCD_Init` 里（代码注释 `Sleep_Task.c:77`）。

**已知不一致**：`Idle_Monitor_Set_LightOff_Time()` 只改 `ui_lightOff_value`，从不更新 `ui_sleep_value`（`IdleMeasure_Task.c:81`）。因此无论用户选 30s/1min/10min，睡眠阈值始终是初始的 250×100ms = **25s**。选大于 25s 的熄屏时间时，手会在“降亮度”之前就直接进 STOP。

---

## 12. GUI 渲染链路

```
SysTick ISR ──► lv_tick_inc(1)
LvHandlerTask ──► lv_timer_handler() ──► disp_flush(area, color_p)
                                          └─ LCD_Color_Render()
                                               ├─ SPI1 设置窗口
                                               ├─ HAL_SPI_Transmit_DMA()
                                               └─ while(DMA counter != 0);   // 忙等
                                          └─ lv_disp_flush_ready()
```

- 双缓冲（两块 10 行），但 `disp_flush` 是**阻塞**的，没有真正与渲染并行。
- 触摸：LVGL 调 `touchpad_read` → 软件 I2C 读 CST816 → 坐标。
- `Stopwatch_TimeRefresh()` 也在 SysTick 钩子里，因此秒表在 STOP 模式下停走（预期）。
- 首页刷新用影子变量（`ui_TimeHourValue` 等）做脏检查，没变就不调 `lv_label_set_text`，减少重绘。

---

## 13. 关键设计决策

| 决策 | 原因 |
|---|---|
| `HWInterface` 函数表 | BSP 不依赖 APP；UI 只调抽象接口；宏可整体关闭某外设 |
| `Page_t.page_obj` 用二级指针 | SquareLine 重建屏幕会替换全局指针，存地址才不悬空 |
| 页面注册表独立于生成代码 | 重新导出 UI 覆盖 `screens/` 不会丢注册 |
| `StorageReq_t` 按值拷贝 | 避免跨任务传指针的内存管理风险 |
| W25Q64 使用递归互斥锁 | 驱动内部函数嵌套获取同一把锁 |
| 事件位 `osFlagsNoClear` | 后启动任务也能看到初始化完成，无需顺序假设 |
| 所有 Flash 写集中到 W25Q64Task | SPI Flash 操作串行化，业务任务不阻塞在擦除上 |
| 显示 flush 忙等 | 简化实现；代价是 LVGL 刷新期间 CPU 空转 |
| 睡眠恢复外设后再放开调度器 | 防止高优先级任务访问尚未恢复的 I2C 设备而死锁 |

---

## 14. 坑与已知问题清单

| # | 现象/问题 | 位置 | 影响 | 状态 |
|---|---|---|---|---|
| 1 | SensorTask 初始化阻塞导致 W25Q64 读超时，收件箱恢复失败 | 提交 `7c23cfa` | 曾导致 Region2 初始化失败 | 已通过任务优先级/重试与初始化顺序缓解 |
| 2 | MPU6050 Init 阻塞约 3.7s（内部 `delay_ms`） | `HardwareInitTask.c:55` | 阻塞初始化任务，但其他任务此时未就绪 | 设计上可接受 |
| 3 | 睡眠设置只改降亮度阈值，不改睡眠阈值 | `IdleMeasure_Task.c:81` | 选长熄屏时间会提前睡眠 | **未修复** |
| 4 | `Page_Back` 对当前页 deinit 两次 | `PageManager.c:143` + `:67` | 当前 deinit 幂等，暂无表现 | 潜在 |
| 5 | 249~255B 消息无法持久化 | `Flash_Store.c:239`（slot 256B） | 长消息只在 RAM 显示，重启丢失 | **未修复** |
| 6 | 串口命令同时进收件箱 | `SerialTask.c:76` | 发命令会多出一条消息 | 设计取舍 |
| 7 | SPI2 两个二值信号量创建但未使用 | `freertos.c:229` | 浪费少量 RAM | CubeMX 遗留 |
| 8 | WWDG 只有空头文件 | `APP/Tasks/Inc/WWDOG_Task.h` | 无看门狗保护 | 未实现 |
| 9 | 页面栈满时 `Page_Load` 静默失败 | `PageManager.c:108` | 深层导航会“没反应” | 未处理 |
| 10 | 触摸不能唤醒 STOP | `Sleep_Task.c:30` | 只能按键唤醒 | 硬件/接线的取舍 |
| 11 | RTC 用 LSI，走时不准 | `rtc.c:101` | 长时间运行会漂移 | 靠设置时写 Flash、上电恢复 |
| 12 | 睡眠时 SysTick 中断关闭，秒表停走 | `Sleep_Task.c:55` | 秒表跨睡眠不累计 | 预期行为 |
| 13 | `Page_Load` 的 `lv_scr_load_anim(..., true)` 删除旧屏 | `PageManager.c:123` | 旧屏控件指针失效，必须用二级指针 | 已用 `page_obj` 设计规避 |
| 14 | 唤醒后若 GRAM 保留旧画面，需整个当前屏 invalidate | `LVGLTask.c:96` | 不重绘会显示黑屏/旧画面 | 已处理 |
| 15 | 计步跨天清零只在计步页触发 | `SensorTask.c:51` | 不打开计步页就不会清零 | 设计取舍 |

---

## 15. 提问索引（问什么 → 看哪里）

| 问题 | 起点 |
|---|---|
| 上电后先跑什么？为什么任务不会抢跑？ | `HardwareInitTask.c` + `BootEventHandle` |
| 页面怎么切换/返回？栈在哪里？ | `PageManager.c`、`Pages.c` |
| 为什么页面指针要二级？ | `PageManager.h:9` 注释 |
| 新消息从串口到屏幕再到 Flash？ | `SerialTask.c` → `Message_Inbox.c` → `Message_Inbox_Task.c` → `W25Q64_Task.c` |
| Flash 日志格式、上电怎么恢复？ | `Flash_Store.c` 的 `logs[]`、`Log_Init_oneRegion` |
| 为什么 W25Q64 用递归锁？ | `W25Q64.c` 的调用链 |
| 低功耗怎么进/怎么醒？ | `IdleMeasure_Task.c` + `Sleep_Task.c` |
| 为什么唤醒时先恢复外设再放开调度器？ | `Sleep_Task.c:76` 注释 |
| LVGL 刷新为什么卡？ | `lv_port_disp.c:disp_flush` 忙等 |
| 时间为什么不准/怎么恢复？ | `rtc.c`（LSI）+ `W25Q64_RestoreDateTime` |
| 蓝牙开关到底做了什么？ | `Bluetooth.c` + `SerialTask.c` |
| 某个页面的事件在哪注册？ | `Pages.c` 找到 `XxxPage_Init` |
| 串口命令怎么加一条？ | `Serial_Command.c:27` 命令表 |

---

## 16. 术语

| 术语 | 含义 |
|---|---|
| region | Flash 日志分区（DATETIME / MSG_INBOX） |
| slot | region 内的定长记录槽 |
| frame header | slot 前的 8 字节元数据（magic/seq/region/len/ck） |
| `HWInterface` | 全局硬件函数表，BSP 的统一门面 |
| Page_t | 页面描述：init/deinit/屏幕指针 |
| BootEvent | 启动屏障事件组，三位分别表示传感器/存储/UI 就绪 |
| 影子变量 | UI 侧缓存上一次显示值，用于脏检查 |
| IAP | In-Application Programming，本项目用串口 Ymodem |