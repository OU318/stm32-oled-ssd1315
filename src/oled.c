#include "oled.h"
#include "oled_font.h"
#include <string.h>

/* ================== 显存 ==================
 * 8 页 x 128 列，每个 bit 对应一个像素（bit0 在最上面）
 * 所有绘图函数只改这块 RAM，OLED_Refresh() 时才通过 I2C 发给屏幕
 */
static uint8_t OLED_GRAM[OLED_PAGE_NUM][OLED_WIDTH];

/* 脏页标记：bit0~bit7 对应 page0~page7，只刷改动过的页 */
static uint8_t OLED_DirtyMask = 0xFF;

/* ================== 软件 I2C ================== */
#define SCL_H()  HAL_GPIO_WritePin(OLED_SCL_PORT, OLED_SCL_PIN, GPIO_PIN_SET)
#define SCL_L()  HAL_GPIO_WritePin(OLED_SCL_PORT, OLED_SCL_PIN, GPIO_PIN_RESET)
#define SDA_H()  HAL_GPIO_WritePin(OLED_SDA_PORT, OLED_SDA_PIN, GPIO_PIN_SET)
#define SDA_L()  HAL_GPIO_WritePin(OLED_SDA_PORT, OLED_SDA_PIN, GPIO_PIN_RESET)

/* 位延时，64MHz 下大致把 SCL 压到 300kHz 左右（SSD1315 上限 400kHz） */
static void OLED_I2C_Delay(void)
{
    volatile uint32_t i;

    for (i = 0; i < 12; i++)
    {
        __NOP();
    }
}

static void OLED_I2C_Start(void)
{
    SDA_H();
    OLED_I2C_Delay();
    SCL_H();
    OLED_I2C_Delay();
    SDA_L();              // SCL 高电平期间 SDA 下降 = 起始 
    OLED_I2C_Delay();
    SCL_L();
    OLED_I2C_Delay();
}

static void OLED_I2C_Stop(void)
{
    SDA_L();
    OLED_I2C_Delay();
    SCL_H();
    OLED_I2C_Delay();
    SDA_H();              // SCL 高电平期间 SDA 上升 = 停止
    OLED_I2C_Delay();
}

/* 发送一个字节，第 9 个时钟读应答（这里不判断，屏没接好也能继续跑） */
static void OLED_I2C_SendByte(uint8_t Byte)
{
    uint8_t i;

    for (i = 0; i < 8; i++)
    {
        if (Byte & (0x80 >> i))
        {
            SDA_H();
        }
        else
        {
            SDA_L();
        }
        OLED_I2C_Delay();
        SCL_H();
        OLED_I2C_Delay();
        SCL_L();
    }

    SDA_H();              // 释放 SDA，等从机拉低应答
    OLED_I2C_Delay();
    SCL_H();
    OLED_I2C_Delay();
    SCL_L();
    OLED_I2C_Delay();
}

// 写一条命令：地址 + 控制字节 0x00 + 命令 
static void OLED_WriteCommand(uint8_t Command) 
{
    OLED_I2C_Start();
    OLED_I2C_SendByte(OLED_ADDRESS);
    OLED_I2C_SendByte(0x00);
    OLED_I2C_SendByte(Command);
    OLED_I2C_Stop();
}

// 连续写一包数据：地址 + 控制字节 0x40 + 数据 
static void OLED_WriteData(const uint8_t *Data, uint16_t Length)
{
    uint16_t i;

    OLED_I2C_Start();
    OLED_I2C_SendByte(OLED_ADDRESS);
    OLED_I2C_SendByte(0x40);
    for (i = 0; i < Length; i++)
    {
        OLED_I2C_SendByte(Data[i]);
    }
    OLED_I2C_Stop();
}

// 设置光标：页 0~7、列 0~127（页寻址模式） */
static void OLED_SetCursor(uint8_t Page, uint8_t X)
{
    OLED_WriteCommand((uint8_t)(0xB0 | Page));
    OLED_WriteCommand((uint8_t)(0x10 | ((X & 0xF0) >> 4)));
    OLED_WriteCommand((uint8_t)(0x00 | (X & 0x0F)));
}

/* ================== GPIO 初始化 ================== */
static void OLED_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* 先把输出寄存器置 1，切到输出模式时不会先拉低产生毛刺 */
    GPIOB->BSRR = OLED_SCL_PIN | OLED_SDA_PIN;

    /* PB8/PB9 开漏输出 + 内部上拉（模块上一般还有 4.7k 外部上拉） */
    GPIO_InitStruct.Pin = OLED_SCL_PIN | OLED_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    SCL_H();
    SDA_H();
}

/* ================== 对外接口 ================== */

/**
 * @brief  OLED 初始化（SSD1315，128x64）
 */
void OLED_Init(void)
{
    OLED_GPIO_Init();
    HAL_Delay(100);            /* 等屏上电稳定 */

    OLED_WriteCommand(0xAE);   /* 关显示 */
    OLED_WriteCommand(0x2E);   /* 关滚动 */

    OLED_WriteCommand(0xD5);   /* 时钟分频/振荡频率 */
    OLED_WriteCommand(0x80);
    OLED_WriteCommand(0xA8);   /* 多路复用率 1/64 */
    OLED_WriteCommand(0x3F);
    OLED_WriteCommand(0xD3);   /* 显示偏移 */
    OLED_WriteCommand(0x00);
    OLED_WriteCommand(0x40);   /* 起始行 0 */

    OLED_WriteCommand(0x8D);   /* 电荷泵 */
    OLED_WriteCommand(0x14);   /* 打开电荷泵（不开就是黑屏） */
    OLED_WriteCommand(0xAD);   /* 内部 IREF */
    OLED_WriteCommand(0x30);   /* 使能内部参考电流 */

    OLED_WriteCommand(0x20);   /* 寻址模式 */
    OLED_WriteCommand(0x02);   /* 页寻址：配合 OLED_SetCursor 逐页写 */

    OLED_WriteCommand(0xA1);   /* 左右方向：0xA1 正常 */
    OLED_WriteCommand(0xC8);   /* 上下方向：0xC8 正常 */
    OLED_WriteCommand(0xDA);   /* COM 引脚配置 */
    OLED_WriteCommand(0x12);

    OLED_WriteCommand(0x81);   /* 对比度 */
    OLED_WriteCommand(0xCF);
    OLED_WriteCommand(0xD9);   /* 预充电 */
    OLED_WriteCommand(0xF1);
    OLED_WriteCommand(0xDB);   /* VCOMH */
    OLED_WriteCommand(0x40);

    OLED_WriteCommand(0xA4);   /* 显示跟随显存 */
    OLED_WriteCommand(0xA6);   /* 正常显示 */
    OLED_WriteCommand(0xAF);   /* 开显示 */

    HAL_Delay(100);

    OLED_Clear();
    OLED_Refresh();
}

/**
 * @brief  清空显存（只是清 RAM，需要调用 OLED_Refresh 才真正清屏）
 */
void OLED_Clear(void)
{
    memset(OLED_GRAM, 0x00, sizeof(OLED_GRAM));
    OLED_DirtyMask = 0xFF;
}

/**
 * @brief  把显存刷到屏幕（只发送改动过的页）
 */
void OLED_Refresh(void)
{
    uint8_t page;

    for (page = 0; page < OLED_PAGE_NUM; page++)
    {
        if (OLED_DirtyMask & (1u << page))
        {
            OLED_SetCursor(page, 0);
            OLED_WriteData(OLED_GRAM[page], OLED_WIDTH);
            OLED_DirtyMask &= (uint8_t)~(1u << page);
        }
    }
}

/**
 * @brief  显示一个 8x16 字符
 * @param  Line   行 1~4
 * @param  Column 列 1~16
 */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{
    uint8_t i;
    uint8_t page;
    uint8_t column;
    const uint8_t *glyph;

    if (Line < 1 || Line > 4 || Column < 1 || Column > 16)
    {
        return;
    }
    if (Char < ' ' || Char > '~')
    {
        Char = ' ';
    }

    glyph  = OLED_F8x16[(uint8_t)Char - ' '];
    page   = (uint8_t)((Line - 1) * 2);
    column = (uint8_t)((Column - 1) * 8);

    for (i = 0; i < 8; i++)
    {
        OLED_GRAM[page][column + i]     = glyph[i];        /* 上半部分 */
        OLED_GRAM[page + 1][column + i] = glyph[i + 8];    /* 下半部分 */
    }

    OLED_DirtyMask |= (uint8_t)((1u << page) | (1u << (page + 1)));
}

/**
 * @brief  显示字符串（ASCII 可见字符）
 */
void OLED_ShowString(uint8_t Line, uint8_t Column, const char *String)
{
    uint8_t i;

    if (String == NULL)
    {
        return;
    }

    for (i = 0; String[i] != '\0'; i++)
    {
        if ((uint16_t)Column + i > 16)
        {
            break;
        }
        OLED_ShowChar(Line, (uint8_t)(Column + i), String[i]);
    }
}

/* 计算 X 的 Y 次方 */
static uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
    uint32_t Result = 1;

    while (Y--)
    {
        Result *= X;
    }
    return Result;
}

/**
 * @brief  显示无符号十进制数
 * @param  Length 显示位数 1~10（不足补 0）
 */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;

    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, (uint8_t)(Column + i),
                     (char)(Number / OLED_Pow(10, Length - i - 1) % 10 + '0'));
    }
}

/**
 * @brief  显示带符号十进制数（会多占 1 位符号位）
 */
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
    uint8_t i;
    uint32_t Number1;

    if (Number >= 0)
    {
        OLED_ShowChar(Line, Column, '+');
        Number1 = (uint32_t)Number;
    }
    else
    {
        OLED_ShowChar(Line, Column, '-');
        Number1 = 0u - (uint32_t)Number;
    }

    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, (uint8_t)(Column + i + 1),
                      (char)(Number1 / OLED_Pow(10, Length - i - 1) % 10 + '0'));
    }
}

/**
 * @brief  显示十六进制数
 */
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;
    uint8_t SingleNumber;

    for (i = 0; i < Length; i++)
    {
        SingleNumber = (uint8_t)(Number / OLED_Pow(16, Length - i - 1) % 16);
        if (SingleNumber < 10)
        {
            OLED_ShowChar(Line, (uint8_t)(Column + i), (char)(SingleNumber + '0'));
        }
        else
        {
            OLED_ShowChar(Line, (uint8_t)(Column + i), (char)(SingleNumber - 10 + 'A'));
        }
    }
}

/**
 * @brief  上电自检画面：能正常显示这 4 行，说明接线、地址、初始化都没问题
 */
void OLED_Test(void)
{
    OLED_Clear();
    OLED_ShowString(1, 1, "OLED SSD1315");
    OLED_ShowString(2, 1, "SCL:PB8 SDA:PB9");
    OLED_ShowString(3, 1, "I2C ADDR: 0x78");
    OLED_ShowString(4, 1, "CNT:");
    OLED_Refresh();
}
