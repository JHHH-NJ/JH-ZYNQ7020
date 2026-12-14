#include "xparameters.h"
#include "xstatus.h"
#include <xil_printf.h>
#include "xgpiops.h"
#include "sleep.h"

// 器件 ID 与 PS/PL 端 LED、按键引脚编号
#define GPIO_DEVICE_ID  XPAR_XGPIOPS_0_DEVICE_ID

#define MIO_LED1		8		// PS_LED1（MIO 8）
#define MIO_LED2		7		// PS_LED2（MIO 7）
#define MIO_KEY1		0		// PS_MIO0_KEY1（MIO 0）
#define MIO_KEY2		12		// PS_MIO12_KEY2（MIO 12）

#define EMIO_LED1		54		// PL_LED1 -> V15（EMIO[0]）
#define EMIO_LED2		55		// PL_LED2 -> V13（EMIO[1]）
#define EMIO_KEY1		57		// PL_KEY1 -> W18（EMIO[3]）
#define EMIO_KEY2		56		// PL_KEY2 -> V14（EMIO[2]）


XGpioPs Gpio;	/* GPIO 驱动实例 */
XGpioPs_Config *ConfigPtr;

int main(void)
{
	print("GPIO KEY LED Test! \r\n");

	int Status;

	/* 1. 查找配置并初始化 GPIO 驱动 */
	ConfigPtr = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
	Status = XGpioPs_CfgInitialize(&Gpio, ConfigPtr,ConfigPtr->BaseAddr);

	if (Status != XST_SUCCESS)
	{
		return XST_FAILURE;
	}

	/* 2. 配置 4 颗 LED 为输出（1）并使能输出 */
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED1, 1);
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED2, 1);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_LED1, 1);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_LED2, 1);

	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED1, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED2, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LED1, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LED2, 1);

	/* 3. 配置 4 个按键为输入（0） */
	XGpioPs_SetDirectionPin(&Gpio, MIO_KEY1, 0);
	XGpioPs_SetDirectionPin(&Gpio, MIO_KEY2, 0);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_KEY1, 0);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_KEY2, 0);

	// 保持与原参考工程一致的配置顺序
	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED1, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED2, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_KEY1, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_KEY2, 1);

	/* 4. 初始将 4 颗 LED 全部熄灭 */
	XGpioPs_WritePin(&Gpio, MIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, MIO_LED2, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED2, 0x0);

	/* 5. 主循环：轮询按键电平并取反输出到对应 LED */
    while(1)
    {
    	// PS 端按键控制 PS 端 LED（按下读 0，取反后写 1 点亮）
    	XGpioPs_WritePin(&Gpio, MIO_LED1, ~XGpioPs_ReadPin(&Gpio, MIO_KEY1));
    	XGpioPs_WritePin(&Gpio, MIO_LED2, ~XGpioPs_ReadPin(&Gpio, MIO_KEY2));
    	// PL 端按键控制 PL 端 LED
    	XGpioPs_WritePin(&Gpio, EMIO_LED1, ~XGpioPs_ReadPin(&Gpio, EMIO_KEY1));
    	XGpioPs_WritePin(&Gpio, EMIO_LED2, ~XGpioPs_ReadPin(&Gpio, EMIO_KEY2));
    }
}
