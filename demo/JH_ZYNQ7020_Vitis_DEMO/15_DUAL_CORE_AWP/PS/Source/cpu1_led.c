#include "xparameters.h"
#include "xscugic.h"
#include "xil_printf.h"
#include "xil_exception.h"
#include "xil_mmu.h"
#include "stdio.h"
#include "breath_led_ip.h"

#define INTC_DEVICE_ID       XPAR_SCUGIC_SINGLE_DEVICE_ID
#define SHARE_BASE           0xffff0000

#define CPU0_ID              XSCUGIC_SPI_CPU0_MASK
#define SOFT_INTR_ID_TO_CPU0 0
#define SOFT_INTR_ID_TO_CPU1 1

#define LED_IP_BASEADDR      XPAR_BREATH_LED_IP_0_S0_AXI_BASEADDR
#define LED_IP_REG0          BREATH_LED_IP_S0_AXI_SLV_REG0_OFFSET
#define LED_IP_REG1          BREATH_LED_IP_S0_AXI_SLV_REG1_OFFSET

void cpu1_intr_init(XScuGic *intc_ptr);
void soft_intr_handler(void *CallbackRef);

XScuGic Intc;
volatile int soft_intr_flag = 0;    // 收到 CPU0 软中断标志
int freq_gear;                      // 从共享 OCM 读出的频率档位

int main(void)
{
    int freq_step = 0;

    // 禁用共享 OCM 区域的 Cache，确保与 CPU0 内存视图一致
    Xil_SetTlbAttributes(SHARE_BASE, 0x14de2);

    cpu1_intr_init(&Intc);
    BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG0, 1);

    while (1) {
        if (soft_intr_flag) {
            freq_gear = Xil_In8(SHARE_BASE);
            xil_printf("CPU1 Received data is %d\r\n", freq_gear);
            switch (freq_gear) {
                case 1:  freq_step = 1; break;
                case 2:  freq_step = 3; break;
                case 3:  freq_step = 5; break;
                case 4:  freq_step = 7; break;
                case 5:  freq_step = 9; break;
                default: freq_step = 1; break;
            }
            // bit[31]=1 表示频率步长配置有效
            BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG1,
                                    (0x80000000 | freq_step));
            XScuGic_SoftwareIntr(&Intc,
                                 SOFT_INTR_ID_TO_CPU0, CPU0_ID);
            soft_intr_flag = 0;
        }
    }
    return 0;
}

// 初始化 CPU1 的 GIC 接口并使能 1 号软件中断
void cpu1_intr_init(XScuGic *intc_ptr)
{
    XScuGic_Config *intc_cfg_ptr;

    intc_cfg_ptr = XScuGic_LookupConfig(INTC_DEVICE_ID);
    XScuGic_CfgInitialize(intc_ptr, intc_cfg_ptr,
                          intc_cfg_ptr->CpuBaseAddress);
    Xil_ExceptionRegisterHandler(
        XIL_EXCEPTION_ID_INT,
        (Xil_ExceptionHandler)XScuGic_InterruptHandler, intc_ptr);
    Xil_ExceptionEnable();

    XScuGic_Connect(intc_ptr, SOFT_INTR_ID_TO_CPU1,
                    (Xil_ExceptionHandler)soft_intr_handler,
                    (void *)intc_ptr);
    XScuGic_Enable(intc_ptr, SOFT_INTR_ID_TO_CPU1);
}

// 响应 CPU0 触发的 1 号软件中断
void soft_intr_handler(void *CallbackRef)
{
    (void)CallbackRef;
    xil_printf("This is CPU1,Soft Interrupt from CPU0\r\n");
    soft_intr_flag = 1;
}
