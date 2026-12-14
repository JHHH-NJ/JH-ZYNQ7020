#include <stdio.h>
#include "xparameters.h"
#include "xuartps.h"
#include "xil_printf.h"
#include "xscugic.h"

#define UART_DEVICE_ID   XPAR_PS7_UART_0_DEVICE_ID     // UART0 设备 ID
#define INTC_DEVICE_ID   XPAR_SCUGIC_SINGLE_DEVICE_ID  // GIC 中断控制器 ID
#define UART_INT_IRQ_ID  XPAR_XUARTPS_0_INTR           // UART0 中断号

XScuGic Intc;                                          // GIC 驱动实例
XUartPs Uart_Ps;                                       // UART 驱动实例

// 初始化 UART0 参数与工作模式
int uart_init(XUartPs *uart_ps)
{
    int status;
    XUartPs_Config *uart_cfg;

    // 查找并初始化 UART0 配置信息
    uart_cfg = XUartPs_LookupConfig(UART_DEVICE_ID);
    if (NULL == uart_cfg) {
        return XST_FAILURE;
    }
    status = XUartPs_CfgInitialize(uart_ps, uart_cfg, uart_cfg->BaseAddress);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // 执行 UART 设备自检（内部本地环回测试）
    status = XUartPs_SelfTest(uart_ps);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XUartPs_SetOperMode(uart_ps, XUARTPS_OPER_MODE_NORMAL); // 正常收发模式
    XUartPs_SetBaudRate(uart_ps, 115200);                   // 波特率 115200
    XUartPs_SetFifoThreshold(uart_ps, 1);                   // 触发阈值 1B

    return XST_SUCCESS;
}

// UART0 接收中断服务函数：读取接收数据并环回发送
void uart_intr_handler(void *call_back_ref)
{
    XUartPs *uart_instance_ptr = (XUartPs *)call_back_ref;
    u32 rec_data = 0;
    u32 isr_status;

    // 结合中断屏蔽寄存器与中断状态寄存器，确定当前有效中断源
    isr_status  = XUartPs_ReadReg(uart_instance_ptr->Config.BaseAddress,
                                  XUARTPS_IMR_OFFSET);
    isr_status &= XUartPs_ReadReg(uart_instance_ptr->Config.BaseAddress,
                                  XUARTPS_ISR_OFFSET);

    // 若触发 RxFIFO 接收阈值中断，依次读取全部数据并环回发回上位机
    if (isr_status & (u32)XUARTPS_IXR_RXOVR) {
        while (XUartPs_IsReceiveData(uart_instance_ptr->Config.BaseAddress)) {
            rec_data = XUartPs_RecvByte(uart_instance_ptr->Config.BaseAddress);
            XUartPs_SendByte(uart_instance_ptr->Config.BaseAddress, (u8)rec_data);
        }
        // 写 1 清除 RxFIFO 触发中断标志位
        XUartPs_WriteReg(uart_instance_ptr->Config.BaseAddress,
                         XUARTPS_ISR_OFFSET, XUARTPS_IXR_RXOVR);
    }
}

// 初始化 GIC 并绑定 UART0 接收中断
int uart_intr_init(XScuGic *intc, XUartPs *uart_ps)
{
    int status;
    XScuGic_Config *intc_cfg;

    // 初始化 GIC 中断控制器实例
    intc_cfg = XScuGic_LookupConfig(INTC_DEVICE_ID);
    if (NULL == intc_cfg) {
        return XST_FAILURE;
    }
    status = XScuGic_CfgInitialize(intc, intc_cfg, intc_cfg->CpuBaseAddress);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // 注册 ARM 通用中断异常处理入口并开启全局中断响应
    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                                 (void *)intc);
    Xil_ExceptionEnable();

    // 绑定 UART0 中断号与服务函数，开启 RxFIFO 触发中断并使能 GIC 通道
    XScuGic_Connect(intc, UART_INT_IRQ_ID,
                    (Xil_ExceptionHandler)uart_intr_handler, (void *)uart_ps);
    XUartPs_SetInterruptMask(uart_ps, XUARTPS_IXR_RXOVR);
    XScuGic_Enable(intc, UART_INT_IRQ_ID);

    return XST_SUCCESS;
}

int main(void)
{
    int status;

    status = uart_init(&Uart_Ps);                           // 初始化 UART0 控制器
    if (status == XST_FAILURE) {
        xil_printf("Uart Initial Failed\r\n");
        return XST_FAILURE;
    }

    uart_intr_init(&Intc, &Uart_Ps);               // 使能串口接收中断
    while (1);                                     // 等待串口中断环回

    return status;
}
