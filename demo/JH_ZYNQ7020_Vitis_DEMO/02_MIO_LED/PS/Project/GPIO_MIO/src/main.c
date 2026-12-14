#include "xparameters.h"
#include "xstatus.h"
#include <xil_printf.h>
#include "xgpiops.h"
#include "sleep.h"

// 器件 ID 与 PS 端 LED 引脚编号（MIO）
#define GPIO_DEVICE_ID  XPAR_XGPIOPS_0_DEVICE_ID
#define MIO_LED0		7		// 对应 PS_LED2（PS_MIO7_LED2）
#define MIO_LED1		8		// 对应 PS_LED1（PS_MIO8_LED1）

XGpioPs Gpio;	/* GPIO 驱动实例 */

int main(void)
{
	int Status;
	int count = 1;

	XGpioPs_Config *ConfigPtr;
	print("MIO LED Flash Test! \r\n");

	/* 1. 查找配置并初始化 PS GPIO 驱动 */
	ConfigPtr = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
	Status = XGpioPs_CfgInitialize(&Gpio, ConfigPtr,
			ConfigPtr->BaseAddr);
	if (Status != XST_SUCCESS) {
			return XST_FAILURE;
		}

	/* 2. 设置 LED 引脚方向为输出（1）并使能输出驱动 */
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED0, 1);
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED1, 1);

	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED0, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED1, 1);

	/* 3. 主循环：两颗 LED 交替闪烁 10 轮 */
	while(count < 11)
	{
		// 点亮 PS_LED1（MIO 8），熄灭 PS_LED2（MIO 7）
	    XGpioPs_WritePin(&Gpio, MIO_LED0, 0x0);
	    XGpioPs_WritePin(&Gpio, MIO_LED1, 0x1);
	    printf("%d.Successfully ran LED1!\r\n",count);
	    sleep(1);

		// 点亮 PS_LED2（MIO 7），熄灭 PS_LED1（MIO 8）
	    XGpioPs_WritePin(&Gpio, MIO_LED0, 0x1);
	   	XGpioPs_WritePin(&Gpio, MIO_LED1, 0x0);
	   	printf("%d.Successfully ran LED0!\r\n",count);

	   	sleep(1);
		printf("Successfully ran %d Times GPIO Test!\r\n",count);
		sleep(1);
		count++;
	}

	/* 4. 测试结束后熄灭全部 LED */
	XGpioPs_WritePin(&Gpio, MIO_LED0, 0x0);
	XGpioPs_WritePin(&Gpio, MIO_LED1, 0x0);
	print("Successfully Finished GPIO Test!\r\n");
	return XST_SUCCESS;
}
