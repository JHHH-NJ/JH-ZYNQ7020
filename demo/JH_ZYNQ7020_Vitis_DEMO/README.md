# JH-ZYNQ7020 Vitis Demo

- `01_Hello_World`：ARM 裸机串口输出 Hello World
- `02_MIO_LED`：GPIO MIO 控制板载 LED
- `03_EMIO_LED`：GPIO EMIO 控制 PL 端 LED
- `04_KEY_LED`：GPIO 按键控制 LED
- `05_KEY_INTERRUPT_LED`：GPIO 按键中断实验
- `06_AXI_GPIO_LED`：AXI GPIO 按键控制 LED
- `07_CUSTOM_IP`：自定义 PWM IP 呼吸灯
- `08_UART_INTR_LOOP`：UART 串口中断与 EMIO 环回
- `09_TIMER_INTR_LED`：私有定时器中断控制 LED
- `10_PS_XADC`：PS 读取 XADC 温度与电压监测
- `11_QSPI_Flash_RW`：QSPI Flash 读写测试
- `12_IIC_RW_EEPROM`：I2C 控制器读写 EEPROM
- `13_SD_CARD_RW`：SD 卡 FATFS 读写 TXT 文件
- `14_eMMC_RW`：eMMC FATFS 读写测试
- `15_DUAL_CORE_AWP`：双核 AMP 协同运行
- `16_FreeRTOS`：FreeRTOS 多任务 Hello World
- `17_PS_PL_BRAM`：基于 BRAM 的 PS 与 PL 数据交互
- `18_PL_RW_DDR`：PL 通过 AXI HP 读写 PS 端 DDR3
- `19_DVI_TX`：DVI_Transmitter IP 封装与接口定义
- `20_SD_BMP_HDMI`：SD 卡读取 BMP 图片并 HDMI 显示
- `21_LWIP_ECHO_SERVER`：基于 lwIP 的以太网 Echo Server
- `22_LWIP_TCP_SERVER_PERF`：基于 lwIP 的 TCP 服务器吞吐率测试
- `23_LWIP_TFTP_SERVER`：基于 lwIP 的 TFTP Server 文件传输
- `24_QSPI_UPDATA_TCP`：基于 TCP 网络远程更新 QSPI Flash
- `25_SPI_LCD`：PS 硬件 SPI 驱动 LCD 显示
- `26_USB_SLAVE`：PS USB OTG Slave 大容量存储测试
- `27_MIPI_HDMI`：AN5641 摄像头 MIPI CSI-2 采集与 1080p HDMI 显示
- `28_CAN_TEST`：PS 双路 CAN 经 EMIO 至 PL 收发器外部回环测试

## 目录说明

- `PL/`：`Source/`（RTL 源码）、`Constraint/`（引脚与时序约束）、`*.tcl`（Block Design / IP 封装脚本）、`Project/`（精简 Vivado 工程，不含编译缓存）、`Bit/`（`.bit` / `.bin` / `.ltx`）及自定义 IP 仓库。
- `PS/`：`Source/`（C/H 应用源码）、`Project/<app>/src/`（含各工程独立 `lscript.ld` 等源码）、`design_1_wrapper.xsa`（硬件平台）、`Bin/`（`BOOT.bin`、`fsbl.elf` 等启动镜像）及配套 `drivers/`、`image/`、`sw_repo/`。

> 注：已剔除 `.cache/`、`.runs/`、`.gen/`、`.metadata/`、`Debug/` 等编译中间缓存。可在 Vivado 中打开 `.xpr` 重新综合生成，或在 Vitis 中基于 `PS/design_1_wrapper.xsa` 创建平台并导入 `PS/Source/` 编译运行。

目标板：JH-ZYNQ7020-F V1.0，器件 `XC7Z020-2CLG484I`（Vivado `PART`：`xc7z020clg484-2`），Vivado / Vitis 2023.1。
