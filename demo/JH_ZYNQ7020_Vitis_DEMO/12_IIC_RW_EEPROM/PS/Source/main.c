#include "xparameters.h"
#include "sleep.h"
#include "xiicps.h"             // PS I2C 控制器驱动
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include "xplatform_info.h"

#define INTC_DEVICE_ID          XPAR_SCUGIC_SINGLE_DEVICE_ID
#define I2C0_DEVICE_ID          XPAR_XIICPS_0_DEVICE_ID
#define I2C0_INT_ID             XPAR_XIICPS_0_INTR

// I2C 速率与 AT24C256C 页读写测试参数（32 字节同页写入，起始地址 0）
#define IIC_SCLK_RATE           100000      // 100 kHz 标准速率
#define SLV_MON_LOOP_COUNT      0x0001FFFF  // 从机监控等待上限
#define PAGE_SIZE_32            32
#define EEPROM_START_ADDRESS    0

typedef u16 AddressType;                    // AT24C256C 使用 16 位字地址

int IicPsEepromIntrExample(void);
static int EepromWriteData(XIicPs *IicPtr, u16 ByteCount);
static int EepromReadData(XIicPs *IicPtr, u8 *BufferPtr, u16 ByteCount);
static void Handler(void *CallBackRef, u32 Event);
static int IicPsSlaveMonitor(u16 Address, u16 DeviceId, u32 Int_Id);
static int SetupInterruptSystem(XIicPs *IicPsPtr, u32 Int_Id);
static int IicPsFindEeprom(u16 *EepromAddrPtr, u32 *PageSizePtr);
static int IicPsConfig(u16 DeviceId, u32 Int_Id);

XIicPs IicInstance;                         // PS I2C0 控制器驱动实例
XScuGic GicInstance;                        // GIC 中断控制器实例

u8 WriteBuffer[sizeof(AddressType) + PAGE_SIZE_32];
u8 ReadBuffer[PAGE_SIZE_32];

// 中断服务函数同步更新的状态标志（防止编译器优化）
volatile u8 TransmitComplete;
volatile u8 ReceiveComplete;
volatile u32 TotalErrorCount;
volatile u32 SlaveResponse;

u16 EepromAddr = 0x50;                      // AT24C256C 7 位从机地址（0x50）
u16 EepromSlvAddr;
u32 PageSize;

int main(void)
{
    int Status;
    u32 Index;

    xil_printf("IIC EEPROM Interrupt Example Test\r\n");

    Status = IicPsEepromIntrExample();
    if (Status != XST_SUCCESS) {
        xil_printf("IIC EEPROM Interrupt Example Test Failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("Successfully ran IIC EEPROM Interrupt Example Test\r\n");
    for (Index = 0; Index < PageSize; Index++) {
        xil_printf("eeprom word address is %d\t,Data is %d\r\n",
                   Index, ReadBuffer[Index]);
    }

    return XST_SUCCESS;
}

// 查找 EEPROM，写入单页 32 字节（0~31）后再回读逐字节校验
int IicPsEepromIntrExample(void)
{
    u32 Index;
    int Status;
    AddressType Address = EEPROM_START_ADDRESS;
    int WrBfrOffset;

    Status = IicPsFindEeprom(&EepromSlvAddr, &PageSize);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // AT24C256 字地址为 16 位：先填 2 字节大端地址，再填 32 字节数据
    WriteBuffer[0] = (u8)(Address >> 8);
    WriteBuffer[1] = (u8)(Address);
    WrBfrOffset = 2;

    for (Index = 0; Index < PageSize; Index++) {
        WriteBuffer[WrBfrOffset + Index] = (u8)Index;
        ReadBuffer[Index] = 0;
    }

    Status = EepromWriteData(&IicInstance, WrBfrOffset + (u16)PageSize);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    Status = EepromReadData(&IicInstance, ReadBuffer, (u16)PageSize);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    for (Index = 0; Index < PageSize; Index++) {
        if (ReadBuffer[Index] != WriteBuffer[Index + WrBfrOffset]) {
            return XST_FAILURE;
        }
    }

    return XST_SUCCESS;
}

// 通过从机监控模式确认总线上 EEPROM 器件（0x50）已应答
static int IicPsFindEeprom(u16 *EepromAddrPtr, u32 *PageSizePtr)
{
    int Status;

    Status = IicPsSlaveMonitor(EepromAddr, I2C0_DEVICE_ID, I2C0_INT_ID);
    if (Status == XST_SUCCESS) {
        *EepromAddrPtr = EepromAddr;
        *PageSizePtr = PAGE_SIZE_32;
        return XST_SUCCESS;
    }
    return XST_FAILURE;
}

// 注册 GIC 中断处理链路并连接 I2C0 中断服务函数
static int SetupInterruptSystem(XIicPs *IicPsPtr, u32 Int_Id)
{
    int Status;
    XScuGic_Config *IntcConfig;

    IntcConfig = XScuGic_LookupConfig(INTC_DEVICE_ID);
    if (NULL == IntcConfig) {
        return XST_FAILURE;
    }
    Status = XScuGic_CfgInitialize(&GicInstance, IntcConfig,
                                   IntcConfig->CpuBaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(
        XIL_EXCEPTION_ID_IRQ_INT,
        (Xil_ExceptionHandler)XScuGic_InterruptHandler,
        &GicInstance);
    Xil_ExceptionEnable();

    Status = XScuGic_Connect(
        &GicInstance, Int_Id,
        (Xil_InterruptHandler)XIicPs_MasterInterruptHandler,
        (void *)IicPsPtr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    XScuGic_Enable(&GicInstance, Int_Id);
    return XST_SUCCESS;
}

// I2C 中断事件回调：更新收发完成、从机就绪与错误标志
static void Handler(void *CallBackRef, u32 Event)
{
    (void)CallBackRef;
    if (0 != (Event & XIICPS_EVENT_COMPLETE_SEND)) {
        TransmitComplete = TRUE;
    } else if (0 != (Event & XIICPS_EVENT_COMPLETE_RECV)) {
        ReceiveComplete = TRUE;
    } else if (0 != (Event & XIICPS_EVENT_SLAVE_RDY)) {
        SlaveResponse = TRUE;
    } else if (0 != (Event & XIICPS_EVENT_ERROR)) {
        TotalErrorCount++;
    }
}

// 初始化 I2C0 控制器、中断系统、状态回调及 100 kHz 时钟频率
static int IicPsConfig(u16 DeviceId, u32 Int_Id)
{
    int Status;
    XIicPs_Config *ConfigPtr;

    ConfigPtr = XIicPs_LookupConfig(DeviceId);
    if (NULL == ConfigPtr) {
        return XST_FAILURE;
    }
    Status = XIicPs_CfgInitialize(&IicInstance, ConfigPtr,
                                  ConfigPtr->BaseAddress);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    Status = SetupInterruptSystem(&IicInstance, Int_Id);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XIicPs_SetStatusHandler(&IicInstance, (void *)&IicInstance,
                            (XIicPs_IntrHandler)Handler);
    XIicPs_SetSClk(&IicInstance, IIC_SCLK_RATE);
    return XST_SUCCESS;
}

// 使用从机监控模式等待指定地址的从设备应答
static int IicPsSlaveMonitor(u16 Address, u16 DeviceId, u32 Int_Id)
{
    u32 Index = 0;
    XIicPs *IicPtr = &IicInstance;

    SlaveResponse = FALSE;
    if (IicPsConfig(DeviceId, Int_Id) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XIicPs_DisableAllInterrupts(IicPtr->Config.BaseAddress);
    XIicPs_EnableSlaveMonitor(&IicInstance, Address);

    TotalErrorCount = 0;
    while ((!SlaveResponse) && (Index < SLV_MON_LOOP_COUNT)) {
        Index++;
        if (0 != TotalErrorCount) {
            xil_printf("Test error unexpected NACK\r\n");
            return XST_FAILURE;
        }
    }

    if (Index >= SLV_MON_LOOP_COUNT) {
        return XST_FAILURE;
    }
    XIicPs_DisableSlaveMonitor(&IicInstance);
    return XST_SUCCESS;
}

// 主模式下以中断方式向 EEPROM 写入（2 字节地址 + 数据）
static int EepromWriteData(XIicPs *IicPtr, u16 ByteCount)
{
    TransmitComplete = FALSE;
    TotalErrorCount = 0;
    XIicPs_MasterSend(IicPtr, WriteBuffer, ByteCount, EepromSlvAddr);

    while (TransmitComplete == FALSE) {
        if (0 != TotalErrorCount) {
            return XST_FAILURE;
        }
    }
    while (XIicPs_BusIsBusy(IicPtr));

    // AT24C256C 内部写周期（tWR）最大约 5 ms，写入后延时等待完成
    usleep(10000);
    return XST_SUCCESS;
}

// 先写入 2 字节读取起始地址，再以中断方式读回指定长度数据
static int EepromReadData(XIicPs *IicPtr, u8 *BufferPtr, u16 ByteCount)
{
    AddressType Address = EEPROM_START_ADDRESS;
    int WrBfrOffset = 2;

    WriteBuffer[0] = (u8)(Address >> 8);
    WriteBuffer[1] = (u8)(Address);
    if (EepromWriteData(IicPtr, WrBfrOffset) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    ReceiveComplete = FALSE;
    TotalErrorCount = 0;
    XIicPs_MasterRecv(IicPtr, BufferPtr, ByteCount, EepromSlvAddr);

    while (ReceiveComplete == FALSE) {
        if (0 != TotalErrorCount) {
            return XST_FAILURE;
        }
    }
    while (XIicPs_BusIsBusy(IicPtr));
    return XST_SUCCESS;
}
