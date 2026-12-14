#include "display_demo.h"
#include "display_ctrl/display_ctrl.h"
#include <stdio.h>
#include <stdlib.h>
#include "xil_types.h"
#include "xil_cache.h"
#include "xparameters.h"
#include "xiicps.h"
#include "vdma.h"
#include "i2c/PS_i2c.h"
#include "xgpiops.h"
#include "xgpio.h"
#include "sleep.h"
#include "ov5640.h"
#include "config.h"
#include "demosaic.h"
#include "gamma_lut.h"
#include "xcsi.h"

#define DYNCLK_BASEADDR XPAR_AXI_DYNCLK_0_BASEADDR
#define VGA_VDMA_ID     XPAR_AXIVDMA_1_DEVICE_ID
#define DISP_VTC_ID     XPAR_VTC_0_DEVICE_ID

#if P1080 == 1
#define HORSIZE (1920 * 3)
#define VERSIZE 1080
#else
#define HORSIZE (1280 * 3)
#define VERSIZE 720
#endif

#define CAM_EMIO      54
#define LED_DEVICE_ID XPAR_AXI_GPIO_0_DEVICE_ID
#define LED_CHANNEL   1

XGpio Gpio_led;
XIicPs ps_i2c0;
XGpioPs Gpio;
XCsi mipiCsi;
DisplayCtrl dispCtrl;
XAxiVdma vdma;

u8 frameBuf[DISPLAY_NUM_FRAMES][DEMO_MAX_FRAME]
    __attribute__((aligned(256)));
u8 *pFrames[DISPLAY_NUM_FRAMES];

int PsGpioSetup(void);
int PLGpioSetup(void);

int main(void)
{
    int Status;
    int i;
    XAxiVdma_Config *vdmaConfig;
    XCsi_Config *csiConfig;
    u32 frameCountLast;
    u32 frameCountCurr;
    u32 crcErrorCount;

    xil_printf("\r\n=== JH-ZYNQ7020 AN5641 MIPI HDMI Test ===\r\n");

    for (i = 0; i < DISPLAY_NUM_FRAMES; i++) {
        pFrames[i] = frameBuf[i];
        memset(pFrames[i], 0, DEMO_MAX_FRAME);
        Xil_DCacheFlushRange((INTPTR)pFrames[i], DEMO_MAX_FRAME);
    }

    // 初始化 MIPI CSI-2 Rx 子系统（子核 BaseAddr 为相对偏移 0，需传入子系统基址）
    csiConfig = XCsi_LookupConfig(
        XPAR_MIPI_CSI2_RX_SUBSYST_0_RX_DEVICE_ID);
    if (csiConfig == NULL) {
        xil_printf("Csi LookupConfig failed\r\n");
        return XST_FAILURE;
    }
    Status = XCsi_CfgInitialize(
        &mipiCsi, csiConfig, XPAR_MIPI_CSI2_RX_SUBSYST_0_BASEADDR);
    if (Status != XST_SUCCESS) {
        xil_printf("Csi subsystem initial failed\r\n");
        return XST_FAILURE;
    }

    PsGpioSetup();
    PLGpioSetup();

    // 通过 EMIO 54 对 AN5641 摄像头模组执行上电复位脉冲
    XGpioPs_WritePin(&Gpio, CAM_EMIO, 0);
    usleep(1000000);
    XGpioPs_WritePin(&Gpio, CAM_EMIO, 1);
    usleep(1000000);

    // 初始化 EMIO I2C0（100 kHz）用于配置 OV5640 寄存器
    i2c_init(&ps_i2c0, XPAR_XIICPS_0_DEVICE_ID, 100000);

    // 初始化显示通路 VDMA (axi_vdma_1) 与 DisplayCtrl
    vdmaConfig = XAxiVdma_LookupConfig(VGA_VDMA_ID);
    if (!vdmaConfig) {
        xil_printf("No video DMA found for ID %d\r\n", VGA_VDMA_ID);
        return XST_FAILURE;
    }
    Status = XAxiVdma_CfgInitialize(&vdma, vdmaConfig,
                                    vdmaConfig->BaseAddress);
    if (Status != XST_SUCCESS) {
        xil_printf("VDMA initialization failed %d\r\n", Status);
        return XST_FAILURE;
    }

    Status = DisplayInitialize(&dispCtrl, &vdma, DISP_VTC_ID,
                               DYNCLK_BASEADDR, pFrames, DEMO_STRIDE);
    if (Status != XST_SUCCESS) {
        xil_printf("DisplayInitialize failed %d\r\n", Status);
        return XST_FAILURE;
    }
    Status = DisplayStart(&dispCtrl);
    if (Status != XST_SUCCESS) {
        xil_printf("DisplayStart failed %d\r\n", Status);
        return XST_FAILURE;
    }

    // 启动 PL 图像预处理 IP：Gamma 校正与 Bayer 去马赛克
    gamma_lut_init();
    demosaic_init();

    // 启动采集写通道 VDMA (axi_vdma_0) 并初始化 OV5640
    vdma_write_init(XPAR_AXIVDMA_0_DEVICE_ID, HORSIZE, VERSIZE,
                    DEMO_STRIDE, (unsigned int)pFrames[0]);
    sensor_init(&ps_i2c0);

    // 监测 CSI-2 接收包计数与 CRC 错误计数，控制板载 LED 闪烁指示
    sleep(1);
    frameCountLast = XCsi_GetCurrentPacketCount(&mipiCsi);
    xil_printf("CSI packet counter 1: %u\r\n", frameCountLast);
    sleep(1);
    frameCountCurr = XCsi_GetCurrentPacketCount(&mipiCsi);
    xil_printf("CSI packet counter 2: %u\r\n", frameCountCurr);
    crcErrorCount = XCsi_GetBitField(mipiCsi.Config.BaseAddr,
                                     XCSI_ISR_OFFSET,
                                     XCSI_ISR_CRCERR_MASK, 9);
    xil_printf("CSI CRC error count: %u\r\n", crcErrorCount);

    while (1) {
        if (frameCountCurr != frameCountLast && crcErrorCount == 0) {
            XGpio_DiscreteWrite(&Gpio_led, LED_CHANNEL, 0x0);
            usleep(200000);
            XGpio_DiscreteWrite(&Gpio_led, LED_CHANNEL, 0x3);
            usleep(200000);
        } else {
            frameCountLast = frameCountCurr;
            frameCountCurr = XCsi_GetCurrentPacketCount(&mipiCsi);
            crcErrorCount = XCsi_GetBitField(mipiCsi.Config.BaseAddr,
                                             XCSI_ISR_OFFSET,
                                             XCSI_ISR_CRCERR_MASK, 9);
            XGpio_DiscreteWrite(&Gpio_led, LED_CHANNEL, 0x0);
            usleep(200000);
            XGpio_DiscreteWrite(&Gpio_led, LED_CHANNEL, 0x1);
            usleep(200000);
        }
    }

    return 0;
}

int PsGpioSetup(void)
{
    XGpioPs_Config *gpioCfg;
    int Status;

    gpioCfg = XGpioPs_LookupConfig(XPAR_XGPIOPS_0_DEVICE_ID);
    Status = XGpioPs_CfgInitialize(&Gpio, gpioCfg, gpioCfg->BaseAddr);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    XGpioPs_SetDirectionPin(&Gpio, CAM_EMIO, 1);
    XGpioPs_SetOutputEnablePin(&Gpio, CAM_EMIO, 1);
    return XST_SUCCESS;
}

int PLGpioSetup(void)
{
    int Status;

    Status = XGpio_Initialize(&Gpio_led, LED_DEVICE_ID);
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    XGpio_SetDataDirection(&Gpio_led, LED_CHANNEL, 0x0);
    return XST_SUCCESS;
}
