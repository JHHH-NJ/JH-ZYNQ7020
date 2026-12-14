/*
 * Zynq 平台定时器与中断驱动支持
 * 周期触发 250 ms 中断：维护 lwIP TCP 快/慢定时器、DHCP 及链路状态检测
 */
#include "xparameters.h"
#include "xparameters_ps.h"
#include "xil_cache.h"
#include "xscugic.h"
#include "xscutimer.h"
#include "xil_printf.h"
#include "lwip/tcp.h"
#include "netif/xadapter.h"
#include "platform.h"
#include "platform_config.h"

#define INTC_DEVICE_ID      XPAR_SCUGIC_SINGLE_DEVICE_ID
#define TIMER_DEVICE_ID     XPAR_SCUTIMER_DEVICE_ID
#define INTC_BASE_ADDR      XPAR_SCUGIC_0_CPU_BASEADDR
#define INTC_DIST_BASE_ADDR XPAR_SCUGIC_0_DIST_BASEADDR
#define TIMER_IRPT_INTR     XPAR_SCUTIMER_INTR
#define RESET_RX_CNTR_LIMIT 400

void tcp_fasttmr(void);
void tcp_slowtmr(void);

static XScuTimer TimerInstance;
static int ResetRxCntr = 0;

extern struct netif *echo_netif;

volatile int TcpFastTmrFlag = 0;
volatile int TcpSlowTmrFlag = 0;

#if LWIP_DHCP == 1
volatile int dhcp_timoutcntr = 24;
void dhcp_fine_tmr(void);
void dhcp_coarse_tmr(void);
#endif

// 250 ms 私有定时器中断回调：维护协议栈周期任务与网卡链路状态
void timer_callback(XScuTimer *timer_inst)
{
    static int detect_cnt = 0;
    static int odd = 1;
#if LWIP_DHCP == 1
    static int dhcp_timer = 0;
#endif

    detect_cnt++;
    TcpFastTmrFlag = 1;
    odd = !odd;
    ResetRxCntr++;

    if (odd) {
#if LWIP_DHCP == 1
        dhcp_timer++;
        dhcp_timoutcntr--;
#endif
        TcpSlowTmrFlag = 1;
#if LWIP_DHCP == 1
        dhcp_fine_tmr();
        if (dhcp_timer >= 120) {
            dhcp_coarse_tmr();
            dhcp_timer = 0;
        }
#endif
    }

    // 定期监测并恢复长时间无接收的 MAC 接收通道（规避硬件 SI #692601）
    if (ResetRxCntr >= RESET_RX_CNTR_LIMIT) {
        xemacpsif_resetrx_on_no_rxdata(echo_netif);
        ResetRxCntr = 0;
    }

    if (detect_cnt == ETH_LINK_DETECT_INTERVAL) {
        eth_link_detect(echo_netif);
        detect_cnt = 0;
    }

    XScuTimer_ClearInterruptStatus(timer_inst);
}

// 初始化私有定时器为 250 ms 自动重载模式
void platform_setup_timer(void)
{
    XScuTimer_Config *cfg_ptr;
    int status;
    u32 load_val;

    cfg_ptr = XScuTimer_LookupConfig(TIMER_DEVICE_ID);
    status = XScuTimer_CfgInitialize(&TimerInstance, cfg_ptr,
                                     cfg_ptr->BaseAddr);
    if (status != XST_SUCCESS) {
        xil_printf("ERR: Scutimer CfgInitialize failed\r\n");
        return;
    }

    status = XScuTimer_SelfTest(&TimerInstance);
    if (status != XST_SUCCESS) {
        xil_printf("ERR: Scutimer SelfTest failed\r\n");
        return;
    }

    XScuTimer_EnableAutoReload(&TimerInstance);
    load_val = XPAR_CPU_CORTEXA9_0_CPU_CLK_FREQ_HZ / 8U;
    XScuTimer_LoadTimer(&TimerInstance, load_val);
}

// 初始化 SCUGIC 中断控制器并注册定时器中断处理函数
void platform_setup_interrupts(void)
{
    Xil_ExceptionInit();
    XScuGic_DeviceInitialize(INTC_DEVICE_ID);
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
        (Xil_ExceptionHandler)XScuGic_DeviceInterruptHandler,
        (void *)INTC_DEVICE_ID);
    XScuGic_RegisterHandler(INTC_BASE_ADDR, TIMER_IRPT_INTR,
        (Xil_ExceptionHandler)timer_callback, (void *)&TimerInstance);
    XScuGic_EnableIntr(INTC_DIST_BASE_ADDR, TIMER_IRPT_INTR);
}

// 使能全局 IRQ 中断并启动周期定时器
void platform_enable_interrupts(void)
{
    Xil_ExceptionEnableMask(XIL_EXCEPTION_IRQ);
    XScuTimer_EnableInterrupt(&TimerInstance);
    XScuTimer_Start(&TimerInstance);
}

void init_platform(void)
{
    platform_setup_timer();
    platform_setup_interrupts();
}

void cleanup_platform(void)
{
    Xil_ICacheDisable();
    Xil_DCacheDisable();
}
