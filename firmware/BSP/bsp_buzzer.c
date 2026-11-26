#include "bsp_buzzer.h"

typedef struct {
    uint16_t freq_hz; // 0 表示静音间隔
    uint16_t dur_ms;  // 持续毫秒数
} ToneStep_t;

static volatile const ToneStep_t *s_seq_ptr = 0;
static volatile uint8_t s_seq_len = 0;
static volatile uint8_t s_seq_idx = 0;
static volatile uint16_t s_step_remain_ms = 0;
static uint8_t s_buzzer_mode = BUZZER_MODE_ON;

static const ToneStep_t s_seq_short[] = {
    {2700, 35}
};

static const ToneStep_t s_seq_mode[] = {
    {2700, 70}
};

static const ToneStep_t s_seq_done[] = {
    {2400, 90}, {0, 45}, {2700, 90}, {0, 45}, {3100, 160}
};

static const ToneStep_t s_seq_alarm[] = {
    {2700, 130}, {0, 70}, {2700, 130}, {0, 70}, {2700, 220}
};

// 开机经典钢琴主题（灵感：贝多芬《致爱丽丝》高音音乐盒音区，紧凑节奏约 2.15s）
static const ToneStep_t s_seq_boot[] = {
    {2637, 88}, {0, 14}, {2489, 88}, {0, 14}, {2637, 88}, {0, 14},
    {2489, 88}, {0, 14}, {2637, 88}, {0, 14}, {1976, 88}, {0, 14},
    {2349, 88}, {0, 14}, {2093, 88}, {0, 14}, {1760, 210}, {0, 40},
    {1047, 80}, {0, 14}, {1319, 80}, {0, 14}, {1760, 80}, {0, 14},
    {1976, 175}, {0, 35}, {1319, 80}, {0, 14}, {1661, 80}, {0, 14},
    {1976, 80}, {0, 14}, {2093, 220}
};

// 手动关机下行钢琴收尾（温暖宁静大调分解和弦下行，约 1.29s）
static const ToneStep_t s_seq_shutdown[] = {
    {2637, 110}, {0, 20}, {2093, 110}, {0, 20}, {1760, 110}, {0, 20},
    {1568, 120}, {0, 25}, {1319, 140}, {0, 25}, {1047, 320}
};

static void Buzzer_ApplyFreq(uint16_t freq_hz)
{
    if (freq_hz < 250) {
        GTIM_SetCompare2(CW_GTIM2, 0); // 0% 占空比确保三极管彻底截止，防止无源线圈直流发热
        return;
    }
    // GTIM2 时钟 = 64MHz / 4 = 16MHz
    uint32_t period = 16000000UL / (uint32_t)freq_hz;
    if (period > 65535UL) period = 65535UL;
    if (period < 4UL) period = 4UL;
    GTIM_SetReloadValue(CW_GTIM2, period - 1UL);
    GTIM_SetCounterValue(CW_GTIM2, 0);
    GTIM_SetCompare2(CW_GTIM2, period / 2UL); // 50% 方波驱动 (手册 1/2 duty)
}

static void Buzzer_PlaySeq(const ToneStep_t *seq, uint8_t len)
{
    __disable_irq();
    s_seq_ptr = seq;
    s_seq_len = len;
    s_seq_idx = 0;
    s_step_remain_ms = seq[0].dur_ms;
    Buzzer_ApplyFreq(seq[0].freq_hz);
    __enable_irq();
}

void Buzzer_Init(void)
{
    GTIM_InitTypeDef GTIM_InitStruct = {0};

    __RCC_GTIM2_CLK_ENABLE();
    __RCC_GPIOA_CLK_ENABLE();

    PA01_AFx_GTIM2CH2();

    GTIM_InitStruct.Mode = GTIM_MODE_TIME;
    GTIM_InitStruct.OneShotMode = GTIM_COUNT_CONTINUE;
    GTIM_InitStruct.Prescaler = GTIM_PRESCALER_DIV4; // 16MHz 计数时钟
    GTIM_InitStruct.ReloadValue = 5925;              // 默认 2700Hz
    GTIM_InitStruct.ToggleOutState = DISABLE;
    GTIM_TimeBaseInit(CW_GTIM2, &GTIM_InitStruct);

    GTIM_SetCompare2(CW_GTIM2, 0);
    // CW32 GTIM_OC_OUTPUT_PWM_LOW (0xF): CNT < CCR 输出高电平，CCR=0 时真正输出低电平 0V
    GTIM_OCInit(CW_GTIM2, GTIM_CHANNEL2, GTIM_OC_OUTPUT_PWM_LOW);
    GTIM_Cmd(CW_GTIM2, ENABLE);
}

void Buzzer_Stop(void)
{
    __disable_irq();
    s_seq_ptr = 0;
    s_seq_len = 0;
    s_step_remain_ms = 0;
    GTIM_SetCompare2(CW_GTIM2, 0);
    __enable_irq();
}

void Buzzer_Tick_1ms(void)
{
    if (s_seq_ptr == 0 || s_seq_len == 0) {
        return;
    }

    if (s_step_remain_ms > 0) {
        s_step_remain_ms--;
    }

    if (s_step_remain_ms == 0) {
        s_seq_idx++;
        if (s_seq_idx >= s_seq_len) {
            s_seq_ptr = 0;
            s_seq_len = 0;
            GTIM_SetCompare2(CW_GTIM2, 0);
        } else {
            s_step_remain_ms = s_seq_ptr[s_seq_idx].dur_ms;
            Buzzer_ApplyFreq(s_seq_ptr[s_seq_idx].freq_hz);
        }
    }
}

void Buzzer_SetMode(uint8_t mode)
{
    if (mode > BUZZER_MODE_OFF) mode = BUZZER_MODE_ON;
    s_buzzer_mode = mode;
    if (s_buzzer_mode == BUZZER_MODE_OFF) {
        Buzzer_Stop();
    }
}

void Buzzer_BeepShort(void)
{
    if (s_buzzer_mode != BUZZER_MODE_ON) return;
    Buzzer_PlaySeq(s_seq_short, sizeof(s_seq_short) / sizeof(s_seq_short[0]));
}

void Buzzer_BeepMode(void)
{
    if (s_buzzer_mode != BUZZER_MODE_ON) return;
    Buzzer_PlaySeq(s_seq_mode, sizeof(s_seq_mode) / sizeof(s_seq_mode[0]));
}

void Buzzer_BeepDone(void)
{
    if (s_buzzer_mode == BUZZER_MODE_OFF) return;
    Buzzer_PlaySeq(s_seq_done, sizeof(s_seq_done) / sizeof(s_seq_done[0]));
}

void Buzzer_BeepAlarm(void)
{
    if (s_buzzer_mode == BUZZER_MODE_OFF) return;
    Buzzer_PlaySeq(s_seq_alarm, sizeof(s_seq_alarm) / sizeof(s_seq_alarm[0]));
}

void Buzzer_PlayBootMusic(void)
{
    if (s_buzzer_mode != BUZZER_MODE_ON) return;
    Buzzer_PlaySeq(s_seq_boot, sizeof(s_seq_boot) / sizeof(s_seq_boot[0]));
}

void Buzzer_PlayShutdownMusic(void)
{
    if (s_buzzer_mode != BUZZER_MODE_ON) return;
    Buzzer_PlaySeq(s_seq_shutdown, sizeof(s_seq_shutdown) / sizeof(s_seq_shutdown[0]));
}

uint8_t Buzzer_IsBusy(void)
{
    return (s_seq_ptr != 0 && s_seq_len != 0) ? 1U : 0U;
}

uint16_t Buzzer_GetBootMusicDurationMs(void)
{
    if (s_buzzer_mode != BUZZER_MODE_ON) {
        return 0U;
    }
    uint32_t total = 0UL;
    uint8_t len = (uint8_t)(sizeof(s_seq_boot) / sizeof(s_seq_boot[0]));
    for (uint8_t i = 0U; i < len; i++) {
        total += s_seq_boot[i].dur_ms;
    }
    return (total > 65535UL) ? 65535U : (uint16_t)total;
}

void Buzzer_PowerDown(void)
{
    Buzzer_Stop();
    GTIM_Cmd(CW_GTIM2, DISABLE);
    GPIO_WritePin(CW_GPIOA, GPIO_PIN_1, GPIO_Pin_RESET);
    PA01_AFx_GPIO();
    __RCC_GTIM2_CLK_DISABLE();
}
