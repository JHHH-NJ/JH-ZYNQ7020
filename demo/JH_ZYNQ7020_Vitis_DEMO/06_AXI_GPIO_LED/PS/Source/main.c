#include "xparameters.h"
#include "xgpiops.h"
#include "xgpio.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xplatform_info.h"
#include <xil_printf.h>
#include "sleep.h"

// 以下常量映射到 xparameters.h 文件
#define GPIOPS_DEVICE_ID    XPAR_XGPIOPS_0_DEVICE_ID     // PS 端 GPIO 器件 ID
#define AXI_GPIO_DEVICE_ID  XPAR_AXI_GPIO_0_DEVICE_ID    // PL 端 AXI GPIO 器件 ID
#define SCUGIC_ID           XPAR_SCUGIC_0_DEVICE_ID      // 通用中断控制器 ID
#define AXI_GPIO_INT_ID     XPAR_FABRIC_GPIO_0_VEC_ID    // PL 端 AXI GPIO 中断 ID

#define MIO_LED       8                          // PS_LED1 连接至 MIO 8
#define KEY_CHANNEL1  1                          // PL 按键连接至通道 1
#define KEY_CH1_MASK  XGPIO_IR_CH1_MASK          // 通道 1 中断掩码位

void instance_init();
int setup_interrupt_system(XScuGic *gic_inst_ptr, XGpio *axi_gpio_inst_ptr,
                           u16 AXI_GpioIntrId);
static void intr_handler(void *callback_ref);

XGpioPs gpiops_inst;        // PS 端 GPIO 驱动实例
XGpio   axi_gpio_inst;      // PL 端 AXI GPIO 驱动实例
XScuGic scugic_inst;        // 通用中断控制器驱动实例
int led_value = 1;          // PS_LED1 的显示状态
u16 time = 0;               // 按键中断触发次数计数

int main(void)
{
    int status;

    // 初始化各器件驱动
    instance_init();

    xil_printf("AXI_Gpio interrupt test \r\n");

    // 设置 LED 所连接的 MIO 引脚方向为输出并使能输出
    XGpioPs_SetDirectionPin(&gpiops_inst, MIO_LED, 1);
    XGpioPs_SetOutputEnablePin(&gpiops_inst, MIO_LED, 1);
    XGpioPs_WritePin(&gpiops_inst, MIO_LED, led_value);

    // 建立中断系统，出现错误则打印信息并退出
    status = setup_interrupt_system(&scugic_inst, &axi_gpio_inst,
                                    AXI_GPIO_INT_ID);
    if (status != XST_SUCCESS) {
        xil_printf("Setup interrupt system failed\r\n");
        return XST_FAILURE;
    }

    while (1);                                   // 等待 PL 按键中断触发
    return XST_SUCCESS;
}

// 初始化各器件驱动
void instance_init()
{
    XScuGic_Config *scugic_cfg_ptr;
    XGpioPs_Config *gpiops_cfg_ptr;

    // 初始化中断控制器驱动
    scugic_cfg_ptr = XScuGic_LookupConfig(SCUGIC_ID);
    XScuGic_CfgInitialize(&scugic_inst, scugic_cfg_ptr,
                          scugic_cfg_ptr->CpuBaseAddress);

    // 初始化 PS 端 GPIO 驱动
    gpiops_cfg_ptr = XGpioPs_LookupConfig(GPIOPS_DEVICE_ID);
    XGpioPs_CfgInitialize(&gpiops_inst, gpiops_cfg_ptr, gpiops_cfg_ptr->BaseAddr);

    // 初始化 PL 端 AXI GPIO 驱动
    XGpio_Initialize(&axi_gpio_inst, AXI_GPIO_DEVICE_ID);
}

// 建立中断系统，使能 KEY 按键中断
//  @param   gic_inst_ptr      指向 XScuGic 驱动实例的指针
//  @param   axi_gpio_inst_ptr 指向连接到中断的 AXI GPIO 实例的指针
//  @param   AXI_GpioIntrId    AXI GPIO 中断 ID
//  @return  成功返回 XST_SUCCESS
int setup_interrupt_system(XScuGic *gic_inst_ptr, XGpio *axi_gpio_inst_ptr,
                           u16 AXI_GpioIntrId)
{
    // 设置并使能中断异常
    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
            (Xil_ExceptionHandler) XScuGic_InterruptHandler, gic_inst_ptr);
    Xil_ExceptionEnable();

    // 设置中断源的优先级和请求类型（优先级为 0xA0，高电平请求）
    XScuGic_SetPriorityTriggerType(gic_inst_ptr, AXI_GpioIntrId, 0xA0, 0x01);
    // 为中断设置中断处理函数
    XScuGic_Connect(gic_inst_ptr, AXI_GpioIntrId,
            (Xil_ExceptionHandler) intr_handler, (void *) axi_gpio_inst_ptr);

    // 使能来自 AXI GPIO 器件的中断
    XScuGic_Enable(gic_inst_ptr, AXI_GpioIntrId);

    // 设置 AXI GPIO 通道 1 方向为输入并使能中断
    XGpio_SetDataDirection(axi_gpio_inst_ptr, KEY_CHANNEL1, 1);
    XGpio_InterruptEnable(axi_gpio_inst_ptr, KEY_CH1_MASK);
    XGpio_InterruptGlobalEnable(axi_gpio_inst_ptr);

    return XST_SUCCESS;
}

// 中断处理函数
//  @param   callback_ref 指向上层回调引用的指针
static void intr_handler(void *callback_ref)
{
    XGpio *axi_gpio_inst_ptr = (XGpio *)callback_ref;

    usleep(20000);                               // 延时 20 ms 进行按键消抖

    if (XGpio_DiscreteRead(axi_gpio_inst_ptr, KEY_CHANNEL1) == 0) {
        time++;
        xil_printf("%d.AXI GPIO Interrupt Test!\r\n", time);
        led_value = ~led_value;
        XGpioPs_WritePin(&gpiops_inst, MIO_LED, led_value);
        XGpio_InterruptDisable(axi_gpio_inst_ptr, KEY_CH1_MASK);
    }
    XGpio_InterruptClear(axi_gpio_inst_ptr, KEY_CH1_MASK);
    XGpio_InterruptEnable(axi_gpio_inst_ptr, KEY_CH1_MASK);
}
