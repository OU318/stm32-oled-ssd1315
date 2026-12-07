#ifndef __OLED_H
#define __OLED_H

#include "main.h"

/* ================== 引脚定义（软件 I2C） ==================
 * 模块 4 针：VCC / GND / SCL / SDA
 *   SCL -> PB8
 *   SDA -> PB9
 * 换引脚只改下面这 4 个宏即可。
 */
#define OLED_SCL_PORT   GPIOB
#define OLED_SCL_PIN    GPIO_PIN_8
#define OLED_SDA_PORT   GPIOB
#define OLED_SDA_PIN    GPIO_PIN_9

/* SSD1315 的 7 位从机地址是 0x3C，HAL/裸 I2C 都要用 8 位地址 -> 0x78 */
#define OLED_ADDRESS    0x78

#define OLED_WIDTH      128
#define OLED_HEIGHT     64
#define OLED_PAGE_NUM   8

/* 初始化（含 GPIO + SSD1315 命令序列 + 清屏刷屏） */
void OLED_Init(void);

/* 显存操作：这些函数只改 RAM，调用 OLED_Refresh() 才真正发给屏幕 */
void OLED_Clear(void);
void OLED_Refresh(void);

/* Line: 1~4（每行 16 像素高），Column: 1~16（每个字符 8 像素宽） */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, const char *String);

/* 数字显示 */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);

/* 上电自检画面：显示 4 行固定信息，用来确认接线和地址是否正确 */
void OLED_Test(void);

#endif
