#include "bsp_flash.h"
#include "cw32f030_flash.h"
#include "drv_encoder.h"
#include "drv_ssd1306.h"

void Params_Init(SysParams_t *params)
{
    // Check if the user is holding the encoder button during boot
    if (Encoder_GetButton()) {
        OLED_Clear();
        OLED_ShowString(0, 2, " Factory Reset  ");
        OLED_ShowString(0, 4, " Please Wait... ");
        delay_ms(1000); // Debounce / UI delay
        Params_FactoryReset(params);
        OLED_Clear();
        return;
    }

    SysParams_t *flash_ptr = (SysParams_t *)PARAMS_FLASH_ADDR;
    
    // Check magic word
    if (flash_ptr->magic == PARAMS_MAGIC_WORD) {
        // Load data
        params->set_current = flash_ptr->set_current;
        params->bat_set_i = flash_ptr->bat_set_i;
        params->bat_cut_v = flash_ptr->bat_cut_v;
        params->bat_accum_As = flash_ptr->bat_accum_As;
        params->bat_accum_Ws = flash_ptr->bat_accum_Ws;
        params->cp_set_p = flash_ptr->cp_set_p;
        params->cr_set_r = flash_ptr->cr_set_r;
        params->dyn_i1 = flash_ptr->dyn_i1;
        params->dyn_i2 = flash_ptr->dyn_i2;
        params->dyn_freq = flash_ptr->dyn_freq;
        
        // Safety bounds to prevent corrupted flash values causing hardware damage
        if (params->set_current < 0.0f || params->set_current > 5.0f) params->set_current = 0.50f;
        if (params->bat_set_i < 0.1f || params->bat_set_i > 5.0f) params->bat_set_i = 1.00f;
        if (params->bat_cut_v < 0.5f || params->bat_cut_v > 30.0f) params->bat_cut_v = 3.00f;
        if (params->cp_set_p < 0.1f || params->cp_set_p > 60.0f) params->cp_set_p = 5.00f;
        if (params->cr_set_r < 0.1f || params->cr_set_r > 99.9f) params->cr_set_r = 10.0f;
        if (params->dyn_i1 < 0.0f || params->dyn_i1 > 5.0f) params->dyn_i1 = 0.50f;
        if (params->dyn_i2 < 0.0f || params->dyn_i2 > 5.0f) params->dyn_i2 = 2.00f;
        if (params->dyn_freq < 1 || params->dyn_freq > 10) params->dyn_freq = 1;
        
        // As and Ws can be anything, but let's bound to 0
        if (params->bat_accum_As < 0.0f) params->bat_accum_As = 0.0f;
        if (params->bat_accum_Ws < 0.0f) params->bat_accum_Ws = 0.0f;
    } else {
        // Uninitialized, load defaults
        Params_FactoryReset(params);
    }
}

void Params_FactoryReset(SysParams_t *params)
{
    params->magic = PARAMS_MAGIC_WORD;
    params->set_current = 0.50f;
    params->bat_set_i = 1.00f;
    params->bat_cut_v = 3.00f;
    params->bat_accum_As = 0.0f;
    params->bat_accum_Ws = 0.0f;
    params->cp_set_p = 5.00f;
    params->cr_set_r = 10.0f;
    params->dyn_i1 = 0.50f;
    params->dyn_i2 = 2.00f;
    params->dyn_freq = 1;
    Params_Save(params);
}

void Params_Save(SysParams_t *params)
{
    // Must update magic word before saving
    params->magic = PARAMS_MAGIC_WORD;
    
    // 1. Unlock Flash Page
    FLASH_UnlockPage(PARAMS_FLASH_PAGE);
    
    // 2. Erase Page
    FLASH_ErasePage(PARAMS_FLASH_PAGE);
    
    // 3. Write Data (ensure 4-byte aligned structure and byte count)
    // FLASH_WriteWords takes (Address, Data Pointer, Byte Count)
    uint16_t bytes_to_write = sizeof(SysParams_t);
    // Align up to nearest multiple of 4 just in case
    if (bytes_to_write % 4 != 0) {
        bytes_to_write = ((bytes_to_write / 4) + 1) * 4;
    }
    
    FLASH_WriteWords(PARAMS_FLASH_ADDR, (uint32_t *)params, bytes_to_write);
    
    // 4. Lock Flash Page
    FLASH_LockPage(PARAMS_FLASH_PAGE);
}
