#include <string.h>
#include "xparameters.h"
#include "xqspips.h"                // PS QSPI 控制器驱动
#include "xil_printf.h"

#define QSPI_DEVICE_ID      XPAR_XQSPIPS_0_DEVICE_ID

// Flash 操作指令（0x35/0x31 为 Winbond 状态寄存器 2 QE 位访问指令）
#define WRITE_STATUS_CMD    0x01
#define WRITE_CMD           0x02
#define READ_CMD            0x03
#define WRITE_DISABLE_CMD   0x04
#define READ_STATUS_CMD     0x05
#define WRITE_ENABLE_CMD    0x06
#define FAST_READ_CMD       0x0B
#define READ_STATUS2_CMD    0x35    // 读状态寄存器 2（Winbond 等器件 QE 位）
#define WRITE_STATUS2_CMD   0x31    // 写状态寄存器 2
#define DUAL_READ_CMD       0x3B
#define QUAD_READ_CMD       0x6B
#define BULK_ERASE_CMD      0xC7
#define SEC_ERASE_CMD       0xD8    // 64 KB Block 擦除
#define READ_ID             0x9F

// 缓冲区字段偏移与指令/哑字节开销（1B 指令 + 3B 地址 + 1B 哑字节）
#define COMMAND_OFFSET      0
#define ADDRESS_1_OFFSET    1
#define ADDRESS_2_OFFSET    2
#define ADDRESS_3_OFFSET    3
#define DATA_OFFSET         4       // 有效数据起始偏移
#define DUMMY_OFFSET        4

#define DUMMY_SIZE          1       // 快速/多线读所需的哑字节数
#define RD_ID_SIZE          4
#define BULK_ERASE_SIZE     1
#define SEC_ERASE_SIZE      4
#define OVERHEAD_SIZE       4       // 1B 指令 + 3B 地址

// W25Q256FV 容量与分页参数（32 MB：512 个 64 KB 扇区，页大小 256 B）
#define SECTOR_SIZE         0x10000
#define NUM_SECTORS         0x200
#define NUM_PAGES           0x20000
#define PAGE_SIZE           256

#define PAGE_COUNT          16      // 本次测试连续读写 16 页（共 4096 B）
#define TEST_ADDRESS        0x00055000
#define UNIQUE_VALUE        0x05
#define MAX_DATA            (PAGE_COUNT * PAGE_SIZE)

void FlashErase(XQspiPs *QspiPtr, u32 Address, u32 ByteCount);
void FlashWrite(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command);
void FlashRead(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command);
int  FlashReadID(void);
void FlashQuadEnable(XQspiPs *QspiPtr);
int  QspiFlashPolledExample(XQspiPs *QspiInstancePtr, u16 QspiDeviceId);

static XQspiPs QspiInstance;        // QSPI 控制器驱动实例
int Test = 5;                       // 测试数据递增偏移基准值

u8 ReadBuffer[MAX_DATA + DATA_OFFSET + DUMMY_SIZE];
u8 WriteBuffer[PAGE_SIZE + DATA_OFFSET];

int main(void)
{
    int Status;
    xil_printf("QSPI Flash Polled Example Test \r\n");

    Status = QspiFlashPolledExample(&QspiInstance, QSPI_DEVICE_ID);
    if (Status != XST_SUCCESS) {
        xil_printf("QSPI Flash Polled Example Test Failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("Successfully ran QSPI Flash Polled Example Test\r\n");
    return XST_SUCCESS;
}

int QspiFlashPolledExample(XQspiPs *QspiInstancePtr, u16 QspiDeviceId)
{
    int Status;
    u8 *BufferPtr;
    u8 UniqueValue;
    int Count;
    int Page;
    XQspiPs_Config *QspiConfig;

    // 1. 查找配置并初始化 QSPI 控制器驱动
    QspiConfig = XQspiPs_LookupConfig(QspiDeviceId);
    if (NULL == QspiConfig) {
        return XST_FAILURE;
    }
    Status = XQspiPs_CfgInitialize(QspiInstancePtr, QspiConfig,
                                   QspiConfig->BaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // 2. 初始化写测试数据与接收缓冲区
    for (UniqueValue = UNIQUE_VALUE, Count = 0; Count < PAGE_SIZE;
         Count++, UniqueValue++) {
        WriteBuffer[DATA_OFFSET + Count] = (u8)(UniqueValue + Test);
    }
    memset(ReadBuffer, 0x00, sizeof(ReadBuffer));

    // 3. 配置为手动启动与手动片选模式，并设置 8 分频时钟
    XQspiPs_SetOptions(QspiInstancePtr, XQSPIPS_MANUAL_START_OPTION |
                                        XQSPIPS_FORCE_SSELECT_OPTION |
                                        XQSPIPS_HOLD_B_DRIVE_OPTION);
    XQspiPs_SetClkPrescaler(QspiInstancePtr, XQSPIPS_CLK_PRESCALE_8);
    XQspiPs_SetSlaveSelect(QspiInstancePtr);

    // 4. 读取 Flash JEDEC ID 并开启 Quad（四线）使能位
    if (FlashReadID() != XST_SUCCESS) {
        return XST_FAILURE;
    }
    FlashQuadEnable(QspiInstancePtr);

    // 5. 擦除目标扇区并按页写入测试数据
    FlashErase(QspiInstancePtr, TEST_ADDRESS, MAX_DATA);
    for (Page = 0; Page < PAGE_COUNT; Page++) {
        FlashWrite(QspiInstancePtr, (Page * PAGE_SIZE) + TEST_ADDRESS,
                   PAGE_SIZE, WRITE_CMD);
    }

    // 6. 使用四线模式（QUAD_READ_CMD）读回数据并逐字节校验
    FlashRead(QspiInstancePtr, TEST_ADDRESS, MAX_DATA, QUAD_READ_CMD);
    BufferPtr = &ReadBuffer[DATA_OFFSET + DUMMY_SIZE];
    for (UniqueValue = UNIQUE_VALUE, Count = 0; Count < MAX_DATA;
         Count++, UniqueValue++) {
        if (BufferPtr[Count] != (u8)(UniqueValue + Test)) {
            return XST_FAILURE;
        }
    }

    return XST_SUCCESS;
}

void FlashWrite(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };
    u8 ReadStatusCmd[] = { READ_STATUS_CMD, 0 };
    u8 FlashStatus[2];

    XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                           sizeof(WriteEnableCmd));

    WriteBuffer[COMMAND_OFFSET]   = Command;
    WriteBuffer[ADDRESS_1_OFFSET] = (u8)((Address & 0xFF0000) >> 16);
    WriteBuffer[ADDRESS_2_OFFSET] = (u8)((Address & 0xFF00) >> 8);
    WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFF);

    XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL,
                           ByteCount + OVERHEAD_SIZE);

    while (1) {
        XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                               sizeof(ReadStatusCmd));
        if ((FlashStatus[1] & 0x01) == 0) {
            break;
        }
    }
}

void FlashRead(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command)
{
    WriteBuffer[COMMAND_OFFSET]   = Command;
    WriteBuffer[ADDRESS_1_OFFSET] = (u8)((Address & 0xFF0000) >> 16);
    WriteBuffer[ADDRESS_2_OFFSET] = (u8)((Address & 0xFF00) >> 8);
    WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFF);

    if ((Command == FAST_READ_CMD) || (Command == DUAL_READ_CMD) ||
        (Command == QUAD_READ_CMD)) {
        ByteCount += DUMMY_SIZE;
    }

    XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, ReadBuffer,
                           ByteCount + OVERHEAD_SIZE);
}

void FlashErase(XQspiPs *QspiPtr, u32 Address, u32 ByteCount)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };
    u8 ReadStatusCmd[] = { READ_STATUS_CMD, 0 };
    u8 FlashStatus[2];
    int Sector;

    if (ByteCount == (NUM_SECTORS * SECTOR_SIZE)) {
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        WriteBuffer[COMMAND_OFFSET] = BULK_ERASE_CMD;
        XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL, BULK_ERASE_SIZE);
        while (1) {
            XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                                   sizeof(ReadStatusCmd));
            if ((FlashStatus[1] & 0x01) == 0) {
                break;
            }
        }
        return;
    }

    for (Sector = 0; Sector < ((ByteCount / SECTOR_SIZE) + 1); Sector++) {
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        WriteBuffer[COMMAND_OFFSET]   = SEC_ERASE_CMD;
        WriteBuffer[ADDRESS_1_OFFSET] = (u8)(Address >> 16);
        WriteBuffer[ADDRESS_2_OFFSET] = (u8)(Address >> 8);
        WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFF);
        XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL, SEC_ERASE_SIZE);

        while (1) {
            XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                                   sizeof(ReadStatusCmd));
            if ((FlashStatus[1] & 0x01) == 0) {
                break;
            }
        }
        Address += SECTOR_SIZE;
    }
}

int FlashReadID(void)
{
    int Status;

    WriteBuffer[COMMAND_OFFSET]   = READ_ID;
    WriteBuffer[ADDRESS_1_OFFSET] = 0x23;
    WriteBuffer[ADDRESS_2_OFFSET] = 0x08;
    WriteBuffer[ADDRESS_3_OFFSET] = 0x09;

    Status = XQspiPs_PolledTransfer(&QspiInstance, WriteBuffer, ReadBuffer,
                                    RD_ID_SIZE);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    xil_printf("FlashID=0x%x 0x%x 0x%x\n\r",
               ReadBuffer[1], ReadBuffer[2], ReadBuffer[3]);
    return XST_SUCCESS;
}

// 根据 JEDEC 厂商 ID 使能 Flash Quad（四线）模式 QE 位
void FlashQuadEnable(XQspiPs *QspiPtr)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };
    u8 ReadStatusCmd[] = { READ_STATUS_CMD, 0 };
    u8 ReadStatus2Cmd[] = { READ_STATUS2_CMD, 0 };
    u8 QuadEnableCmd[2] = { WRITE_STATUS_CMD, 0 };
    u8 WriteSr2Cmd[2] = { WRITE_STATUS2_CMD, 0 };
    u8 FlashStatus[2];

    if (ReadBuffer[1] == 0x9D) {
        // ISSI 器件：QE 位位于状态寄存器 1 bit 6
        XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                               sizeof(ReadStatusCmd));
        QuadEnableCmd[1] = FlashStatus[1] | (1 << 6);
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        XQspiPs_PolledTransfer(QspiPtr, QuadEnableCmd, NULL,
                               sizeof(QuadEnableCmd));
    } else if ((ReadBuffer[1] == 0xEF) || (ReadBuffer[1] == 0xC8)) {
        // Winbond W25Q256FV（0xEF）/ GigaDevice（0xC8）：QE 位于状态寄存器 2 bit 1
        XQspiPs_PolledTransfer(QspiPtr, ReadStatus2Cmd, FlashStatus,
                               sizeof(ReadStatus2Cmd));
        if ((FlashStatus[1] & 0x02) == 0) {
            WriteSr2Cmd[1] = FlashStatus[1] | 0x02;
            XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                                   sizeof(WriteEnableCmd));
            XQspiPs_PolledTransfer(QspiPtr, WriteSr2Cmd, NULL,
                                   sizeof(WriteSr2Cmd));
        }
    }
}
