#include "bsp_uart.h"
#include <stdio.h>

void UART_Init(uint32_t baudrate)
{
    RCC_AHBPeriphClk_Enable(DEBUG_USART_GPIO_CLK, ENABLE);
    DEBUG_USART_APBClkENx(DEBUG_USART_CLK, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    DEBUG_USART_AFTX; // PA02 -> UART2_TX
    DEBUG_USART_AFRX; // PA03 -> UART2_RX

    GPIO_InitStructure.Pins = DEBUG_USART_TX_GPIO_PIN;
    GPIO_InitStructure.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStructure.Speed = GPIO_SPEED_HIGH;
    GPIO_Init(DEBUG_USART_TX_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.Pins = DEBUG_USART_RX_GPIO_PIN;
    GPIO_InitStructure.Mode = GPIO_MODE_INPUT_PULLUP;
    GPIO_Init(DEBUG_USART_RX_GPIO_PORT, &GPIO_InitStructure);
    PA03_PUR_ENABLE();

    USART_InitTypeDef USART_InitStructure;
    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_Over = USART_Over_16;
    USART_InitStructure.USART_Source = USART_Source_PCLK;
    USART_InitStructure.USART_UclkFreq = DEBUG_USART_UclkFreq;
    USART_InitStructure.USART_StartBit = USART_StartBit_FE;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(DEBUG_USARTx, &USART_InitStructure);
}

void UART_PowerDown(void)
{
    uint32_t timeout = 50000UL;
    while (USART_GetFlagStatus(DEBUG_USARTx, USART_FLAG_TXBUSY) == SET) {
        if (--timeout == 0UL) break;
    }
    // 保持 PA02 空闲高电平避免对外部串口监视器产生 BREAK 误码
    GPIO_WritePin(DEBUG_USART_TX_GPIO_PORT, DEBUG_USART_TX_GPIO_PIN, GPIO_Pin_SET);
    PA02_AFx_GPIO();
    PA03_AFx_GPIO();
    DEBUG_USART_APBClkENx(DEBUG_USART_CLK, DISABLE);
}

void UART_SendByte(uint8_t ch)
{
    USART_SendData_8bit(DEBUG_USARTx, ch);
    uint32_t timeout = 50000UL;
    while (RESET == USART_GetFlagStatus(DEBUG_USARTx, USART_FLAG_TXE)) {
        if (--timeout == 0UL) break;
    }
}

void UART_SendString(const char *str)
{
    if (!str) return;
    while (*str != '\0') {
        UART_SendByte((uint8_t)*str++);
    }
}

uint8_t UART_TryReadByte(uint8_t *out_ch)
{
    // 清除可能存在的帧错误/校验错误标志，防止接收死锁
    if (SET == USART_GetFlagStatus(DEBUG_USARTx, USART_FLAG_FE | USART_FLAG_PE)) {
        USART_ClearFlag(DEBUG_USARTx, USART_FLAG_FE | USART_FLAG_PE);
    }

    if (SET == USART_GetFlagStatus(DEBUG_USARTx, USART_FLAG_RC)) {
        uint8_t data = USART_ReceiveData_8bit(DEBUG_USARTx);
        USART_ClearFlag(DEBUG_USARTx, USART_FLAG_RC);
        if (out_ch) *out_ch = data;
        return 1;
    }
    return 0;
}

#if defined(__CC_ARM) || defined(__ARMCC_VERSION)
int fputc(int ch, FILE *f)
{
    (void)f;
    UART_SendByte((uint8_t)ch);
    return ch;
}
#else
int _write(int file, char *ptr, int len)
{
    (void)file;
    for (int i = 0; i < len; i++) {
        UART_SendByte((uint8_t)ptr[i]);
    }
    return len;
}
#endif
