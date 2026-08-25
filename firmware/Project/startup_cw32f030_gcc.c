#include <stdint.h>

extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;
extern uint32_t _estack;
extern uint32_t _sidata; // Load address of data

extern int main(void);
extern void SystemInit(void);

void Reset_Handler(void)
{
    uint32_t *pSrc = &_sidata;
    uint32_t *pDest = &_sdata;

    /* Copy data segment from flash to RAM */
    while (pDest < &_edata) {
        *pDest++ = *pSrc++;
    }

    /* Clear bss segment */
    pDest = &_sbss;
    while (pDest < &_ebss) {
        *pDest++ = 0;
    }

    SystemInit();
    main();
    while (1);
}

void Default_Handler(void) {
    while (1);
}

void NMI_Handler(void) __attribute__ ((weak, alias("Default_Handler")));
void HardFault_Handler(void) __attribute__ ((weak, alias("Default_Handler")));
void SVC_Handler(void) __attribute__ ((weak, alias("Default_Handler")));
void PendSV_Handler(void) __attribute__ ((weak, alias("Default_Handler")));
void SysTick_Handler(void) __attribute__ ((weak, alias("Default_Handler")));

void WDT_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void LVD_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void RTC_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void FLASHRAM_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void RCC_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GPIOA_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GPIOB_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GPIOC_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GPIOF_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void DMACH1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void DMACH23_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void DMACH45_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void ADC_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void ATIM_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void VC1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void VC2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GTIM1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GTIM2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GTIM3_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void GTIM4_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void BTIM1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void BTIM2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void BTIM3_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void I2C1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void I2C2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void SPI1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void SPI2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void UART1_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void UART2_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void UART3_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void AWT_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));
void FAULT_IRQHandler(void) __attribute__ ((weak, alias("Default_Handler")));

__attribute__((section(".isr_vector")))
const void *isr_vector[] = {
    (void *)&_estack,
    (void *)Reset_Handler,
    (void *)NMI_Handler,
    (void *)HardFault_Handler,
    0, 0, 0, 0, 0, 0, 0,
    (void *)SVC_Handler,
    0, 0,
    (void *)PendSV_Handler,
    (void *)SysTick_Handler,
    
    (void *)WDT_IRQHandler,
    (void *)LVD_IRQHandler,
    (void *)RTC_IRQHandler,
    (void *)FLASHRAM_IRQHandler,
    (void *)RCC_IRQHandler,
    (void *)GPIOA_IRQHandler,
    (void *)GPIOB_IRQHandler,
    (void *)GPIOC_IRQHandler,
    (void *)GPIOF_IRQHandler,
    (void *)DMACH1_IRQHandler,
    (void *)DMACH23_IRQHandler,
    (void *)DMACH45_IRQHandler,
    (void *)ADC_IRQHandler,
    (void *)ATIM_IRQHandler,
    (void *)VC1_IRQHandler,
    (void *)VC2_IRQHandler,
    (void *)GTIM1_IRQHandler,
    (void *)GTIM2_IRQHandler,
    (void *)GTIM3_IRQHandler,
    (void *)GTIM4_IRQHandler,
    (void *)BTIM1_IRQHandler,
    (void *)BTIM2_IRQHandler,
    (void *)BTIM3_IRQHandler,
    (void *)I2C1_IRQHandler,
    (void *)I2C2_IRQHandler,
    (void *)SPI1_IRQHandler,
    (void *)SPI2_IRQHandler,
    (void *)UART1_IRQHandler,
    (void *)UART2_IRQHandler,
    (void *)UART3_IRQHandler,
    (void *)AWT_IRQHandler,
    (void *)FAULT_IRQHandler
};
