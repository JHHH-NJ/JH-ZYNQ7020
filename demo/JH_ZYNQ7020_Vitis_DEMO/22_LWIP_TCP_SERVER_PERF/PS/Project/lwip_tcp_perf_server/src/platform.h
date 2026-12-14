#ifndef __PLATFORM_H_
#define __PLATFORM_H_

#include "lwip/arch.h"

void init_platform(void);
void cleanup_platform(void);
void platform_setup_timer(void);
void platform_setup_interrupts(void);
void platform_enable_interrupts(void);
u64_t get_time_ms(void);

#endif
