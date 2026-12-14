#include "xparameters.h"
#include "xgpiops.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xplatform_info.h"
#include <xil_printf.h>
#include "sleep.h"

// 器件 ID 与中断号定义
#define GPIO_DEVICE_ID		XPAR_XGPIOPS_0_DEVICE_ID
#define INTC_DEVICE_ID		XPAR_SCUGIC_SINGLE_DEVICE_ID
#define GPIO_INTERRUPT_ID	XPAR_XGPIOPS_0_INTR

// PS 端 LED 与按键引脚编号（MIO）
#define MIO_LED1		8		// 对应 PS_LED1（PS_MIO8_LED1）
#define MIO_KEY1		0		// 对应 PS_MIO0_KEY1

static XGpioPs Gpio;	// GPIO 驱动实例
static XScuGic Intc;	// GIC 中断控制器驱动实例

static int GpioIntr_Init(XScuGic *Intc, XGpioPs *Gpio, u16 DeviceId,
                         u32 Input_Pin, u32 Output_Pin, u16 GpioIntrId);
static void IntrHandler(void *CallBackRef);
static int SetupInterruptSystem(XScuGic *Intc, XGpioPs *Gpio,
                                u32 Input_Bank_Pin, u16 GpioIntrId);

u32 key_press;			// 按键中断触发标志
u32 LED_Value;			// 当前 LED 亮灭状态
u32 Time;				// 按键中断触发次数计数

int main(void)
{
	int Status;

	xil_printf("GPIO Interrupt Test! \r\n");

	/* 1. 初始化 GPIO 外设与中断系统 */
	Status = GpioIntr_Init(&Intc, &Gpio, GPIO_DEVICE_ID, MIO_KEY1, MIO_LED1, INTC_DEVICE_ID);
	if (Status != XST_SUCCESS) {
		xil_printf("GPIO Interrupt Example Test Failed\r\n");
		return XST_FAILURE;
	}

	/* 2. 主循环：等待按键中断标志，软件消抖后翻转 LED 并重新使能中断 */
	while (1)
	{
		if (key_press)
		{
			usleep(2000);	// 延时 2ms 消抖
			if (XGpioPs_ReadPin(&Gpio, MIO_KEY1) == 0)
			{
				Time++;
				LED_Value = !LED_Value;
				XGpioPs_WritePin(&Gpio, MIO_LED1, LED_Value);
				xil_printf("%d.Successfully ran GPIO Interrupt Test\r\n", Time);
			}
		}
		key_press = FALSE;
		XGpioPs_IntrClearPin(&Gpio, MIO_KEY1);		// 清除引脚中断挂起标志
		XGpioPs_IntrEnablePin(&Gpio, MIO_KEY1);		// 重新使能按键引脚中断
	}

	return XST_SUCCESS;
}

/* 初始化 GPIO 方向、初态及 GIC 中断系统 */
int GpioIntr_Init(XScuGic *Intc, XGpioPs *Gpio, u16 DeviceId,
                  u32 Input_Pin, u32 Output_Pin, u16 GpioIntrId)
{
	XGpioPs_Config *ConfigPtr;
	int Status;

	// 查找配置并初始化 GPIO 驱动
	ConfigPtr = XGpioPs_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		return XST_FAILURE;
	}
	XGpioPs_CfgInitialize(Gpio, ConfigPtr, ConfigPtr->BaseAddr);

	// 执行 GPIO 自检
	Status = XGpioPs_SelfTest(Gpio);
	if (Status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	// 设置按键引脚为输入（0）、LED 引脚为输出（1）并默认熄灭
	XGpioPs_SetDirectionPin(Gpio, Input_Pin, 0x0);
	XGpioPs_SetDirectionPin(Gpio, Output_Pin, 1);
	XGpioPs_SetOutputEnablePin(Gpio, Output_Pin, 1);
	XGpioPs_WritePin(Gpio, Output_Pin, 0x0);

	// 初始化中断控制器并配置引脚中断
	Status = SetupInterruptSystem(Intc, Gpio, Input_Pin, GPIO_INTERRUPT_ID);
	if (Status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	return XST_SUCCESS;
}

/* 初始化 GIC 中断控制器与 GPIO 中断触发属性 */
static int SetupInterruptSystem(XScuGic *GicInstancePtr, XGpioPs *Gpio,
                                u32 Input_Bank_Pin, u16 GpioIntrId)
{
	int Status;
	XScuGic_Config *IntcConfig;

	// 1. 初始化 ARM 异常处理机制
	Xil_ExceptionInit();

	// 2. 查找配置并初始化 GIC 中断控制器
	IntcConfig = XScuGic_LookupConfig(INTC_DEVICE_ID);
	if (NULL == IntcConfig) {
		return XST_FAILURE;
	}
	Status = XScuGic_CfgInitialize(GicInstancePtr, IntcConfig, IntcConfig->CpuBaseAddress);
	if (Status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	// 3. 注册 GIC 中断分发回调函数并全局使能 IRQ 异常
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
				(Xil_ExceptionHandler)XScuGic_InterruptHandler,
				GicInstancePtr);
	Xil_ExceptionEnable();

	// 4. 在 GIC 中使能 GPIO 中断号并关联中断服务函数
	XScuGic_Enable(GicInstancePtr, GpioIntrId);
	Status = XScuGic_Connect(GicInstancePtr, GpioIntrId,
				(Xil_ExceptionHandler)IntrHandler,
				(void *)Gpio);
	if (Status != XST_SUCCESS) {
		return Status;
	}

	// 5. 设置按键引脚为下降沿触发中断
	XGpioPs_SetIntrTypePin(Gpio, Input_Bank_Pin, XGPIOPS_IRQ_TYPE_EDGE_FALLING);
	// 6. 使能该 GPIO 引脚中断
	XGpioPs_IntrEnablePin(Gpio, Input_Bank_Pin);

	return XST_SUCCESS;
}

/* GPIO 中断服务函数：检测到按键中断后置位标志并暂时屏蔽该引脚中断 */
static void IntrHandler(void *CallBackRef)
{
	XGpioPs *Gpio = (XGpioPs *)CallBackRef;

	if (XGpioPs_IntrGetStatusPin(Gpio, MIO_KEY1))
	{
		key_press = TRUE;
		XGpioPs_IntrDisablePin(Gpio, MIO_KEY1);
	}
}
