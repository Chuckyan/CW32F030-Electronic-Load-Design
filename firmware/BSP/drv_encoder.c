#include "drv_encoder.h"
#include "cw32f030_gpio.h"

// 引脚定义：PB13(A), PB14(B), PB15(SW)
#define ENC_PORT CW_GPIOB
#define ENC_PIN_A GPIO_PIN_13
#define ENC_PIN_B GPIO_PIN_14
#define ENC_PIN_SW GPIO_PIN_15

// 状态变量
static volatile int8_t g_encoder_dir = 0;
static volatile uint8_t g_encoder_btn = 0;
static volatile uint8_t g_encoder_long_btn = 0;

void Encoder_Scan(void)
{
    static uint8_t last_A = 1;
    static uint8_t btn_state = 0; // 0:释放, 1:消抖中, 2:按下
    static uint16_t btn_timer = 0;
    
    // 1. 扫描旋钮
    uint8_t current_A = (GPIO_ReadPin(ENC_PORT, ENC_PIN_A) == GPIO_Pin_SET) ? 1 : 0;
    uint8_t current_B = (GPIO_ReadPin(ENC_PORT, ENC_PIN_B) == GPIO_Pin_SET) ? 1 : 0;
    
    // 检测 A 相的下降沿
    if (last_A == 1 && current_A == 0) {
        if (current_B == 1) {
            // A 下降沿时，B 为高 -> 顺时针
            g_encoder_dir++;
        } else {
            // A 下降沿时，B 为低 -> 逆时针
            g_encoder_dir--;
        }
    }
    last_A = current_A;
    
    // 2. 扫描按键 (带非阻塞消抖和长按检测)
    uint8_t current_SW = (GPIO_ReadPin(ENC_PORT, ENC_PIN_SW) == GPIO_Pin_SET) ? 1 : 0;
    
    if (btn_state == 0) {
        if (current_SW == 0) { // 检测到按下
            btn_state = 1;
            btn_timer = 20; // 20ms 消抖
        }
    } else if (btn_state == 1) {
        if (btn_timer > 0) {
            btn_timer--;
        } else {
            if (current_SW == 0) { // 消抖后确认按下
                btn_state = 2;
                btn_timer = 1000; // 1000ms 长按判定
            } else {
                btn_state = 0; // 误触
            }
        }
    } else if (btn_state == 2) {
        if (current_SW == 0) { // 保持按下
            if (btn_timer > 0) {
                btn_timer--;
            } else { // 超过 1000ms，判定为长按
                g_encoder_long_btn = 1;
                btn_state = 3; // 进入等待释放状态
            }
        } else { // 在 1000ms 内释放，判定为短按
            g_encoder_btn = 1;
            btn_state = 0;
        }
    } else if (btn_state == 3) {
        if (current_SW == 1) { // 等待完全释放
            btn_state = 0;
        }
    }
}

int8_t Encoder_GetDirection(void)
{
    int8_t dir = 0;
    // 关中断保护临界区，防止读取时被 SysTick 中断修改
    __disable_irq();
    dir = g_encoder_dir;
    g_encoder_dir = 0;
    __enable_irq();
    return dir;
}

uint8_t Encoder_GetButton(void)
{
    uint8_t btn = 0;
    __disable_irq();
    btn = g_encoder_btn;
    g_encoder_btn = 0;
    __enable_irq();
    return btn;
}

uint8_t Encoder_GetLongButton(void)
{
    uint8_t btn = 0;
    __disable_irq();
    btn = g_encoder_long_btn;
    g_encoder_long_btn = 0;
    __enable_irq();
    return btn;
}
