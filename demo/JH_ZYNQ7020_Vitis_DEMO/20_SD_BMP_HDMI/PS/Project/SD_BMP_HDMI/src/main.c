#include "xil_types.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxivdma.h"
#include "ff.h"
#include "sleep.h"

#define H_STRIDE        1920U
#define H_ACTIVE        1920U
#define V_ACTIVE        1080U

#define VDMA_BASEADDR   XPAR_AXI_VDMA_0_BASEADDR
#define VIDEO_BASEADDR0 0x01000000U     // 帧存 0 基地址（存放 A.bmp）
#define VIDEO_BASEADDR1 0x02000000U     // 帧存 1 基地址（存放 B.bmp）

static FATFS fatfs;

// 从小端 4 字节缓冲解析 32 位无符号整数，避免非对齐访问风险
static u32 read_le32(const u8 *buf)
{
    return (u32)buf[0] | ((u32)buf[1] << 8) |
           ((u32)buf[2] << 16) | ((u32)buf[3] << 24);
}

// 从 SD 卡读取指定 24 位 BMP 图片并写入 DDR3 显存缓冲区
static int load_sd_bmp(u8 *frame, const char *filename)
{
    FIL     fil;
    FRESULT rc;
    u8      bmp_head[54];
    u32     bmp_width;
    u32     bmp_height;
    UINT    br;
    int     row;

    rc = f_open(&fil, filename, FA_READ);
    if (rc != FR_OK) {
        xil_printf("ERR: f_open %s failed (%d)\r\n", filename, rc);
        return -1;
    }

    rc = f_read(&fil, bmp_head, 54, &br);
    if (rc != FR_OK || br != 54) {
        xil_printf("ERR: f_read header %s failed (%d)\r\n", filename, rc);
        f_close(&fil);
        return -1;
    }

    bmp_width  = read_le32(bmp_head + 0x12);
    bmp_height = read_le32(bmp_head + 0x16);
    xil_printf("Loaded %s: %lux%lu (24bpp)\r\n", filename,
               (unsigned long)bmp_width, (unsigned long)bmp_height);

    // BMP 位图扫描顺序自下而上，按行倒序写入 DDR3 保证画面正立显示
    for (row = (int)bmp_height - 1; row >= 0; row--) {
        f_read(&fil, frame + (u32)row * bmp_width * 3U,
               bmp_width * 3U, &br);
    }

    f_close(&fil);
    Xil_DCacheFlush();                  // 刷新 DCache，保证 VDMA 读到最新像素
    return 0;
}

// 初始化 AXI VDMA 读通道为循环模式并指定初始帧存地址
static void vdma_init(u32 addr)
{
    Xil_Out32(VDMA_BASEADDR + 0x000U, 0x03U);           // 使能循环读模式
    Xil_Out32(VDMA_BASEADDR + 0x05CU, addr);            // 帧存 0 起始地址
    Xil_Out32(VDMA_BASEADDR + 0x060U, addr);            // 帧存 1 起始地址
    Xil_Out32(VDMA_BASEADDR + 0x064U, addr);            // 帧存 2 起始地址
    Xil_Out32(VDMA_BASEADDR + 0x058U, H_STRIDE * 3U);   // 行跨度（字节）
    Xil_Out32(VDMA_BASEADDR + 0x054U, H_ACTIVE * 3U);   // 有效行宽（字节）
    Xil_Out32(VDMA_BASEADDR + 0x050U, V_ACTIVE);        // 有效行数
}

// 动态更新 VDMA 读通道指向的显示帧缓冲区
static void vdma_set_frame(u32 addr)
{
    Xil_Out32(VDMA_BASEADDR + 0x05CU, addr);
    Xil_Out32(VDMA_BASEADDR + 0x060U, addr);
    Xil_Out32(VDMA_BASEADDR + 0x064U, addr);
    Xil_Out32(VDMA_BASEADDR + 0x058U, H_STRIDE * 3U);
    Xil_Out32(VDMA_BASEADDR + 0x054U, H_ACTIVE * 3U);
    Xil_Out32(VDMA_BASEADDR + 0x050U, V_ACTIVE);
}

int main(void)
{
    FRESULT rc;

    xil_printf("=== SD Card BMP HDMI Display Test ===\r\n");

    rc = f_mount(&fatfs, "0:/", 1);
    if (rc != FR_OK) {
        xil_printf("ERR: SD card f_mount failed (%d)\r\n", rc);
        return -1;
    }
    xil_printf("SD card mounted successfully.\r\n");

    if (load_sd_bmp((u8 *)VIDEO_BASEADDR0, "A.bmp") != 0 ||
        load_sd_bmp((u8 *)VIDEO_BASEADDR1, "B.bmp") != 0) {
        xil_printf("ERR: Failed to load A.bmp or B.bmp!\r\n");
        return -1;
    }

    vdma_init(VIDEO_BASEADDR0);
    xil_printf("VDMA started (1080p30), switching A.bmp <-> B.bmp...\r\n");

    while (1) {
        vdma_set_frame(VIDEO_BASEADDR0);
        sleep(1);
        vdma_set_frame(VIDEO_BASEADDR1);
        sleep(1);
    }

    return 0;
}
