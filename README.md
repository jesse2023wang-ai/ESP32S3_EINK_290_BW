# ESP32-S3 驱动 2.9寸墨水屏（SSD1680）

基于 ESP-IDF 5.3 + LVGL 8.3 的中景园 2.9 英寸电子纸显示驱动项目。

## 硬件规格

| 参数 | 值 |
|------|-----|
| MCU | ESP32-S3 |
| 屏幕 | 2.9 英寸 E-Ink（SSD1680 驱动芯片，中景园） |
| 分辨率 | 128 × 296 像素（黑白单色） |
| 通信接口 | SPI 硬件模式（20MHz） |
| PSRAM | 已禁用（硬件兼容性问题） |

## GPIO 引脚映射

| 功能 | 信号名 | GPIO |
|------|--------|-------|
| 时钟 | SCLK (CLK) | GPIO16 |
| 数据 | MOSI (DIN) | GPIO15 |
| 复位 | RST | GPIO7 |
| 数据命令 | DC | GPIO6 |
| 片选 | CS | GPIO5 |
| 忙信号 | BUSY | GPIO4 |

## 按键配置

| 功能 | 按键 | GPIO |
|------|------|-------|
| 向上翻页 | A键 | GPIO13（上拉输入，按下为低） |
| 向下翻页 | B键 | GPIO14（上拉输入，按下为低） |

## 软件依赖

- **ESP-IDF**: v5.3+
- **LVGL**: v8.3.x（通过 idf_component.yml 自动下载）

## 快速开始

```bash
# 设置环境变量
export IDF_PATH=/Users/wall/.espressif/v5.3.5/esp-idf

# 编译
idf.py build

# 烧录（替换 /dev/ttyUSB0 为你的串口）
idf.py -p /dev/ttyUSB0 flash

# 监视串口输出
idf.py -p /dev/ttyUSB0 monitor
```

## 项目结构

```
├── main/
│   ├── main.c              # 主程序入口 & UI 界面
│   ├── ssd1680.c/h         # SSD1680 屏幕驱动层
│   ├── lv_port_disp.c/h    # LVGL 显示适配层
│   ├── bsp_spi.c/h         # SPI 总线抽象
│   ├── bmp.h               # 位图数据
│   ├── myFont.c            # 自定义字体
│   └── oledfont.h          # 字库定义
├── CMakeLists.txt          # 顶层构建配置
├── sdkconfig               # ESP-IDF 编译配置
└── partitions.csv          # Flash 分区表
```

## 功能页面

项目包含 **5 个演示页面**，可通过按键 A/B 翻页：

| 页码 | 内容 | 说明 |
|------|------|------|
| 1/5 | Hello ESP32 | 大标题展示 |
| 2/5 | 几何图形 | 圆形、矩形、圆角矩形、线条、三角形 |
| 3/5 | 控件演示 | 进度条、开关、按钮 |
| 4/5 | 文本展示 | 大数字显示、温湿度等数据信息 |
| 5/5 | 数据统计 | 柱状图、统计指标 |

### 翻页操作

- **按键 A (GPIO13)**：向上翻页（当前页 -1，循环到最后一页）
- **按键 B (GPIO14)**：向下翻页（当前页 +1，循环到第一页）
- 每次翻页会强制全屏刷新以确保墨水屏正常显示

## 架构说明

### 1. SSD1680 驱动层 (`ssd1680.c`)

提供底层 SPI 通信能力：
- `ssd1680_write_reg()` — 写命令
- `ssd1680_write_data()` — 写数据
- `ssd1680_wait_busy()` — 等待屏幕空闲（带超时保护，最长 1s + 400ms fallback）
- `ssd1680_update()` — 触发刷新（0xC7 全刷新模式）
- `ssd1680_set_lut_by_host()` — 加载 LUT 波形查找表

**关键实现**：
- 采用 Waveshare epd2in9_V2 参考驱动的完整初始化序列
- LUT 查找表（WS_20_30，159 字节）定义灰度翻转时序
- Data entry mode = 0x03（Y-first, then X）
- 同时写入 0x24（主数据）和 0x26（反色数据）寄存器完成刷新

### 2. LVGL 显示适配层 (`lv_port_disp.c`)

- 使用 **直接模式**（`direct_mode=true`），省去缓冲区拷贝
- 单色屏优化：`set_px_cb` 将颜色写入 1-bit 缓冲
- 坐标对齐到 8-bit 边界（每个 byte 表示 8 个像素）
- 刷新策略：每 100 次局部刷新后执行一次全屏刷新
- 独立 `lv_epd_ref` 任务（4KB 栈空间，优先级 5）处理 EPD 数据发送

### 3. 主程序流程

```c
app_main()
  → lv_init()                          // 初始化 LVGL
  → lv_port_disp_init()                // 注册显示屏 + 创建刷新任务
  → esp_timer 创建 2ms tick            // LVGL 系统时钟
  → xTaskCreate(key_scan_task)         // 按键扫描任务
  → switch(current_page)               // 根据页码创建对应 UI
  → while(1) → lv_task_handler()       // 持续处理 LVGL 事件
```

## 硬件注意事项

### PSRAM 兼容性

项目中已禁用 PSRAM（`# CONFIG_SPIRAM is not set`）。原因：
- 部分硬件板上 PSRAM 芯片存在虚焊或连接问题
- 测试发现 vendor id = 0x1c（UNKNOWN），自检失败率 ~75%
- 本项目不需要大内存，禁用后可稳定运行

### BUSY 引脚超时机制

由于 E-ink 屏的 BUSY 引脚可能在某些硬件上无响应，代码实现了容错机制：
- 正常情况：等待 BUSY 低电平信号（最高 1s）
- 超时降级：自动切换到固定延时 400ms（覆盖 SSD1680 最大刷新时间）
- 避免看门狗复位，确保系统稳定性

## 示例界面

第 1 页显示 "Hello ESP32" 大标题：

```
┌──────────────┐
│              │
│   Hello      │
│   ESP32      │
│              │
│              │
│          1/5  │
└──────────────┘
```

## 技术要点

1. **LUT 波形参数** — 采用 Waveshare epd2in9_V2 的 WS_20_30 查找表，精确控制黑白色阶翻转时序
2. **墨水屏刷新策略** — E-Ink 刷新慢且反复刷新易留残影，采用优先局部刷新 + 定期全屏刷新（0x24 + 0x26 双寄存器）
3. **BUSY 超时容错** — BUSY 引脚无响应时自动降级到固定延时，避免看门狗复位
4. **内存优化** — 1-bit 缓冲（每字节 8 像素），128×296 仅需约 4.7KB；PSRAM 已禁用
5. **定时器机制** — 用 `esp_timer` 产生精确的 2ms LVGL tick 中断
6. **多任务架构** — 主循环跑 `lv_task_handler()`，独立刷新线程负责向 SSD1680 发送数据
7. **初始化序列** — 严格遵循 SSD1680 datasheet：SWRESET → LUT 加载 → 内存区域/指针设置 → 触发刷新
