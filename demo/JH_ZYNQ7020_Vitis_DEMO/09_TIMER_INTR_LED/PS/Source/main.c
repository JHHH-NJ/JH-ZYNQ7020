#include "xparameters.h"                // 器件外设参数与基地址定义
#include "xscutimer.h"                  // PS 私有定时器（SCU Timer）驱动头文件
#include "xscugic.h"                    // 通用中断控制器（GIC）驱动头文件
#include "xgpiops.h"                    // PS 端 GPIO（MIO/EMIO）驱动头文件
#include "xil_printf.h"                 // 轻量级串口打印头文件

#define TIMER_DEVICE_ID     XPAR_XSCUTIMER_0_DEVICE_ID   // 私有定时器设备 ID
#define INTC_DEVICE_ID      XPAR_SCUGIC_SINGLE_DEVICE_ID // GIC 中断控制器设备 ID
#define TIMER_IRPT_INTR     XPAR_SCUTIMER_INTR           // 私有定时器 GIC 中断号
#define GPIO_DEVICE_ID      XPAR_XGPIOPS_0_DEVICE_ID     // PS GPIO 控制器设备 ID
#define MIO_LED             8                      // PS_LED1 连接至 MIO 8

// 私有定时器时钟 = CPU 时钟 / 2 ≈ 333 MHz，0.2 s 装载值 = 0.2 * 333e6 - 1
#define TIMER_LOAD_VALUE    0x3F83C3F                    // 200 ms 定时重装载值

XScuGic Intc;                                            // GIC 中断控制器实例
XScuTimer Timer;                                         // 私有定时器驱动实例
XGpioPs Gpio;                                            // PS GPIO 驱动实例

// 初始化 PS 端 MIO 8（PS_LED1）为输出模式
int mio_init(XGpioPs *mio_ptr)
{
    int status;
    XGpioPs_Config *mio_cfg_ptr;

    mio_cfg_ptr = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
    if (NULL == mio_cfg_ptr) {
        return XST_FAILURE;
    }
    status = XGpioPs_CfgInitialize(mio_ptr, mio_cfg_ptr,
                                   mio_cfg_ptr->BaseAddr);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // 配置方向（0：输入，1：输出）并使能输出驱动
    XGpioPs_SetDirectionPin(mio_ptr, MIO_LED, 1);
    XGpioPs_SetOutputEnablePin(mio_ptr, MIO_LED, 1);
    return XST_SUCCESS;
}

// 初始化私有定时器并开启自动重载模式
int timer_init(XScuTimer *timer_ptr)
{
    int status;
    XScuTimer_Config *timer_cfg_ptr;

    timer_cfg_ptr = XScuTimer_LookupConfig(TIMER_DEVICE_ID);
    if (NULL == timer_cfg_ptr) {
        return XST_FAILURE;
    }
    status = XScuTimer_CfgInitialize(timer_ptr, timer_cfg_ptr,
                                     timer_cfg_ptr->BaseAddr);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XScuTimer_LoadTimer(timer_ptr, TIMER_LOAD_VALUE);    // 写入计数重装载初值
    XScuTimer_EnableAutoReload(timer_ptr);               // 使能自动重载模式
    return XST_SUCCESS;
}

// 私有定时器中断服务函数：每 200 ms 翻转一次 PS_LED1 状态
void timer_intr_handler(void *CallBackRef)
{
    static int led_state = 0;                            // 记录当前 LED 输出电平
    XScuTimer *timer_ptr = (XScuTimer *)CallBackRef;

    led_state = !led_state;                              // 翻转 LED 状态
    XGpioPs_WritePin(&Gpio, MIO_LED, led_state);         // 输出电平至 MIO 8
    XScuTimer_ClearInterruptStatus(timer_ptr);           // 清除定时器中断标志位
}

// 初始化 GIC 并绑定私有定时器中断
int timer_intr_init(XScuGic *intc_ptr, XScuTimer *timer_ptr)
{
    int status;
    XScuGic_Config *intc_cfg_ptr;

    intc_cfg_ptr = XScuGic_LookupConfig(INTC_DEVICE_ID);
    if (NULL == intc_cfg_ptr) {
        return XST_FAILURE;
    }
    status = XScuGic_CfgInitialize(intc_ptr, intc_cfg_ptr,
                                   intc_cfg_ptr->CpuBaseAddress);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // 注册异常中断总入口并使能处理器全局中断
    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                    (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                    intc_ptr);
    Xil_ExceptionEnable();

    // 绑定定时器中断服务函数并打开 GIC 与定时器中断使能
    status = XScuGic_Connect(intc_ptr, TIMER_IRPT_INTR,
                             (Xil_ExceptionHandler)timer_intr_handler,
                             (void *)timer_ptr);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    XScuGic_Enable(intc_ptr, TIMER_IRPT_INTR);
    XScuTimer_EnableInterrupt(timer_ptr);
    return XST_SUCCESS;
}

int main(void)
{
    int status;

    xil_printf("SCU Timer Interrupt Test\r\n");

    status = mio_init(&Gpio);                            // 初始化 MIO 8 引脚
    if (status != XST_SUCCESS) {
        xil_printf("GPIO Initial Failed\r\n");
        return XST_FAILURE;
    }

    status = timer_init(&Timer);                         // 初始化私有定时器
    if (status != XST_SUCCESS) {
        xil_printf("Timer Initial Failed\r\n");
        return XST_FAILURE;
    }

    status = timer_intr_init(&Intc, &Timer);             // 初始化 GIC 与定时器中断
    if (status != XST_SUCCESS) {
        xil_printf("Interrupt Initial Failed\r\n");
        return XST_FAILURE;
    }

    XScuTimer_Start(&Timer);                             // 启动私有定时器计数
    while (1);                                           // 主循环等待中断触发

    return 0;
}
