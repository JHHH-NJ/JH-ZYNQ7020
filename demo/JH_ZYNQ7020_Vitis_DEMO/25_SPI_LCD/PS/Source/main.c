#include "xparameters.h"
#include "xgpiops.h"
#include "xspips.h"
#include "xstatus.h"
#include "xil_printf.h"
#include "sleep.h"

#define WHITE           0xFFFF
#define BLACK           0x0000
#define RED             0xF800
#define GREEN           0x07E0
#define BLUE            0x001F

#define LCD_WIDTH       320
#define LCD_HEIGHT      172
#define USE_HORIZONTAL  2

#define EMIO_LCD_CD     54
#define EMIO_LCD_RES    55

#define GPIO_DEVICE_ID  XPAR_XGPIOPS_0_DEVICE_ID
#define SPI_DEVICE_ID   XPAR_XSPIPS_0_DEVICE_ID

static XGpioPs Gpio;
static XSpiPs SpiInstance;

// 初始化控制 LCD D/C 与复位引脚的 EMIO GPIO
int Lcd_Gpio_Init(void)
{
    XGpioPs_Config *cfg;
    int status;

    cfg = XGpioPs_LookupConfig(GPIO_DEVICE_ID);
    if (cfg == NULL) {
        return XST_FAILURE;
    }
    status = XGpioPs_CfgInitialize(&Gpio, cfg, cfg->BaseAddr);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    XGpioPs_SetDirectionPin(&Gpio, EMIO_LCD_CD, 1);
    XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LCD_CD, 1);
    XGpioPs_SetDirectionPin(&Gpio, EMIO_LCD_RES, 1);
    XGpioPs_SetOutputEnablePin(&Gpio, EMIO_LCD_RES, 1);

    XGpioPs_WritePin(&Gpio, EMIO_LCD_CD, 0);
    XGpioPs_WritePin(&Gpio, EMIO_LCD_RES, 0);
    return XST_SUCCESS;
}

// 初始化 PS 硬件 SPI0 为主模式、手动片选、64 分频（约 2.60 MHz）
int Lcd_Spi_Init(void)
{
    XSpiPs_Config *spi_cfg;
    int status;

    spi_cfg = XSpiPs_LookupConfig(SPI_DEVICE_ID);
    if (spi_cfg == NULL) {
        return XST_FAILURE;
    }
    status = XSpiPs_CfgInitialize(&SpiInstance, spi_cfg,
                                  spi_cfg->BaseAddress);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    status = XSpiPs_SetOptions(&SpiInstance,
                               XSPIPS_MASTER_OPTION |
                               XSPIPS_FORCE_SSELECT_OPTION);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    XSpiPs_SetClkPrescaler(&SpiInstance, XSPIPS_CLK_PRESCALE_64);
    XSpiPs_SetSlaveSelect(&SpiInstance, 0);
    return XST_SUCCESS;
}

// 向 LCD 写入 1 字节命令（D/C = 0）
void LCD_WR_REG(u8 cmd)
{
    XGpioPs_WritePin(&Gpio, EMIO_LCD_CD, 0);
    XSpiPs_PolledTransfer(&SpiInstance, &cmd, NULL, 1);
}

// 向 LCD 写入 1 字节数据/参数（D/C = 1）
void LCD_WR_DATA8(u8 dat)
{
    XGpioPs_WritePin(&Gpio, EMIO_LCD_CD, 1);
    XSpiPs_PolledTransfer(&SpiInstance, &dat, NULL, 1);
}

// 向 LCD 写入 16 位 RGB565 像素或坐标数据（高位先发）
void LCD_WR_DATA(u16 dat)
{
    u8 buf[2];

    XGpioPs_WritePin(&Gpio, EMIO_LCD_CD, 1);
    buf[0] = (u8)(dat >> 8);
    buf[1] = (u8)(dat & 0xFF);
    XSpiPs_PolledTransfer(&SpiInstance, buf, NULL, 2);
}

// ST7789 1.47 寸屏上电复位与寄存器初始化序列
void Lcd_Init(void)
{
    XGpioPs_WritePin(&Gpio, EMIO_LCD_RES, 0);
    usleep(10000);
    XGpioPs_WritePin(&Gpio, EMIO_LCD_RES, 1);
    usleep(20000);

    LCD_WR_REG(0x11);                   // 退出睡眠模式
    usleep(120000);

    LCD_WR_REG(0x36);                   // 设置显存扫描方向
    if (USE_HORIZONTAL == 0) {
        LCD_WR_DATA8(0x00);
    } else if (USE_HORIZONTAL == 1) {
        LCD_WR_DATA8(0xC0);
    } else if (USE_HORIZONTAL == 2) {
        LCD_WR_DATA8(0x70);
    } else {
        LCD_WR_DATA8(0xA0);
    }

    LCD_WR_REG(0x3A);                   // 接口像素格式：16-bit RGB565
    LCD_WR_DATA8(0x05);

    LCD_WR_REG(0xB2);                   // 帧率消隐周期设置
    LCD_WR_DATA8(0x0C);
    LCD_WR_DATA8(0x0C);
    LCD_WR_DATA8(0x00);
    LCD_WR_DATA8(0x33);
    LCD_WR_DATA8(0x33);

    LCD_WR_REG(0xB7);
    LCD_WR_DATA8(0x35);
    LCD_WR_REG(0xBB);
    LCD_WR_DATA8(0x35);
    LCD_WR_REG(0xC0);
    LCD_WR_DATA8(0x2C);
    LCD_WR_REG(0xC2);
    LCD_WR_DATA8(0x01);
    LCD_WR_REG(0xC3);
    LCD_WR_DATA8(0x13);
    LCD_WR_REG(0xC4);
    LCD_WR_DATA8(0x20);
    LCD_WR_REG(0xC6);
    LCD_WR_DATA8(0x0F);

    LCD_WR_REG(0xD0);
    LCD_WR_DATA8(0xA4);
    LCD_WR_DATA8(0xA1);
    LCD_WR_REG(0xD6);
    LCD_WR_DATA8(0xA1);

    LCD_WR_REG(0xE0);                   // 正极性 Gamma 校准
    LCD_WR_DATA8(0xF0);
    LCD_WR_DATA8(0x00);
    LCD_WR_DATA8(0x04);
    LCD_WR_DATA8(0x04);
    LCD_WR_DATA8(0x04);
    LCD_WR_DATA8(0x05);
    LCD_WR_DATA8(0x29);
    LCD_WR_DATA8(0x33);
    LCD_WR_DATA8(0x3E);
    LCD_WR_DATA8(0x38);
    LCD_WR_DATA8(0x12);
    LCD_WR_DATA8(0x12);
    LCD_WR_DATA8(0x28);
    LCD_WR_DATA8(0x30);

    LCD_WR_REG(0xE1);                   // 负极性 Gamma 校准
    LCD_WR_DATA8(0xF0);
    LCD_WR_DATA8(0x07);
    LCD_WR_DATA8(0x0A);
    LCD_WR_DATA8(0x0D);
    LCD_WR_DATA8(0x0B);
    LCD_WR_DATA8(0x07);
    LCD_WR_DATA8(0x28);
    LCD_WR_DATA8(0x33);
    LCD_WR_DATA8(0x3E);
    LCD_WR_DATA8(0x36);
    LCD_WR_DATA8(0x14);
    LCD_WR_DATA8(0x14);
    LCD_WR_DATA8(0x29);
    LCD_WR_DATA8(0x32);

    LCD_WR_REG(0x21);                   // 开启反显以匹配 IPS 面板极性
    LCD_WR_REG(0x11);
    usleep(50000);
    LCD_WR_REG(0x29);                   // 开启屏幕显示
}

// 设定 GRAM 写入矩形窗口（172 行对应 ST7789 内部 34 行偏移）
void Address_set(u16 x1, u16 y1, u16 x2, u16 y2)
{
    LCD_WR_REG(0x2A);
    LCD_WR_DATA(x1);
    LCD_WR_DATA(x2);
    LCD_WR_REG(0x2B);
    LCD_WR_DATA(y1 + 34);
    LCD_WR_DATA(y2 + 34);
    LCD_WR_REG(0x2C);
}

// 绘制白、红、绿、蓝四等分横彩条（320x172，每条高 43 像素）
void LCD_Test(void)
{
    u16 i, j;
    u16 color;

    Address_set(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    for (i = 0; i < LCD_HEIGHT; i++) {
        if (i < 43) {
            color = WHITE;
        } else if (i < 86) {
            color = RED;
        } else if (i < 129) {
            color = GREEN;
        } else {
            color = BLUE;
        }
        for (j = 0; j < LCD_WIDTH; j++) {
            LCD_WR_DATA(color);
        }
    }
}

int main(void)
{
    xil_printf("=== PS SPI0 1.47-inch LCD Test ===\r\n");

    if (Lcd_Gpio_Init() != XST_SUCCESS) {
        xil_printf("ERR: Lcd_Gpio_Init failed!\r\n");
        return XST_FAILURE;
    }
    if (Lcd_Spi_Init() != XST_SUCCESS) {
        xil_printf("ERR: Lcd_Spi_Init failed!\r\n");
        return XST_FAILURE;
    }

    xil_printf("Initializing ST7789 LCD (320x172)...\r\n");
    Lcd_Init();
    LCD_Test();
    xil_printf("LCD color bar test completed (WHITE/RED/GREEN/BLUE).\r\n");

    while (1) {
        sleep(1);
    }
    return XST_SUCCESS;
}
