#include "xparameters.h"
#include "xscugic.h"
#include "xil_printf.h"
#include "xil_exception.h"
#include "xil_mmu.h"
#include "stdio.h"

#define INTC_DEVICE_ID       XPAR_SCUGIC_SINGLE_DEVICE_ID
#define SHARE_BASE           0xffff0000
#define CPU1_COPY_ADDR       0xfffffff0
#define CPU1_START_ADDR      0x10000000

#define CPU1_ID              XSCUGIC_SPI_CPU1_MASK
#define SOFT_INTR_ID_TO_CPU0 0
#define SOFT_INTR_ID_TO_CPU1 1

// 通过 SEV 指令唤醒处于 WFE 休眠态的 CPU1
#define sev()                __asm__("sev")

void start_cpu1(void);
void cpu0_intr_init(XScuGic *intc_ptr);
void soft_intr_handler(void *CallbackRef);

XScuGic Intc;
volatile int rec_freq_flag = 0;     // 已发送档位、等待 CPU1 应答标志
int freq_gear;                      // 串口接收的呼吸灯频率档位

int main(void)
{
    // S=1 TEX=100 AP=11 Domain=1111 C=0 B=0：禁用共享 OCM 区域 Cache
    Xil_SetTlbAttributes(SHARE_BASE, 0x14de2);
    Xil_SetTlbAttributes(CPU1_COPY_ADDR, 0x14de2);

    cpu0_intr_init(&Intc);
    start_cpu1();

    while (1) {
        if (rec_freq_flag == 0) {
            xil_printf("This is CPU0,Please input the numbers 1~5 "
                       "to change breath led frequency\r\n");
            scanf("%d", &freq_gear);
            if (freq_gear >= 1 && freq_gear <= 5) {
                xil_printf("You input number is %d\r\n", freq_gear);
                Xil_Out8(SHARE_BASE, (u8)freq_gear);
                XScuGic_SoftwareIntr(&Intc,
                                     SOFT_INTR_ID_TO_CPU1, CPU1_ID);
                rec_freq_flag = 1;
            } else {
                xil_printf("Error,The number range is 1~5\r\n\r\n");
            }
        }
    }
    return 0;
}

// 写入 CPU1 入口地址并发送事件唤醒 CPU1（用于固化启动）
void start_cpu1(void)
{
    Xil_Out32(CPU1_COPY_ADDR, CPU1_START_ADDR);
    dmb();
    sev();
}

// 初始化 CPU0 的 GIC 控制器并使能 0 号软件中断
void cpu0_intr_init(XScuGic *intc_ptr)
{
    XScuGic_Config *intc_cfg_ptr;

    intc_cfg_ptr = XScuGic_LookupConfig(INTC_DEVICE_ID);
    XScuGic_CfgInitialize(intc_ptr, intc_cfg_ptr,
                          intc_cfg_ptr->CpuBaseAddress);
    Xil_ExceptionRegisterHandler(
        XIL_EXCEPTION_ID_INT,
        (Xil_ExceptionHandler)XScuGic_InterruptHandler, intc_ptr);
    Xil_ExceptionEnable();

    XScuGic_Connect(intc_ptr, SOFT_INTR_ID_TO_CPU0,
                    (Xil_ExceptionHandler)soft_intr_handler,
                    (void *)intc_ptr);
    XScuGic_Enable(intc_ptr, SOFT_INTR_ID_TO_CPU0);
}

// 响应 CPU1 发回的 0 号软件中断，允许 CPU0 接收下一轮输入
void soft_intr_handler(void *CallbackRef)
{
    (void)CallbackRef;
    xil_printf("This is CPU0,Soft Interrupt from CPU1\r\n\r\n");
    rec_freq_flag = 0;
}
