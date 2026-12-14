/*
 * PS 端 QSPI Flash 底层驱动（支持 Winbond W25Q256FV 与 ISSI 器件）
 * 实现 Flash ID 读取、Quad 模式使能、扇区擦除、页编程及四线读校验
 */
#include <string.h>
#include "xparameters.h"
#include "xqspips.h"
#include "qspi_remote_update.h"

#define QSPI_DEVICE_ID      XPAR_XQSPIPS_0_DEVICE_ID

#define WRITE_STATUS_CMD    0x01
#define WRITE_CMD           0x02
#define READ_CMD            0x03
#define WRITE_DISABLE_CMD   0x04
#define READ_STATUS_CMD     0x05
#define WRITE_ENABLE_CMD    0x06
#define FAST_READ_CMD       0x0B
#define READ_STATUS2_CMD    0x35
#define WRITE_STATUS2_CMD   0x31
#define DUAL_READ_CMD       0x3B
#define QUAD_READ_CMD       0x6B
#define BULK_ERASE_CMD      0xC7
#define SEC_ERASE_CMD       0xD8
#define READ_ID             0x9F

#define COMMAND_OFFSET      0
#define ADDRESS_1_OFFSET    1
#define ADDRESS_2_OFFSET    2
#define ADDRESS_3_OFFSET    3
#define DATA_OFFSET         4
#define DUMMY_SIZE          1
#define RD_ID_SIZE          4
#define BULK_ERASE_SIZE     1
#define SEC_ERASE_SIZE      4
#define OVERHEAD_SIZE       4

#define SECTOR_SIZE         0x10000
#define NUM_SECTORS         0x200
#define PAGE_SIZE           256

void FlashErase(XQspiPs *QspiPtr, u32 Address, u32 ByteCount);
void FlashWrite(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command);
void FlashRead(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command);
int FlashReadID(void);
void FlashQuadEnable(XQspiPs *QspiPtr);

static XQspiPs QspiInstance;

u8 ReadBuffer[PAGE_SIZE + DATA_OFFSET + DUMMY_SIZE];
u8 WriteBuffer[PAGE_SIZE + DATA_OFFSET];

// 初始化 QSPI 控制器、读取 Flash ID 并使能四线（Quad）模式
int qspi_init(void)
{
    int Status;
    XQspiPs_Config *QspiConfig;

    QspiConfig = XQspiPs_LookupConfig(QSPI_DEVICE_ID);
    if (QspiConfig == NULL) {
        return XST_FAILURE;
    }

    Status = XQspiPs_CfgInitialize(&QspiInstance, QspiConfig,
                                   QspiConfig->BaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XQspiPs_SetOptions(&QspiInstance,
                       XQSPIPS_FORCE_SSELECT_OPTION |
                       XQSPIPS_HOLD_B_DRIVE_OPTION);
    XQspiPs_SetClkPrescaler(&QspiInstance, XQSPIPS_CLK_PRESCALE_8);
    XQspiPs_SetSlaveSelect(&QspiInstance);

    if (FlashReadID() != XST_SUCCESS) {
        return XST_FAILURE;
    }
    FlashQuadEnable(&QspiInstance);
    return XST_SUCCESS;
}

// 按擦除 -> 页编程 -> 四线读回校验流程更新 QSPI Flash
int qspi_update(u32 total_bytes, const u8 *flash_data)
{
    u8 *BufferPtr;
    u8 pre_percent = 255;
    u8 process_percent = 0;
    u32 writed_len = 0;
    u32 readed_len = 0;
    u32 write_addr = 0;
    u32 read_addr = 0;
    u32 chunk;
    char msg[64];
    float start_time, over_time, elapsed_time;
    u32 i;
    u32 total_page;

    if (total_bytes == 0 || flash_data == NULL) {
        return XST_FAILURE;
    }
    total_page = (total_bytes + PAGE_SIZE - 1U) / PAGE_SIZE;

    printf("Performing Erase Operation...\r\n");
    sent_msg("Performing Erase Operation...\r\n");
    start_time = get_time_s();
    FlashErase(&QspiInstance, 0, total_bytes);
    over_time = get_time_s();
    elapsed_time = over_time - start_time;
    printf("Erase Operation Successful.\r\n");
    printf("INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg("Erase Operation Successful.\r\n");
    sprintf(msg, "INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg(msg);

    printf("Performing Program Operation...\r\n");
    sent_msg("Performing Program Operation...\r\n");
    start_time = get_time_s();
    for (i = 0; i < total_page; i++) {
        process_percent = (u8)((writed_len * 10ULL) / total_bytes);
        if (process_percent != pre_percent) {
            process_print(process_percent);
            pre_percent = process_percent;
        }
        chunk = (total_bytes - writed_len >= PAGE_SIZE)
                    ? PAGE_SIZE
                    : (total_bytes - writed_len);
        memset(&WriteBuffer[DATA_OFFSET], 0xFF, PAGE_SIZE);
        memcpy(&WriteBuffer[DATA_OFFSET], &flash_data[writed_len], chunk);
        FlashWrite(&QspiInstance, write_addr, PAGE_SIZE, WRITE_CMD);
        writed_len += PAGE_SIZE;
        write_addr += PAGE_SIZE;
    }
    process_print(10);
    over_time = get_time_s();
    elapsed_time = over_time - start_time;
    printf("Program Operation Successful.\r\n");
    printf("INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg("Program Operation Successful.\r\n");
    sprintf(msg, "INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg(msg);

    BufferPtr = &ReadBuffer[DATA_OFFSET + DUMMY_SIZE];
    printf("Performing Verify Operation...\r\n");
    sent_msg("Performing Verify Operation...\r\n");
    memset(ReadBuffer, 0x00, sizeof(ReadBuffer));
    pre_percent = 255;
    start_time = get_time_s();
    while (readed_len < total_bytes) {
        process_percent = (u8)((readed_len * 10ULL) / total_bytes);
        if (process_percent != pre_percent) {
            process_print(process_percent);
            pre_percent = process_percent;
        }
        FlashRead(&QspiInstance, read_addr, PAGE_SIZE, QUAD_READ_CMD);
        chunk = (total_bytes - readed_len >= PAGE_SIZE)
                    ? PAGE_SIZE
                    : (total_bytes - readed_len);
        for (i = 0; i < chunk; i++) {
            if (BufferPtr[i] != flash_data[readed_len + i]) {
                goto error_printf;
            }
        }
        readed_len += PAGE_SIZE;
        read_addr += PAGE_SIZE;
    }
    process_print(10);
    over_time = get_time_s();
    elapsed_time = over_time - start_time;
    printf("Verify Operation Successful.\r\n");
    printf("INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg("Verify Operation Successful.\r\n");
    sprintf(msg, "INFO:Elapsed time = %2.3f sec.\r\n", elapsed_time);
    sent_msg(msg);
    return XST_SUCCESS;

error_printf:
    printf("Verify error @ 0x%lx: exp=0x%x, got=0x%x\r\n",
           (unsigned long)(read_addr + i),
           flash_data[readed_len + i], BufferPtr[i]);
    sprintf(msg, "Verify data error at address 0x%lx.\r\n",
            (unsigned long)(read_addr + i));
    sent_msg(msg);
    return XST_FAILURE;
}

// 轮询 Flash 状态寄存器 WIP 位直至写/擦除操作完成
static void FlashWaitReady(XQspiPs *QspiPtr)
{
    u8 ReadStatusCmd[] = { READ_STATUS_CMD, 0 };
    u8 FlashStatus[2];

    while (1) {
        XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                               sizeof(ReadStatusCmd));
        if ((FlashStatus[1] & 0x01) == 0) {
            break;
        }
    }
}

// 向指定地址写入单页（<= 256 字节）数据
void FlashWrite(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };

    XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                           sizeof(WriteEnableCmd));
    WriteBuffer[COMMAND_OFFSET]   = Command;
    WriteBuffer[ADDRESS_1_OFFSET] = (u8)((Address & 0xFF0000U) >> 16);
    WriteBuffer[ADDRESS_2_OFFSET] = (u8)((Address & 0xFF00U) >> 8);
    WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFFU);

    XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL,
                           ByteCount + OVERHEAD_SIZE);
    FlashWaitReady(QspiPtr);
}

// 从指定地址读取数据（Fast/Dual/Quad 读需追加 1 个哑字节）
void FlashRead(XQspiPs *QspiPtr, u32 Address, u32 ByteCount, u8 Command)
{
    WriteBuffer[COMMAND_OFFSET]   = Command;
    WriteBuffer[ADDRESS_1_OFFSET] = (u8)((Address & 0xFF0000U) >> 16);
    WriteBuffer[ADDRESS_2_OFFSET] = (u8)((Address & 0xFF00U) >> 8);
    WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFFU);

    if ((Command == FAST_READ_CMD) || (Command == DUAL_READ_CMD) ||
        (Command == QUAD_READ_CMD)) {
        ByteCount += DUMMY_SIZE;
    }
    XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, ReadBuffer,
                           ByteCount + OVERHEAD_SIZE);
}

// 按 64 KB 扇区擦除目标地址范围
void FlashErase(XQspiPs *QspiPtr, u32 Address, u32 ByteCount)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };
    u32 Sector;
    u32 total_sector;
    u8 pre_percent = 255;
    u8 process_percent = 0;

    if (ByteCount == (NUM_SECTORS * SECTOR_SIZE)) {
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        WriteBuffer[COMMAND_OFFSET] = BULK_ERASE_CMD;
        XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL, BULK_ERASE_SIZE);
        FlashWaitReady(QspiPtr);
        return;
    }

    total_sector = (ByteCount + SECTOR_SIZE - 1U) / SECTOR_SIZE;
    for (Sector = 0; Sector < total_sector; Sector++) {
        process_percent = (u8)((Sector * 10ULL) / total_sector);
        if (process_percent != pre_percent) {
            process_print(process_percent);
            pre_percent = process_percent;
        }
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        WriteBuffer[COMMAND_OFFSET]   = SEC_ERASE_CMD;
        WriteBuffer[ADDRESS_1_OFFSET] = (u8)(Address >> 16);
        WriteBuffer[ADDRESS_2_OFFSET] = (u8)(Address >> 8);
        WriteBuffer[ADDRESS_3_OFFSET] = (u8)(Address & 0xFFU);
        XQspiPs_PolledTransfer(QspiPtr, WriteBuffer, NULL, SEC_ERASE_SIZE);
        FlashWaitReady(QspiPtr);
        Address += SECTOR_SIZE;
    }
    process_print(10);
}

// 读取 QSPI Flash JEDEC 厂商与容量 ID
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

    printf("FlashID=0x%x 0x%x 0x%x\r\n",
           ReadBuffer[1], ReadBuffer[2], ReadBuffer[3]);
    return XST_SUCCESS;
}

// 根据 JEDEC 厂商 ID 使能四线（Quad）模式 QE 位
void FlashQuadEnable(XQspiPs *QspiPtr)
{
    u8 WriteEnableCmd = { WRITE_ENABLE_CMD };
    u8 ReadStatusCmd[] = { READ_STATUS_CMD, 0 };
    u8 ReadStatus2Cmd[] = { READ_STATUS2_CMD, 0 };
    u8 QuadEnableCmd[2] = { WRITE_STATUS_CMD, 0 };
    u8 WriteSr2Cmd[2] = { WRITE_STATUS2_CMD, 0 };
    u8 FlashStatus[2];

    if (ReadBuffer[1] == 0x9D) {
        XQspiPs_PolledTransfer(QspiPtr, ReadStatusCmd, FlashStatus,
                               sizeof(ReadStatusCmd));
        QuadEnableCmd[1] = FlashStatus[1] | (1U << 6);
        XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                               sizeof(WriteEnableCmd));
        XQspiPs_PolledTransfer(QspiPtr, QuadEnableCmd, NULL,
                               sizeof(QuadEnableCmd));
        FlashWaitReady(QspiPtr);
    } else if ((ReadBuffer[1] == 0xEF) || (ReadBuffer[1] == 0xC8)) {
        // Winbond W25Q256FV（0xEF）/ GigaDevice（0xC8）：QE 在 SR2 bit 1
        XQspiPs_PolledTransfer(QspiPtr, ReadStatus2Cmd, FlashStatus,
                               sizeof(ReadStatus2Cmd));
        if ((FlashStatus[1] & 0x02U) == 0) {
            WriteSr2Cmd[1] = FlashStatus[1] | 0x02U;
            XQspiPs_PolledTransfer(QspiPtr, &WriteEnableCmd, NULL,
                                   sizeof(WriteEnableCmd));
            XQspiPs_PolledTransfer(QspiPtr, WriteSr2Cmd, NULL,
                                   sizeof(WriteSr2Cmd));
            FlashWaitReady(QspiPtr);
        }
    }
}
