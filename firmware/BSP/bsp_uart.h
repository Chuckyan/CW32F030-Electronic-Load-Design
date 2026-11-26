#ifndef __BSP_UART_H__
#define __BSP_UART_H__

#include "board.h"

// 使用 UART2 (H1 排针): PA02 = TX, PA03 = RX, 默认 115200 8N1
#define  DEBUG_USARTx                   CW_UART2
#define  DEBUG_USART_CLK                RCC_APB1_PERIPH_UART2
#define  DEBUG_USART_APBClkENx          RCC_APBPeriphClk_Enable1
#define  DEBUG_USART_UclkFreq           64000000

#define  DEBUG_USART_GPIO_CLK           RCC_AHB_PERIPH_GPIOA
#define  DEBUG_USART_TX_GPIO_PORT       CW_GPIOA
#define  DEBUG_USART_TX_GPIO_PIN        GPIO_PIN_2
#define  DEBUG_USART_RX_GPIO_PORT       CW_GPIOA
#define  DEBUG_USART_RX_GPIO_PIN        GPIO_PIN_3

#define  DEBUG_USART_AFTX               PA02_AFx_UART2TXD()
#define  DEBUG_USART_AFRX               PA03_AFx_UART2RXD()

void UART_Init(uint32_t baudrate);
void UART_PowerDown(void);
void UART_SendByte(uint8_t ch);
void UART_SendString(const char *str);
uint8_t UART_TryReadByte(uint8_t *out_ch);

#endif /* __BSP_UART_H__ */
