# 1.47 寸 SPI LCD 引脚约束 (JH-ZYNQ7020 BANK 33, LVCMOS33)
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_0_0_tri_io[0]}]
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_0_0_tri_io[1]}]
set_property IOSTANDARD LVCMOS33 [get_ports LCD_SDA]
set_property IOSTANDARD LVCMOS33 [get_ports LCD_SCL]
set_property IOSTANDARD LVCMOS33 [get_ports LCD_CS]

set_property PACKAGE_PIN W13  [get_ports {GPIO_0_0_tri_io[0]}]
set_property PACKAGE_PIN AA18 [get_ports {GPIO_0_0_tri_io[1]}]
set_property PACKAGE_PIN U19  [get_ports LCD_SDA]
set_property PACKAGE_PIN V18  [get_ports LCD_SCL]
set_property PACKAGE_PIN AA13 [get_ports LCD_CS]
