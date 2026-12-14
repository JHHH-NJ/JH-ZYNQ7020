# HDMI 输出差分引脚约束 (JH-ZYNQ7020 BANK 33)
set_property PACKAGE_PIN W16 [get_ports TMDS_0_tmds_clk_p]
set_property IOSTANDARD TMDS_33 [get_ports TMDS_0_tmds_clk_p]

set_property PACKAGE_PIN AA17 [get_ports {TMDS_0_tmds_data_p[0]}]
set_property IOSTANDARD TMDS_33 [get_ports {TMDS_0_tmds_data_p[0]}]

set_property PACKAGE_PIN U17 [get_ports {TMDS_0_tmds_data_p[1]}]
set_property IOSTANDARD TMDS_33 [get_ports {TMDS_0_tmds_data_p[1]}]

set_property PACKAGE_PIN U15 [get_ports {TMDS_0_tmds_data_p[2]}]
set_property IOSTANDARD TMDS_33 [get_ports {TMDS_0_tmds_data_p[2]}]
