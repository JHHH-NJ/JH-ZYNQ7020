# MIPI CSI-2 管脚约束 (JH-ZYNQ7020 J2 FPC1.0-15P / Bank 13 & Bank 33)
set_property PACKAGE_PIN T4 [get_ports {mipi_phy_if_0_data_hs_p[1]}]
set_property PACKAGE_PIN W6 [get_ports {mipi_phy_if_0_data_hs_p[0]}]
set_property PACKAGE_PIN V7 [get_ports {mipi_phy_if_0_data_lp_p[1]}]
set_property PACKAGE_PIN R6 [get_ports {mipi_phy_if_0_data_lp_p[0]}]
set_property PACKAGE_PIN W7 [get_ports {mipi_phy_if_0_data_lp_n[1]}]
set_property PACKAGE_PIN T6 [get_ports {mipi_phy_if_0_data_lp_n[0]}]

set_property PACKAGE_PIN Y9 [get_ports mipi_phy_if_0_clk_hs_p]
set_property PACKAGE_PIN U5 [get_ports mipi_phy_if_0_clk_lp_n]
set_property PACKAGE_PIN U6 [get_ports mipi_phy_if_0_clk_lp_p]

set_property PACKAGE_PIN AB15 [get_ports {cam_gpio_tri_io[0]}]
set_property PACKAGE_PIN V5 [get_ports cam_i2c_scl_io]
set_property PACKAGE_PIN V4 [get_ports cam_i2c_sda_io]

# MIPI IO 电平与 Bank 13 内部参考电压约束
set_property IOSTANDARD LVDS_25 [get_ports {mipi_phy_if_0_data_hs_p[1]}]
set_property IOSTANDARD LVDS_25 [get_ports {mipi_phy_if_0_data_hs_p[0]}]
set_property IOSTANDARD HSUL_12 [get_ports {mipi_phy_if_0_data_lp_n[1]}]
set_property IOSTANDARD HSUL_12 [get_ports {mipi_phy_if_0_data_lp_n[0]}]
set_property IOSTANDARD HSUL_12 [get_ports {mipi_phy_if_0_data_lp_p[1]}]
set_property IOSTANDARD HSUL_12 [get_ports {mipi_phy_if_0_data_lp_p[0]}]

set_property IOSTANDARD LVDS_25 [get_ports mipi_phy_if_0_clk_hs_p]
set_property IOSTANDARD HSUL_12 [get_ports mipi_phy_if_0_clk_lp_n]
set_property IOSTANDARD HSUL_12 [get_ports mipi_phy_if_0_clk_lp_p]

set_property IOSTANDARD LVCMOS33 [get_ports {cam_gpio_tri_io[0]}]
set_property IOSTANDARD LVCMOS33 [get_ports cam_i2c_scl_io]
set_property IOSTANDARD LVCMOS33 [get_ports cam_i2c_sda_io]

set_property INTERNAL_VREF 0.6 [get_iobanks 13]
set_property PULLUP true [get_ports {cam_gpio_tri_io[0]}]
set_property PULLUP true [get_ports cam_i2c_scl_io]
set_property PULLUP true [get_ports cam_i2c_sda_io]

# PL 状态指示 LED (PL_LED1: V15, PL_LED2: V13)
set_property PACKAGE_PIN V15 [get_ports {GPIO_0_tri_o[1]}]
set_property PACKAGE_PIN V13 [get_ports {GPIO_0_tri_o[0]}]
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_0_tri_o[1]}]
set_property IOSTANDARD LVCMOS33 [get_ports {GPIO_0_tri_o[0]}]

# HDMI TMDS 输出与 DDC 接口 (Bank 33)
set_property PACKAGE_PIN AA16 [get_ports hdmi_ddc_scl_io]
set_property PACKAGE_PIN AB16 [get_ports hdmi_ddc_sda_io]
set_property PACKAGE_PIN W16 [get_ports TMDS_Clk_p_0]
set_property PACKAGE_PIN U17 [get_ports {TMDS_Data_p_0[1]}]
set_property PACKAGE_PIN U15 [get_ports {TMDS_Data_p_0[2]}]
set_property PACKAGE_PIN AA17 [get_ports {TMDS_Data_p_0[0]}]

set_property IOSTANDARD LVCMOS33 [get_ports hdmi_ddc_scl_io]
set_property IOSTANDARD LVCMOS33 [get_ports hdmi_ddc_sda_io]
