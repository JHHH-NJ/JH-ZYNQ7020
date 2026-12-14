#include "xparameters.h"        // 器件外设参数与基地址定义
#include "xadcps.h"             // PS-XADC 硬核驱动头文件
#include "stdio.h"              // 标准格式化输出函数（支持 %f 浮点）
#include "xil_printf.h"         // 轻量级串口打印头文件
#include "sleep.h"              // 延时函数 sleep() 头文件

#define XADC_DEVICE_ID   XPAR_XADCPS_0_DEVICE_ID // PS-XADC 设备 ID

static XAdcPs xadc_inst;                         // XADC 驱动实例

int main(void)
{
    int status;
    XAdcPs_Config *ConfigPtr;

    u32 temp_rawdata = 0;       // 片上温度传感器原始数据
    u32 vcc_pint_rawdata = 0;   // PS 内核电压 VCCPINT 原始数据
    u32 vcc_paux_rawdata = 0;   // PS 辅助电压 VCCPAUX 原始数据
    u32 vcc_pddr_rawdata = 0;   // PS DDR 电压 VCCPDRO 原始数据
    u32 vcc_int_rawdata = 0;    // PL 内核电压 VCCINT 原始数据
    u32 vcc_aux_rawdata = 0;    // PL 辅助电压 VCCAUX 原始数据
    u32 vcc_bram_rawdata = 0;   // PL BRAM 电压 VBRAM 原始数据

    float temp = 0.0f;          // 换算后芯片结温（摄氏度）
    float vcc_pint = 0.0f;      // 换算后 PS 内核电压（V）
    float vcc_paux = 0.0f;      // 换算后 PS 辅助电压（V）
    float vcc_pddr = 0.0f;      // 换算后 PS DDR 电压（V）
    float vcc_int = 0.0f;       // 换算后 PL 内核电压（V）
    float vcc_aux = 0.0f;       // 换算后 PL 辅助电压（V）
    float vcc_bram = 0.0f;      // 换算后 PL BRAM 电压（V）

    // 查找并初始化 PS-XADC 驱动配置
    ConfigPtr = XAdcPs_LookupConfig(XADC_DEVICE_ID);
    if (NULL == ConfigPtr) {
        xil_printf("XADC LookupConfig Failed\r\n");
        return XST_FAILURE;
    }
    status = XAdcPs_CfgInitialize(&xadc_inst, ConfigPtr,
                                  ConfigPtr->BaseAddress);
    if (status != XST_SUCCESS) {
        xil_printf("XADC CfgInitialize Failed\r\n");
        return XST_FAILURE;
    }

    // 配置 XADC 为默认安全模式，自动周期扫描片上温度与各路电源传感器
    XAdcPs_SetSequencerMode(&xadc_inst, XADCPS_SEQ_MODE_SAFE);

    while (1) {
        // 读取片上温度原始 ADC 值并换算为摄氏度
        temp_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_TEMP);
        temp = XAdcPs_RawToTemperature(temp_rawdata);

        // 读取 PS 端三路核心电压原始数据并换算为伏特
        vcc_pint_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VCCPINT);
        vcc_pint = XAdcPs_RawToVoltage(vcc_pint_rawdata);

        vcc_paux_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VCCPAUX);
        vcc_paux = XAdcPs_RawToVoltage(vcc_paux_rawdata);

        vcc_pddr_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VCCPDRO);
        vcc_pddr = XAdcPs_RawToVoltage(vcc_pddr_rawdata);

        // 读取 PL 端三路核心电压原始数据并换算为伏特
        vcc_int_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VCCINT);
        vcc_int = XAdcPs_RawToVoltage(vcc_int_rawdata);

        vcc_aux_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VCCAUX);
        vcc_aux = XAdcPs_RawToVoltage(vcc_aux_rawdata);

        vcc_bram_rawdata = XAdcPs_GetAdcData(&xadc_inst, XADCPS_CH_VBRAM);
        vcc_bram = XAdcPs_RawToVoltage(vcc_bram_rawdata);

        // 通过串口打印原始值与实际物理量
        printf("Raw Temp    %5lu, Real Temp    %.2f C\r\n",
               temp_rawdata, temp);
        printf("Raw VccPInt %5lu, Real VccPInt %.3f V\r\n",
               vcc_pint_rawdata, vcc_pint);
        printf("Raw VccPAux %5lu, Real VccPAux %.3f V\r\n",
               vcc_paux_rawdata, vcc_paux);
        printf("Raw VccPDDR %5lu, Real VccPDDR %.3f V\r\n",
               vcc_pddr_rawdata, vcc_pddr);
        printf("Raw VccInt  %5lu, Real VccInt  %.3f V\r\n",
               vcc_int_rawdata, vcc_int);
        printf("Raw VccAux  %5lu, Real VccAux  %.3f V\r\n",
               vcc_aux_rawdata, vcc_aux);
        printf("Raw VccBram %5lu, Real VccBram %.3f V\r\n\r\n",
               vcc_bram_rawdata, vcc_bram);

        sleep(5);                                // 每隔 5 秒刷新一次采样结果
    }

    return 0;
}
