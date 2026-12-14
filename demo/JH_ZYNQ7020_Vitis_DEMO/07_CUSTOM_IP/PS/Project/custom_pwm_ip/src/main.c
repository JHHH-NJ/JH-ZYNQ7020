#include "stdio.h"
#include "xparameters.h"
#include "xil_printf.h"
#include "breath_led_ip.h"
#include "xil_io.h"
#include "sleep.h"

// 自定义呼吸灯 IP 的基地址及寄存器偏移（定义于 xparameters.h 与 breath_led_ip.h）
#define  LED_IP_BASEADDR   XPAR_BREATH_LED_IP_0_S0_AXI_BASEADDR  // LED IP 基地址
#define  LED_IP_REG0       BREATH_LED_IP_S0_AXI_SLV_REG0_OFFSET  // LED IP 寄存器地址 0
#define  LED_IP_REG1       BREATH_LED_IP_S0_AXI_SLV_REG1_OFFSET  // LED IP 寄存器地址 1

// main 函数
int main()
{
    int freq_flag = 0;      // 定义频率状态，用于循环改变呼吸灯的呼吸频率
    int led_state;          // 定义 LED 灯的状态

    xil_printf("LED User IP Test!\r\n");
    while (1) {
        // 根据 freq_flag 的标志位，切换呼吸灯的频率
        if (freq_flag == 0) {
            BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG1, 0x80000001);
            freq_flag = 1;
        }
        else {
            BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG1, 0x80000004);
            freq_flag = 0;
        }

        // 获取 LED 当前开关状态   1：打开  0：关闭
        led_state = BREATH_LED_IP_mReadReg(LED_IP_BASEADDR, LED_IP_REG0);
        // 如果开关关闭，打开呼吸灯
        if (led_state == 0) {
            BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG0, 1);
            xil_printf("Breath LED ON\r\n");
        }
        sleep(8);

        // 获取 LED 当前开关状态   1：打开  0：关闭
        led_state = BREATH_LED_IP_mReadReg(LED_IP_BASEADDR, LED_IP_REG0);
        // 如果开关打开，关闭呼吸灯
        if (led_state == 1) {
            BREATH_LED_IP_mWriteReg(LED_IP_BASEADDR, LED_IP_REG0, 0);
            xil_printf("Breath LED OFF\r\n");
        }
        sleep(1);
    }
}
