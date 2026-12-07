# stm32-oled-ssd1315

STM32 软件 I2C 驱动 SSD1315 OLED 显示模块（0.96 寸 128×64），支持中英文字符显示、数字显示、脏页刷新优化。适用于 STM32F1 系列 + HAL 库。

## 特性

- **软件 I2C（Bit-Bang）**：不依赖硬件 I2C 外设，任意两个 GPIO 引脚即可驱动
- **脏页刷新**：只刷新改动过的页（page），减少 I2C 传输量，提升刷新效率
- **完整字库**：内置 ASCII 字符（8×16）和常用中文字符
- **简洁 API**：显示字符串、数字、十六进制、有符号数，几行代码搞定
- **上电自检**：内置测试画面，快速验证接线和通信

## 硬件要求

| 项目 | 说明 |
|------|------|
| MCU | STM32F1 系列（其他系列需适配 GPIO 操作） |
| 显示屏 | SSD1315 驱动的 0.96 寸 OLED（128×64，I2C 接口） |
| 接口 | 软件 I2C（GPIO 模拟时序） |

### 接线

```
PB8  -> SCL   I2C 时钟线（可修改）
PB9  -> SDA   I2C 数据线（可修改）
3.3V -> VCC
GND  -> GND
```

> 引脚可修改：编辑 `oled.h` 中的 `OLED_SCL_PORT/PIN` 和 `OLED_SDA_PORT/PIN` 宏。

## 快速开始

### 1. 添加文件

将 `src/` 和 `inc/` 目录下的 3 个文件加入你的 Keil/GCC 工程：

```
src/oled.c
inc/oled.h
inc/oled_font.h
```

### 2. 配置引脚

默认使用 PB8（SCL）和 PB9（SDA）。如需更换引脚，修改 `oled.h`：

```c
#define OLED_SCL_PORT   GPIOB
#define OLED_SCL_PIN    GPIO_PIN_8
#define OLED_SDA_PORT   GPIOB
#define OLED_SDA_PIN    GPIO_PIN_9
```

### 3. 使用

```c
#include "oled.h"

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();

    HAL_Delay(100);   // 等待 OLED 上电稳定
    OLED_Init();      // 初始化 OLED

    // 显示字符串（行 1~4，列 1~16）
    OLED_ShowString(1, 1, "Hello OLED!");
    OLED_ShowString(2, 1, "STM32 + SSD1315");

    // 显示数字（行，列，数值，位数）
    OLED_ShowNum(3, 1, 12345, 5);

    // 显示十六进制
    OLED_ShowHexNum(4, 1, 0xABCD, 4);

    OLED_Refresh();   // 刷到屏幕

    while (1) { }
}
```

## API 说明

| 函数 | 说明 |
|------|------|
| `OLED_Init()` | 初始化 GPIO + SSD1315 + 清屏 |
| `OLED_Clear()` | 清除显存（不刷屏） |
| `OLED_Refresh()` | 将显存刷到屏幕（只刷改动的页） |
| `OLED_ShowChar(Line, Column, Char)` | 显示单个字符 |
| `OLED_ShowString(Line, Column, String)` | 显示字符串 |
| `OLED_ShowNum(Line, Column, Num, Len)` | 显示无符号数字 |
| `OLED_ShowSignedNum(Line, Column, Num, Len)` | 显示有符号数字 |
| `OLED_ShowHexNum(Line, Column, Num, Len)` | 显示十六进制数 |
| `OLED_Test()` | 显示测试画面（验证接线） |

> **坐标**：Line 1~4（每行 16 像素高），Column 1~16（每个字符 8 像素宽）。

## 设计要点

### 软件 I2C 时序

不依赖硬件 I2C 外设，用 GPIO 模拟 I2C 时序。优点：
- 任意两个 GPIO 都能用，不受引脚复用限制
- 时序可控，便于调试
- 不占用硬件 I2C 资源

SCL 频率约 300kHz（SSD1315 上限 400kHz），通过 NOP 循环延时控制。

### 脏页刷新

显存 8 页 × 128 列 = 1KB RAM。`OLED_Refresh()` 时只发送有改动的页（通过脏页位掩码跟踪），减少 I2C 传输量约 50%~90%（取决于画面更新范围）。

### 文件结构

```
stm32-oled-ssd1315/
├── src/
│   └── oled.c          # OLED 驱动实现
├── inc/
│   ├── oled.h          # 驱动接口
│   └── oled_font.h     # 字库数据
├── examples/
│   └── main.c          # 使用示例（STM32F103 + HAL）
├── README.md
└── LICENSE
```

## 注意事项

- **上电延时**：OLED 上电后需要约 100ms 稳定时间，`OLED_Init()` 前建议先 `HAL_Delay(100)`
- **字库大小**：`oled_font.h` 约 9KB，Flash 占用较小
- **刷新时机**：批量修改显存后调用一次 `OLED_Refresh()` 即可，不要每改一个像素就刷一次

## License

**仅供个人学习使用，禁止商用。** 详见 [LICENSE](LICENSE)。
