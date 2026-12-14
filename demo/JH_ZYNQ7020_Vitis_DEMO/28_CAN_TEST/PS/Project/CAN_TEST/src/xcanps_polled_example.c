/**************************************************************************
 * 第 29 章：基于 PL 端 EMIO 的双路 CAN 外部回环测试（XCanPs 轮询模式）
 *
 * 硬件环境：JH-ZYNQ7020 开发板，CAN0 / CAN1 经 EMIO 引至 PL Bank 33，
 *          通过两片 SN65HVD230DR 收发器接入 J4 端子（CAN1/CAN2）。
 * 测试方法：短接 J4 的 CAN1_H<->CAN2_H 与 CAN1_L<->CAN2_L，双向校验。
 **************************************************************************/

#include "xcanps.h"
#include "xparameters.h"
#include "xil_printf.h"
#include <string.h>

/* 每帧数据区字数（XCANPS_MAX_FRAME_SIZE = 16 字节 = 4 字） */
#define XCANPS_MAX_FRAME_SIZE_IN_WORDS (XCANPS_MAX_FRAME_SIZE / sizeof(u32))

#define FRAME_DATA_LENGTH   8       /* 单帧有效数据字节数（最大 8 字节） */
#define TEST_MESSAGE_ID     2000    /* 标准帧 11-bit 标识符（0x7D0） */

/* 位定时参数：CAN 外设时钟 100 MHz 时，BRPR=29、TS1=15、TS2=2 对应
 * 100e6 / ((29 + 1) * (1 + 16 + 3)) = 166.67 kbps，两路配置一致即可互通 */
#define TEST_BTR_SYNCJUMPWIDTH      3
#define TEST_BTR_SECOND_TIMESEGMENT 2
#define TEST_BTR_FIRST_TIMESEGMENT  15
#define TEST_BRPR_BAUD_PRESCALAR    29

int CanInitial(u16 DeviceId, XCanPs *CanPtr);
int CanLoopback(XCanPs *CanInstPtr0, XCanPs *CanInstPtr1);
static int SendFrame(XCanPs *InstancePtr);
static int RecvFrame(XCanPs *InstancePtr);
static void PrintFrameData(const char *tag, u32 *FrameBuf);

/* 发送与接收帧缓存（全局 32-bit 对齐，便于在 Debug 视图中直接观察） */
static u32 TxFrame[XCANPS_MAX_FRAME_SIZE_IN_WORDS];
static u32 RxFrame[XCANPS_MAX_FRAME_SIZE_IN_WORDS];

static XCanPs Can0;
static XCanPs Can1;

int main(void)
{
    int Status;

    xil_printf("\r\n=== JH-ZYNQ7020 PL CAN0<->CAN1 Test ===\r\n");

    Status = CanInitial(XPAR_XCANPS_0_DEVICE_ID, &Can0);
    if (Status != XST_SUCCESS) {
        xil_printf("CAN0 Initial Failed\r\n");
        return XST_FAILURE;
    }

    Status = CanInitial(XPAR_XCANPS_1_DEVICE_ID, &Can1);
    if (Status != XST_SUCCESS) {
        xil_printf("CAN1 Initial Failed\r\n");
        return XST_FAILURE;
    }

    Status = CanLoopback(&Can0, &Can1);
    if (Status != XST_SUCCESS) {
        xil_printf("CAN Loopback Failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("Successfully ran CAN Polled Mode Example Test\r\n");
    return XST_SUCCESS;
}

/* 初始化单路 CAN 控制器：配置波特率分频、位定时并切换至正常收发模式 */
int CanInitial(u16 DeviceId, XCanPs *CanPtr)
{
    int Status;
    XCanPs *CanInstPtr = CanPtr;
    XCanPs_Config *ConfigPtr;

    ConfigPtr = XCanPs_LookupConfig(DeviceId);
    if (ConfigPtr == NULL) {
        return XST_FAILURE;
    }

    Status = XCanPs_CfgInitialize(CanInstPtr, ConfigPtr,
                                  ConfigPtr->BaseAddr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    /* 执行控制器内部自检，确认寄存器与驱动工作正常 */
    Status = XCanPs_SelfTest(CanInstPtr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    /* 进入配置模式设置 BRPR 与 BTR */
    XCanPs_EnterMode(CanInstPtr, XCANPS_MODE_CONFIG);
    while (XCanPs_GetMode(CanInstPtr) != XCANPS_MODE_CONFIG);

    XCanPs_SetBaudRatePrescaler(CanInstPtr, TEST_BRPR_BAUD_PRESCALAR);
    XCanPs_SetBitTiming(CanInstPtr, TEST_BTR_SYNCJUMPWIDTH,
                        TEST_BTR_SECOND_TIMESEGMENT,
                        TEST_BTR_FIRST_TIMESEGMENT);

    /* 切换至 Normal 模式，经由外部收发器与总线通信 */
    XCanPs_EnterMode(CanInstPtr, XCANPS_MODE_NORMAL);
    while (XCanPs_GetMode(CanInstPtr) != XCANPS_MODE_NORMAL);

    return Status;
}

/* 双路外部互发测试：先 CAN0 -> CAN1，清空接收缓冲后再 CAN1 -> CAN0 */
int CanLoopback(XCanPs *CanInstPtr0, XCanPs *CanInstPtr1)
{
    int Status;

    Status = SendFrame(CanInstPtr0);
    if (Status != XST_SUCCESS) {
        return Status;
    }
    Status = RecvFrame(CanInstPtr1);
    if (Status != XST_SUCCESS) {
        return Status;
    }
    PrintFrameData("CAN0 -> CAN1 RX OK", RxFrame);

    memset(RxFrame, 0, XCANPS_MAX_FRAME_SIZE);

    Status = SendFrame(CanInstPtr1);
    if (Status != XST_SUCCESS) {
        return Status;
    }
    Status = RecvFrame(CanInstPtr0);
    if (Status != XST_SUCCESS) {
        return Status;
    }
    PrintFrameData("CAN1 -> CAN0 RX OK", RxFrame);

    return Status;
}

/* 构造标准 CAN 数据帧（ID=2000，8 字节递增数据 0x00~0x07）并轮询发送 */
static int SendFrame(XCanPs *InstancePtr)
{
    u8 *FramePtr;
    int Index;

    TxFrame[0] = (u32)XCanPs_CreateIdValue((u32)TEST_MESSAGE_ID,
                                            0, 0, 0, 0);
    TxFrame[1] = (u32)XCanPs_CreateDlcValue((u32)FRAME_DATA_LENGTH);

    FramePtr = (u8 *)(&TxFrame[2]);
    for (Index = 0; Index < FRAME_DATA_LENGTH; Index++) {
        *FramePtr++ = (u8)Index;
    }

    while (XCanPs_IsTxFifoFull(InstancePtr) == TRUE);

    return XCanPs_Send(InstancePtr, TxFrame);
}

/* 等待接收 FIFO 非空，读取帧并比对 ID、DLC 与数据载荷 */
static int RecvFrame(XCanPs *InstancePtr)
{
    u8 *FramePtr;
    int Status;
    int Index;

    while (XCanPs_IsRxEmpty(InstancePtr) == TRUE);

    Status = XCanPs_Recv(InstancePtr, RxFrame);
    if (Status == XST_SUCCESS) {
        if (RxFrame[0] !=
            (u32)XCanPs_CreateIdValue((u32)TEST_MESSAGE_ID, 0, 0, 0, 0)) {
            return XST_LOOPBACK_ERROR;
        }
        if ((RxFrame[1] & ~XCANPS_DLCR_TIMESTAMP_MASK) != TxFrame[1]) {
            return XST_LOOPBACK_ERROR;
        }

        FramePtr = (u8 *)(&RxFrame[2]);
        for (Index = 0; Index < FRAME_DATA_LENGTH; Index++) {
            if (*FramePtr++ != (u8)Index) {
                return XST_LOOPBACK_ERROR;
            }
        }
    }

    return Status;
}

/* 通过串口打印收到的 CAN 数据帧字节内容 */
static void PrintFrameData(const char *tag, u32 *FrameBuf)
{
    u8 *DataPtr = (u8 *)(&FrameBuf[2]);
    int Index;

    xil_printf("%s (ID=%d, DLC=%d): ", tag,
               TEST_MESSAGE_ID, FRAME_DATA_LENGTH);
    for (Index = 0; Index < FRAME_DATA_LENGTH; Index++) {
        xil_printf("%02X ", DataPtr[Index]);
    }
    xil_printf("\r\n");
}
