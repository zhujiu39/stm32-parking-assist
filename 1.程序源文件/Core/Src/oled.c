/**
 ******************************************************************************
 * @文件名  : oled.c
 * @功能    : SSD1306 OLED显示屏驱动实现（I2C接口）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @版本    : V1.0
 * @说明    : 适用于0.96英寸 128x64 I2C OLED显示屏
 *            使用显存缓冲区方式，避免频繁刷屏
 * @引脚连接:
 *           OLED_SCL  ->  PB6 (I2C1_SCL)
 *           OLED_SDA  ->  PB7 (I2C1_SDA)
 *           OLED_VCC  ->  3.3V 或 5V
 *           OLED_GND  ->  GND
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "oled.h"
#include "oled_font.h"

/* Private variables ---------------------------------------------------------*/
/* 显存缓冲区：128列 x 8页 = 1024字节 */
static uint8_t oled_buffer[OLED_WIDTH * OLED_PAGE_COUNT];

/* Private function prototypes -----------------------------------------------*/
static HAL_StatusTypeDef oled_write_cmd(uint8_t cmd);
static HAL_StatusTypeDef oled_write_data(uint8_t *data, uint16_t len);

/**
 ******************************************************************************
 * @功能    : 向OLED发送单字节命令
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : cmd - 命令字节
 * @返回值  : HAL_StatusTypeDef - HAL_OK表示成功
 * @使用说明: 内部函数，通过I2C发送命令到SSD1306
 ******************************************************************************
 */
static HAL_StatusTypeDef oled_write_cmd(uint8_t cmd)
{
    uint8_t data[2];
    data[0] = 0x00;  /* Co=0, D/C#=0 表示后续是命令 */
    data[1] = cmd;
    
    return HAL_I2C_Master_Transmit(&OLED_I2C_HANDLE, OLED_I2C_ADDR, data, 2, OLED_I2C_TIMEOUT);
}

/**
 ******************************************************************************
 * @功能    : 向OLED发送多字节数据
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : data - 数据缓冲区指针
 *           len  - 数据长度
 * @返回值  : HAL_StatusTypeDef - HAL_OK表示成功
 * @使用说明: 内部函数，通过I2C发送显示数据到SSD1306
 ******************************************************************************
 */
static HAL_StatusTypeDef oled_write_data(uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    /* 使用静态缓冲区避免动态分配，+1是因为需要添加控制字节 */
    static uint8_t tx_buf[OLED_WIDTH + 1];
    uint16_t i;
    
    if (len > OLED_WIDTH)
    {
        len = OLED_WIDTH;
    }
    
    tx_buf[0] = 0x40;  /* Co=0, D/C#=1 表示后续是数据 */
    for (i = 0; i < len; i++)
    {
        tx_buf[i + 1] = data[i];
    }
    
    status = HAL_I2C_Master_Transmit(&OLED_I2C_HANDLE, OLED_I2C_ADDR, tx_buf, len + 1, OLED_I2C_TIMEOUT);
    
    return status;
}

/**
 ******************************************************************************
 * @功能    : 初始化OLED显示屏
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : HAL_StatusTypeDef - HAL_OK表示成功
 * @使用说明: 必须在使用其他OLED函数之前调用
 *           调用前确保I2C已初始化（MX_I2C1_Init）
 ******************************************************************************
 */
HAL_StatusTypeDef oled_init(void)
{
    HAL_StatusTypeDef status;
    
    /* 等待OLED上电稳定 */
    HAL_Delay(100);
    
    /* 关闭显示 */
    status = oled_write_cmd(OLED_CMD_DISPLAY_OFF);
    if (status != HAL_OK) return status;
    
    /* 设置时钟分频因子和振荡器频率 */
    status = oled_write_cmd(OLED_CMD_SET_CLOCK_DIV);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x80);  /* 默认值 */
    if (status != HAL_OK) return status;
    
    /* 设置复用率 */
    status = oled_write_cmd(OLED_CMD_SET_MUX_RATIO);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x3F);  /* 64行 - 1 = 0x3F */
    if (status != HAL_OK) return status;
    
    /* 设置显示偏移 */
    status = oled_write_cmd(OLED_CMD_SET_DISPLAY_OFFSET);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x00);  /* 无偏移 */
    if (status != HAL_OK) return status;
    
    /* 设置起始行 */
    status = oled_write_cmd(OLED_CMD_SET_START_LINE | 0x00);
    if (status != HAL_OK) return status;
    
    /* 电荷泵设置 */
    status = oled_write_cmd(OLED_CMD_CHARGE_PUMP);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x14);  /* 开启电荷泵 */
    if (status != HAL_OK) return status;
    
    /* 设置内存寻址模式为水平寻址模式 */
    status = oled_write_cmd(OLED_CMD_MEMORY_MODE);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x00);  /* 水平寻址模式 */
    if (status != HAL_OK) return status;
    
    /* 段重映射：列地址127映射到SEG0 */
    status = oled_write_cmd(OLED_CMD_SEG_REMAP_REVERSE);
    if (status != HAL_OK) return status;
    
    /* COM扫描方向：从COM[N-1]到COM0 */
    status = oled_write_cmd(OLED_CMD_COM_SCAN_REVERSE);
    if (status != HAL_OK) return status;
    
    /* 设置COM引脚硬件配置 */
    status = oled_write_cmd(OLED_CMD_SET_COM_PINS);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x12);  /* 交替COM引脚配置 */
    if (status != HAL_OK) return status;
    
    /* 设置对比度 */
    status = oled_write_cmd(OLED_CMD_SET_CONTRAST);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0xCF);  /* 较高对比度 */
    if (status != HAL_OK) return status;
    
    /* 设置预充电周期 */
    status = oled_write_cmd(OLED_CMD_SET_PRECHARGE);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0xF1);
    if (status != HAL_OK) return status;
    
    /* 设置VCOMH电压 */
    status = oled_write_cmd(OLED_CMD_SET_VCOMH);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x40);
    if (status != HAL_OK) return status;
    
    /* 显示RAM内容 */
    status = oled_write_cmd(OLED_CMD_ENTIRE_DISPLAY_RAM);
    if (status != HAL_OK) return status;
    
    /* 正常显示（非反色）*/
    status = oled_write_cmd(OLED_CMD_NORMAL_DISPLAY);
    if (status != HAL_OK) return status;
    
    /* 清空显存 */
    oled_clear();
    
    /* 刷新到屏幕 */
    status = oled_update();
    if (status != HAL_OK) return status;
    
    /* 开启显示 */
    status = oled_write_cmd(OLED_CMD_DISPLAY_ON);
    
    return status;
}

/**
 ******************************************************************************
 * @功能    : 刷新显示缓冲区到OLED屏幕
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : HAL_StatusTypeDef - HAL_OK表示成功
 * @使用说明: 所有绘图操作都是在缓冲区进行的，需要调用此函数才能显示
 *           建议每帧刷新一次，避免频繁调用
 ******************************************************************************
 */
HAL_StatusTypeDef oled_update(void)
{
    HAL_StatusTypeDef status;
    uint8_t page;
    
    /* 设置列地址范围：0~127 */
    status = oled_write_cmd(OLED_CMD_SET_COLUMN_ADDR);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x00);  /* 起始列 */
    if (status != HAL_OK) return status;
    status = oled_write_cmd(OLED_WIDTH - 1);  /* 结束列 */
    if (status != HAL_OK) return status;
    
    /* 设置页地址范围：0~7 */
    status = oled_write_cmd(OLED_CMD_SET_PAGE_ADDR);
    if (status != HAL_OK) return status;
    status = oled_write_cmd(0x00);  /* 起始页 */
    if (status != HAL_OK) return status;
    status = oled_write_cmd(OLED_PAGE_COUNT - 1);  /* 结束页 */
    if (status != HAL_OK) return status;
    
    /* 按页发送显存数据 */
    for (page = 0; page < OLED_PAGE_COUNT; page++)
    {
        status = oled_write_data(&oled_buffer[page * OLED_WIDTH], OLED_WIDTH);
        if (status != HAL_OK) return status;
    }
    
    return HAL_OK;
}

/**
 ******************************************************************************
 * @功能    : 清空显示缓冲区
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 * @使用说明: 仅清空缓冲区，需要调用oled_update()才能生效
 ******************************************************************************
 */
void oled_clear(void)
{
    memset(oled_buffer, 0x00, sizeof(oled_buffer));
}

/**
 ******************************************************************************
 * @功能    : 填充整个显示缓冲区
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : color - 填充颜色（OLED_COLOR_BLACK 或 OLED_COLOR_WHITE）
 * @返回值  : 无
 * @使用说明: 需要调用oled_update()才能生效
 ******************************************************************************
 */
void oled_fill(OledColor_t color)
{
    if (color == OLED_COLOR_WHITE)
    {
        memset(oled_buffer, 0xFF, sizeof(oled_buffer));
    }
    else
    {
        memset(oled_buffer, 0x00, sizeof(oled_buffer));
    }
}

/**
 ******************************************************************************
 * @功能    : 在缓冲区中绘制单个像素
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x     - X坐标（0 ~ OLED_WIDTH-1）
 *           y     - Y坐标（0 ~ OLED_HEIGHT-1）
 *           color - 像素颜色
 * @返回值  : 无
 * @使用说明: 坐标超出范围时自动忽略
 ******************************************************************************
 */
void oled_draw_pixel(uint8_t x, uint8_t y, OledColor_t color)
{
    uint16_t idx;
    uint8_t bit_pos;
    
    /* 边界检查 */
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
    {
        return;
    }
    
    /* 计算缓冲区索引和位位置 */
    idx = (y / 8) * OLED_WIDTH + x;
    bit_pos = y % 8;
    
    if (color == OLED_COLOR_WHITE)
    {
        oled_buffer[idx] |= (1 << bit_pos);
    }
    else
    {
        oled_buffer[idx] &= ~(1 << bit_pos);
    }
}

/**
 ******************************************************************************
 * @功能    : 显示单个ASCII字符
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x       - X坐标
 *           y       - Y坐标
 *           ch      - 要显示的字符（ASCII码）
 *           font    - 字体大小（OLED_FONT_6X8 或 OLED_FONT_8X16）
 *           color   - 字符颜色
 * @返回值  : 无
 * @使用说明: 需要调用oled_update()才能生效
 ******************************************************************************
 */
void oled_show_char(uint8_t x, uint8_t y, char ch, OledFontSize_t font, OledColor_t color)
{
    uint8_t i, j;
    uint8_t char_idx;
    uint8_t font_byte;
    
    /* ASCII字符索引（从空格开始）*/
    if (ch < ' ' || ch > '~')
    {
        ch = ' ';  /* 非法字符显示为空格 */
    }
    char_idx = ch - ' ';
    
    if (font == OLED_FONT_6X8)
    {
        /* 6x8 字体 */
        for (i = 0; i < 6; i++)
        {
            font_byte = oled_font_6x8[char_idx][i];
            for (j = 0; j < 8; j++)
            {
                if (font_byte & (1 << j))
                {
                    oled_draw_pixel(x + i, y + j, color);
                }
                else
                {
                    oled_draw_pixel(x + i, y + j, 
                        (color == OLED_COLOR_WHITE) ? OLED_COLOR_BLACK : OLED_COLOR_WHITE);
                }
            }
        }
    }
    else
    {
        /* 8x16 字体：上半部分 */
        for (i = 0; i < 8; i++)
        {
            font_byte = oled_font_8x16[char_idx][i];
            for (j = 0; j < 8; j++)
            {
                if (font_byte & (1 << j))
                {
                    oled_draw_pixel(x + i, y + j, color);
                }
                else
                {
                    oled_draw_pixel(x + i, y + j,
                        (color == OLED_COLOR_WHITE) ? OLED_COLOR_BLACK : OLED_COLOR_WHITE);
                }
            }
        }
        /* 8x16 字体：下半部分 */
        for (i = 0; i < 8; i++)
        {
            font_byte = oled_font_8x16[char_idx][i + 8];
            for (j = 0; j < 8; j++)
            {
                if (font_byte & (1 << j))
                {
                    oled_draw_pixel(x + i, y + 8 + j, color);
                }
                else
                {
                    oled_draw_pixel(x + i, y + 8 + j,
                        (color == OLED_COLOR_WHITE) ? OLED_COLOR_BLACK : OLED_COLOR_WHITE);
                }
            }
        }
    }
}

/**
 ******************************************************************************
 * @功能    : 显示字符串
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x     - 起始X坐标
 *           y     - 起始Y坐标
 *           str   - 要显示的字符串（NULL结尾）
 *           font  - 字体大小
 *           color - 字符颜色
 * @返回值  : 无
 * @使用说明: 字符串超出屏幕宽度时自动换行
 ******************************************************************************
 */
void oled_show_string(uint8_t x, uint8_t y, const char *str, OledFontSize_t font, OledColor_t color)
{
    uint8_t char_width;
    uint8_t char_height;
    
    if (str == NULL)
    {
        return;
    }
    
    /* 根据字体确定字符尺寸 */
    if (font == OLED_FONT_6X8)
    {
        char_width = 6;
        char_height = 8;
    }
    else
    {
        char_width = 8;
        char_height = 16;
    }
    
    while (*str != '\0')
    {
        /* 检查是否需要换行 */
        if (x + char_width > OLED_WIDTH)
        {
            x = 0;
            y += char_height;
        }
        
        /* 检查是否超出屏幕高度 */
        if (y + char_height > OLED_HEIGHT)
        {
            break;
        }
        
        oled_show_char(x, y, *str, font, color);
        x += char_width;
        str++;
    }
}

/**
 ******************************************************************************
 * @功能    : 显示数字
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x      - 起始X坐标
 *           y      - 起始Y坐标
 *           num    - 要显示的数字（32位无符号整数）
 *           len    - 显示位数（不足部分前置补0）
 *           font   - 字体大小
 *           color  - 字符颜色
 * @返回值  : 无
 * @使用说明: 需要调用oled_update()才能生效
 ******************************************************************************
 */
void oled_show_num(uint8_t x, uint8_t y, uint32_t num, uint8_t len, OledFontSize_t font, OledColor_t color)
{
    uint8_t i;
    uint8_t char_width;
    uint32_t temp;
    uint8_t digit;
    
    if (len == 0 || len > 10)
    {
        len = 10;  /* 最大10位 */
    }
    
    char_width = (font == OLED_FONT_6X8) ? 6 : 8;
    
    /* 从最高位开始显示 */
    for (i = 0; i < len; i++)
    {
        temp = 1;
        /* 计算当前位的权值 */
        for (uint8_t j = 0; j < (len - 1 - i); j++)
        {
            temp *= 10;
        }
        digit = (num / temp) % 10;
        oled_show_char(x + i * char_width, y, '0' + digit, font, color);
    }
}

/**
 ******************************************************************************
 * @功能    : 显示有符号整数
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x      - 起始X坐标
 *           y      - 起始Y坐标
 *           num    - 要显示的数字（32位有符号整数）
 *           font   - 字体大小
 *           color  - 字符颜色
 * @返回值  : 无
 * @使用说明: 负数会自动显示负号
 ******************************************************************************
 */
void oled_show_signed_num(uint8_t x, uint8_t y, int32_t num, OledFontSize_t font, OledColor_t color)
{
    uint8_t char_width;
    uint32_t abs_num;
    uint8_t len;
    uint32_t temp;
    
    char_width = (font == OLED_FONT_6X8) ? 6 : 8;
    
    /* 处理负数 */
    if (num < 0)
    {
        oled_show_char(x, y, '-', font, color);
        x += char_width;
        abs_num = (uint32_t)(-num);
    }
    else
    {
        abs_num = (uint32_t)num;
    }
    
    /* 计算数字位数 */
    if (abs_num == 0)
    {
        len = 1;
    }
    else
    {
        len = 0;
        temp = abs_num;
        while (temp > 0)
        {
            len++;
            temp /= 10;
        }
    }
    
    oled_show_num(x, y, abs_num, len, font, color);
}

/**
 ******************************************************************************
 * @功能    : 画水平线
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x1    - 起点X坐标
 *           x2    - 终点X坐标
 *           y     - Y坐标
 *           color - 线条颜色
 * @返回值  : 无
 ******************************************************************************
 */
void oled_draw_h_line(uint8_t x1, uint8_t x2, uint8_t y, OledColor_t color)
{
    uint8_t temp;
    uint8_t i;
    
    /* 确保 x1 <= x2 */
    if (x1 > x2)
    {
        temp = x1;
        x1 = x2;
        x2 = temp;
    }
    
    for (i = x1; i <= x2; i++)
    {
        oled_draw_pixel(i, y, color);
    }
}

/**
 ******************************************************************************
 * @功能    : 画垂直线
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x     - X坐标
 *           y1    - 起点Y坐标
 *           y2    - 终点Y坐标
 *           color - 线条颜色
 * @返回值  : 无
 ******************************************************************************
 */
void oled_draw_v_line(uint8_t x, uint8_t y1, uint8_t y2, OledColor_t color)
{
    uint8_t temp;
    uint8_t i;
    
    /* 确保 y1 <= y2 */
    if (y1 > y2)
    {
        temp = y1;
        y1 = y2;
        y2 = temp;
    }
    
    for (i = y1; i <= y2; i++)
    {
        oled_draw_pixel(x, i, color);
    }
}

/**
 ******************************************************************************
 * @功能    : 画矩形边框
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x1, y1 - 左上角坐标
 *           x2, y2 - 右下角坐标
 *           color  - 边框颜色
 * @返回值  : 无
 ******************************************************************************
 */
void oled_draw_rect(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, OledColor_t color)
{
    oled_draw_h_line(x1, x2, y1, color);  /* 上边 */
    oled_draw_h_line(x1, x2, y2, color);  /* 下边 */
    oled_draw_v_line(x1, y1, y2, color);  /* 左边 */
    oled_draw_v_line(x2, y1, y2, color);  /* 右边 */
}

/**
 ******************************************************************************
 * @功能    : 画填充矩形
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : x1, y1 - 左上角坐标
 *           x2, y2 - 右下角坐标
 *           color  - 填充颜色
 * @返回值  : 无
 ******************************************************************************
 */
void oled_fill_rect(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, OledColor_t color)
{
    uint8_t temp;
    uint8_t i;
    
    /* 确保 x1 <= x2, y1 <= y2 */
    if (x1 > x2)
    {
        temp = x1;
        x1 = x2;
        x2 = temp;
    }
    if (y1 > y2)
    {
        temp = y1;
        y1 = y2;
        y2 = temp;
    }
    
    for (i = y1; i <= y2; i++)
    {
        oled_draw_h_line(x1, x2, i, color);
    }
}

/**
 ******************************************************************************
 * @功能    : 设置显示对比度
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : contrast - 对比度值（0~255，推荐128~255）
 * @返回值  : HAL_StatusTypeDef - HAL_OK表示成功
 ******************************************************************************
 */
HAL_StatusTypeDef oled_set_contrast(uint8_t contrast)
{
    HAL_StatusTypeDef status;
    
    status = oled_write_cmd(OLED_CMD_SET_CONTRAST);
    if (status != HAL_OK) return status;
    
    status = oled_write_cmd(contrast);
    
    return status;
}

/**
 ******************************************************************************
 * @功能    : 开启/关闭显示
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : on - 1开启，0关闭
 * @返回值  : HAL_StatusTypeDef
 ******************************************************************************
 */
HAL_StatusTypeDef oled_display_on(uint8_t on)
{
    if (on)
    {
        return oled_write_cmd(OLED_CMD_DISPLAY_ON);
    }
    else
    {
        return oled_write_cmd(OLED_CMD_DISPLAY_OFF);
    }
}

/**
 ******************************************************************************
 * @功能    : 设置反色显示
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : inverse - 1反色，0正常
 * @返回值  : HAL_StatusTypeDef
 ******************************************************************************
 */
HAL_StatusTypeDef oled_set_inverse(uint8_t inverse)
{
    if (inverse)
    {
        return oled_write_cmd(OLED_CMD_INVERSE_DISPLAY);
    }
    else
    {
        return oled_write_cmd(OLED_CMD_NORMAL_DISPLAY);
    }
}
