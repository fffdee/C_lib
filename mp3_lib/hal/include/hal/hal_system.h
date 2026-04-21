#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>

#if defined(HAL_PLATFORM_LINUX)
    #define HAL_IS_LINUX  1
    #define HAL_IS_MCU    0
#elif defined(HAL_PLATFORM_MCU)
    #define HAL_IS_LINUX  0
    #define HAL_IS_MCU    1
#else
    #define HAL_IS_LINUX  1
    #define HAL_IS_MCU    0
#endif

uint32_t hal_get_tick_ms(void);
void hal_sleep_ms(uint32_t ms);

#endif
