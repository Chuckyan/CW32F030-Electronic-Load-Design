#include "drv_ssd1306.h"
#include "font.h"
#include "font_chinese.h"
#include <string.h>

// 写入命令
static void OLED_WriteCmd(uint8_t cmd)
{
    I2C_Start(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, OLED_I2C_ADDR);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x00);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, cmd);
    I2C_WaitAck(BUS_I2C2);
    I2C_Stop(BUS_I2C2);
}

// 写入数据
static void OLED_WriteData(uint8_t data)
{
    I2C_Start(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, OLED_I2C_ADDR);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, 0x40);
    I2C_WaitAck(BUS_I2C2);
    I2C_SendByte(BUS_I2C2, data);
    I2C_WaitAck(BUS_I2C2);
    I2C_Stop(BUS_I2C2);
}

// 初始化
void OLED_Init(void)
{
    delay_ms(200); // 上电延时
    
    OLED_WriteCmd(0xAE); // 关闭显示
    OLED_WriteCmd(0x00); // 设置列低地址
    OLED_WriteCmd(0x10); // 设置列高地址
    OLED_WriteCmd(0x40); // 设置起始行地址
    OLED_WriteCmd(0x81); // 对比度设置
    OLED_WriteCmd(0xCF); // 厂家推荐值 0xCF
    OLED_WriteCmd(0xA1); // 左右反置 (0xA1 正常)
    OLED_WriteCmd(0xC8); // 上下反置 (0xC8 正常)
    OLED_WriteCmd(0xA6); // 正常显示
    OLED_WriteCmd(0xA8); // 多路复用率
    OLED_WriteCmd(0x3F); // 1/64 duty
    OLED_WriteCmd(0xD3); // 设置显示偏移
    OLED_WriteCmd(0x00); // 偏移量0
    OLED_WriteCmd(0xD5); // 设置振荡器频率
    OLED_WriteCmd(0x80); 
    OLED_WriteCmd(0xD9); // 设置预充电周期
    OLED_WriteCmd(0xF1);
    OLED_WriteCmd(0xDA); // 设置 COM 引脚配置
    OLED_WriteCmd(0x12);
    OLED_WriteCmd(0xDB); // 设置 VCOMH
    OLED_WriteCmd(0x30); // 厂家推荐值 0x30
    OLED_WriteCmd(0x20); // 寻址模式
    OLED_WriteCmd(0x02); // 页寻址模式
    OLED_WriteCmd(0x8D); // 电荷泵设置
    OLED_WriteCmd(0x14); // 开启电荷泵
    OLED_WriteCmd(0xAF); // 开启显示
}

// 设置光标坐标
void OLED_SetCursor(uint8_t x, uint8_t y)
{
    OLED_WriteCmd(0xB0 + y);
    OLED_WriteCmd(((x & 0xF0) >> 4) | 0x10);
    OLED_WriteCmd(x & 0x0F);
}

// 清除屏幕
void OLED_Clear(void)
{
    uint8_t i, j;
    for (i = 0; i < 8; i++) {
        OLED_WriteCmd(0xB0 + i);
        OLED_WriteCmd(0x00);
        OLED_WriteCmd(0x10);
        for (j = 0; j < 128; j++) {
            OLED_WriteData(0x00);
        }
    }
}

// 显示6x8字符
void OLED_ShowChar(uint8_t x, uint8_t y, char chr)
{
    uint8_t c = chr - ' ';
    if (x > 122) { x = 0; y += 1; }
    
    OLED_SetCursor(x, y);
    for (uint8_t i = 0; i < 6; i++) {
        OLED_WriteData(font_6x8[c][i]);
    }
}

// 显示英文字符串
void OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    while (*str != '\0') {
        OLED_ShowChar(x, y, *str);
        x += 6;
        if (x > 122) { x = 0; y += 1; }
        str++;
    }
}

// 显示中文字符串 (支持GBK和部分UTF-8匹配)
void OLED_ShowChinese(uint8_t x, uint8_t y, const char *str)
{
    uint16_t i, j;
    
    while (*str != '\0') {
        if ((uint8_t)*str < 0x80) { // ASCII
            OLED_ShowChar(x, y, *str);
            x += 8;
            str++;
        } else {
            // 直接读取前两个字节(兼容GBK)或前三个字节(兼容UTF8)来匹配字库
            char match_buf[4] = {0};
            uint8_t is_utf8 = (((uint8_t)*str & 0xE0) == 0xE0);
            
            if (is_utf8) {
                if (str[1] == '\0' || str[2] == '\0') break;
                match_buf[0] = str[0];
                match_buf[1] = str[1];
                match_buf[2] = str[2];
                str += 3;
            } else {
                if (str[1] == '\0') break;
                match_buf[0] = str[0];
                match_buf[1] = str[1];
                str += 2;
            }
            
            // 查找字库
            for (i = 0; i < sizeof(HZ_16x16) / sizeof(HZ_16x16[0]); i++) {
                if (strncmp(HZ_16x16[i].Index, match_buf, is_utf8 ? 3 : 2) == 0) {
                    OLED_SetCursor(x, y);
                    for (j = 0; j < 16; j++) {
                        OLED_WriteData(HZ_16x16[i].Msk[j]);
                    }
                    OLED_SetCursor(x, y + 1);
                    for (j = 0; j < 16; j++) {
                        OLED_WriteData(HZ_16x16[i].Msk[j + 16]);
                    }
                    break;
                }
            }
            
            x += 16;
        }
        
        if (x > 112) {
            x = 0;
            y += 2; // y是Page(0-7)，每次加2代表16行
        }
    }
}
