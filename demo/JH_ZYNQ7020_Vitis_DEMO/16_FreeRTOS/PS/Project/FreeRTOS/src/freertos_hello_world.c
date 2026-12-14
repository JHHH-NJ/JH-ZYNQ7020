/* FreeRTOS 核心与外设驱动头文件 */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xgpiops.h"

/* 定时器编号、节拍延时参数与运行次数阈值 */
#define TIMER_ID              1
#define DELAY_1_SECOND        1000UL
#define DELAY_10_SECONDS      10000UL
#define TIMER_CHECK_THRESHOLD 9

/* PS GPIO 器件 ID 与 MIO8 引脚（对应丝印 LED3） */
#define GPIO_DEVICE_ID        XPAR_XGPIOPS_0_DEVICE_ID
#define PS_LED1_MIO           8

static void prvTxTask(void *pvParameters);
static void prvRxTask(void *pvParameters);
static void prvPsLedTask(void *pvParameters);
static void vTimerCallback(TimerHandle_t pxTimer);

static TaskHandle_t xTxTask = NULL;
static TaskHandle_t xRxTask = NULL;
static QueueHandle_t xQueue = NULL;
static TimerHandle_t xTimer = NULL;

static XGpioPs Gpio;
static unsigned int PsLedVal = 0;
static char HWstring[15] = "JH-ZYNQ7020";
static long RxtaskCntr = 0;

int main(void)
{
	const TickType_t x10seconds = pdMS_TO_TICKS(DELAY_10_SECONDS);

	xil_printf("Hello from Freertos example main\r\n");

	/* 创建发送、接收及 PS_LED1 控制三个并发任务 */
	xTaskCreate(prvTxTask,
		(const char *)"Tx",
		configMINIMAL_STACK_SIZE,
		NULL,
		tskIDLE_PRIORITY,
		&xTxTask);

	xTaskCreate(prvRxTask,
		(const char *)"Rx",
		configMINIMAL_STACK_SIZE,
		NULL,
		tskIDLE_PRIORITY + 1,
		&xRxTask);

	xTaskCreate(prvPsLedTask,
		(const char *)"Ps_Led",
		configMINIMAL_STACK_SIZE,
		NULL,
		tskIDLE_PRIORITY + 1,
		NULL);

	/* 创建深度为 1、单元长度为 15 字节的消息队列 */
	xQueue = xQueueCreate(1, sizeof(HWstring));
	configASSERT(xQueue);

	/* 创建并启动 10 秒单次软件定时器 */
	xTimer = xTimerCreate((const char *)"Timer",
		x10seconds,
		pdFALSE,
		(void *)TIMER_ID,
		vTimerCallback);
	configASSERT(xTimer);
	xTimerStart(xTimer, 0);

	/* 启动 FreeRTOS 任务调度器 */
	vTaskStartScheduler();

	/* 调度器正常运行时不会执行到此处，否则通常为堆内存不足 */
	for (;;);
}

/* 发送任务：每隔 1 秒向消息队列写入一次字符串 */
static void prvTxTask(void *pvParameters)
{
	const TickType_t x1second = pdMS_TO_TICKS(DELAY_1_SECOND);
	(void)pvParameters;

	for (;;) {
		vTaskDelay(x1second);
		xQueueSend(xQueue, HWstring, 0UL);
	}
}

/* 接收任务：阻塞等待队列数据，读出后打印字符串并累计执行次数 */
static void prvRxTask(void *pvParameters)
{
	char Recdstring[15] = "";
	(void)pvParameters;

	for (;;) {
		xQueueReceive(xQueue, Recdstring, portMAX_DELAY);
		xil_printf(
			"Rx task received string from Tx task: %s\r\n",
			Recdstring);
		xil_printf(
			"The number of Rx task executions is %d\r\n",
			RxtaskCntr);
		RxtaskCntr++;
	}
}

/* 定时器回调：10 秒到期后校验收发次数并删除 Tx/Rx 任务 */
static void vTimerCallback(TimerHandle_t pxTimer)
{
	long lTimerId;
	configASSERT(pxTimer);

	lTimerId = (long)pvTimerGetTimerID(pxTimer);
	if (lTimerId != TIMER_ID) {
		xil_printf("FreeRTOS Hello World Example FAILED\r\n");
	}

	if (RxtaskCntr >= TIMER_CHECK_THRESHOLD) {
		xil_printf(
			"Successfully ran FreeRTOS Hello World Example\r\n");
	} else {
		xil_printf("FreeRTOS Hello World Example FAILED\r\n");
	}

	vTaskDelete(xRxTask);
	vTaskDelete(xTxTask);
}

/* LED 闪烁任务：初始化 MIO8 并以 1 秒周期翻转 LED3 亮灭状态 */
static void prvPsLedTask(void *pvParameters)
{
	const TickType_t x1second = pdMS_TO_TICKS(DELAY_1_SECOND);
	XGpioPs_Config *ConfigPtr;
	(void)pvParameters;

	ConfigPtr = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
	XGpioPs_CfgInitialize(&Gpio, ConfigPtr, ConfigPtr->BaseAddr);

	XGpioPs_SetDirectionPin(&Gpio, PS_LED1_MIO, 1);
	XGpioPs_SetOutputEnablePin(&Gpio, PS_LED1_MIO, 1);

	for (;;) {
		XGpioPs_WritePin(&Gpio, PS_LED1_MIO, PsLedVal);
		PsLedVal = ~PsLedVal & 0x1U;
		vTaskDelay(x1second);
	}
}
