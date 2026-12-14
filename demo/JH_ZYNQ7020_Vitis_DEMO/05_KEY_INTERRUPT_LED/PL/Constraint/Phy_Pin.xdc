# 外设管脚
# LED管脚约束
set_property PACKAGE_PIN V15 [get_ports {GPIO_KEY_LED_tri_io[0]}]
set_property PACKAGE_PIN V13 [get_ports {GPIO_KEY_LED_tri_io[1]}]

# 按键管脚约束
set_property PACKAGE_PIN V14 [get_ports {GPIO_KEY_LED_tri_io[2]}]
set_property PACKAGE_PIN W18 [get_ports {GPIO_KEY_LED_tri_io[3]}]

# 电平标准
# LED电平约束
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_KEY_LED_tri_io[0]}]
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_KEY_LED_tri_io[1]}]


# 按键电平约束
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_KEY_LED_tri_io[2]}]
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_KEY_LED_tri_io[3]}]