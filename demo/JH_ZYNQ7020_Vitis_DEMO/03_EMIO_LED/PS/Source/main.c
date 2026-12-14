#include "xparameters.h"
#include "xstatus.h"
#include <xil_printf.h>
#include "xgpiops.h"
#include "sleep.h"

// 器件 ID 与 PS/PL 端 LED 引脚编号
#define GPIO_DEVICE_ID  XPAR_XGPIOPS_0_DEVICE_ID

#define MIO_LED0		7		// PS_LED2（MIO 7）
#define MIO_LED1		8		// PS_LED1（MIO 8）
#define EMIO_LED0		54		// PL_LED1（EMIO 第 0 位 -> V15）
#define EMIO_LED1		55		// PL_LED2（EMIO 第 1 位 -> V13）

#define MIO_BANK		0		// Bank 0 对应 MIO[0:31]
#define EMIO_BANK		2		// Bank 2 对应 EMIO[0:31]

XGpioPs Gpio;	/* GPIO 驱动实例 */

int main(void)
{
	int Status;
	int count = 1;

	XGpioPs_Config *ConfigPtr;
	print("EMIO LED Flash Test! \r\n");

	/* 1. 查找配置并初始化 PS GPIO 驱动 */
	ConfigPtr = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
	Status = XGpioPs_CfgInitialize(&Gpio, ConfigPtr,
			ConfigPtr->BaseAddr);
	if (Status != XST_SUCCESS) {
			return XST_FAILURE;
		}

	/* 2. 设置 4 颗 LED 引脚为输出并使能输出驱动 */
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED0, 1);
	XGpioPs_SetDirectionPin(&Gpio, MIO_LED1, 1);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_LED0, 1);
	XGpioPs_SetDirectionPin(&Gpio, EMIO_LED1, 1);

	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED0, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, MIO_LED1, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LED0, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LED1, 1);

	/* 3. 初始状态全部熄灭 */
	XGpioPs_WritePin(&Gpio, MIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, MIO_LED0, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED0, 0x0);

	/* 4. 主循环：4 颗 LED 流水闪烁 10 轮 */
	while(count < 11)
	{
		int i = 1;
		for(i = 1; i < 5 ;i++)
		{
			switch(i)
			{
				case 1 :	// 点亮 PS_LED1（Bank 0 第 8 位）
				{
					XGpioPs_Write(&Gpio, MIO_BANK, 1 << MIO_LED1);
					sleep(1);
					XGpioPs_Write(&Gpio, MIO_BANK, 0 << MIO_LED1);
					printf("%d.Successfully ran MIO_LED1!\r\n",count);
					break;
				}

				case 2 :	// 点亮 PS_LED2（Bank 0 第 7 位）
				{
					XGpioPs_Write(&Gpio, MIO_BANK, 1 << MIO_LED0);
					sleep(1);
					XGpioPs_Write(&Gpio, MIO_BANK, 0 << MIO_LED0);
					printf("%d.Successfully ran MIO_LED2!\r\n",count);
					break;
				}
				case 3 :	// 点亮 PL_LED1（Bank 2 第 0 位）
				{
					XGpioPs_Write(&Gpio, EMIO_BANK, 1 << 0);
					sleep(1);
					XGpioPs_Write(&Gpio, EMIO_BANK, 0 << EMIO_LED0);
					printf("%d.Successfully ran EMIO_LED1!\r\n",count);
					break;
				}
				case 4:		// 点亮 PL_LED2（Bank 2 第 1 位）
				{
					XGpioPs_Write(&Gpio, EMIO_BANK, 1 << 1);
					sleep(1);
					XGpioPs_Write(&Gpio, EMIO_BANK, 0 << EMIO_LED1);
					printf("%d.Successfully ran EMIO_LED2!\r\n",count);
					break;
				}
				default:
					{
						XGpioPs_Write(&Gpio, MIO_BANK, 0x0);
						XGpioPs_Write(&Gpio, EMIO_BANK, 0x0);
						break;
					}
			}
		}

		printf("Successfully ran %d Times GPIO_EMIO Test!\r\n",count);
		sleep(1);
		count++;
	}

	/* 5. 测试结束后熄灭全部 LED */
    XGpioPs_WritePin(&Gpio, MIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, MIO_LED0, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED1, 0x0);
    XGpioPs_WritePin(&Gpio, EMIO_LED0, 0x0);
	print("Successfully Finished EMIO Test!\r\n");

	return XST_SUCCESS;
}
