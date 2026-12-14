#ifndef __PLATFORM_H_
#define __PLATFORM_H_

// 定时器周期 250 ms，间隔 4 次即每 1 s 检测一次链路状态
#define ETH_LINK_DETECT_INTERVAL 4

void init_platform(void);
void cleanup_platform(void);
void platform_setup_timer(void);
void platform_setup_interrupts(void);
void platform_enable_interrupts(void);

#endif
