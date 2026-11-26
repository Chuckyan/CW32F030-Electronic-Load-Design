#include "drv_encoder.h"
#include "cw32f030_gpio.h"

// 引脚定义：PB13(A), PB14(B), PB15(SW)
#define ENC_PORT CW_GPIOB
#define ENC_PIN_A GPIO_PIN_13
#define ENC_PIN_B GPIO_PIN_14
#define ENC_PIN_SW GPIO_PIN_15

// 状态变量
static volatile int8_t  g_encoder_dir = 0;
static volatile uint8_t g_encoder_btn = 0;
static volatile uint8_t g_encoder_long_btn = 0;

static volatile uint8_t  s_enc_last_A = 1;
static volatile uint8_t  s_enc_btn_state = 0; // 0:释放, 1:消抖中, 2:按下, 3:等待释放
static volatile uint16_t s_enc_btn_timer = 0;

void Encoder_ResetSync(void)
{
    __disable_irq();
    g_encoder_dir = 0;
    g_encoder_btn = 0;
    g_encoder_long_btn = 0;
    s_enc_last_A = (GPIO_ReadPin(ENC_PORT, ENC_PIN_A) == GPIO_Pin_SET) ? 1U : 0U;
    // 若唤醒瞬间按键仍被按住，直接进入等待释放状态，避免松手触发误按
    s_enc_btn_state = (GPIO_ReadPin(ENC_PORT, ENC_PIN_SW) == GPIO_Pin_RESET) ? 3U : 0U;
    s_enc_btn_timer = 0U;
    __enable_irq();
}

void Encoder_Scan(void)
{
    // 1. 扫描旋钮
    uint8_t current_A = (GPIO_ReadPin(ENC_PORT, ENC_PIN_A) == GPIO_Pin_SET) ? 1U : 0U;
    uint8_t current_B = (GPIO_ReadPin(ENC_PORT, ENC_PIN_B) == GPIO_Pin_SET) ? 1U : 0U;

    // 检测 A 相的下降沿
    if (s_enc_last_A == 1U && current_A == 0U) {
        if (current_B == 1U) {
            g_encoder_dir++;
        } else {
            g_encoder_dir--;
        }
    }
    s_enc_last_A = current_A;

    // 2. 扫描按键 (带非阻塞消抖和长按检测)
    uint8_t current_SW = (GPIO_ReadPin(ENC_PORT, ENC_PIN_SW) == GPIO_Pin_SET) ? 1U : 0U;

    if (s_enc_btn_state == 0U) {
        if (current_SW == 0U) {
            s_enc_btn_state = 1U;
            s_enc_btn_timer = 20U;
        }
    } else if (s_enc_btn_state == 1U) {
        if (s_enc_btn_timer > 0U) {
            s_enc_btn_timer--;
        } else {
            if (current_SW == 0U) {
                s_enc_btn_state = 2U;
                s_enc_btn_timer = 1000U;
            } else {
                s_enc_btn_state = 0U;
            }
        }
    } else if (s_enc_btn_state == 2U) {
        if (current_SW == 0U) {
            if (s_enc_btn_timer > 0U) {
                s_enc_btn_timer--;
            } else {
                g_encoder_long_btn = 1U;
                s_enc_btn_state = 3U;
            }
        } else {
            g_encoder_btn = 1U;
            s_enc_btn_state = 0U;
        }
    } else if (s_enc_btn_state == 3U) {
        if (current_SW == 1U) {
            s_enc_btn_state = 0U;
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
