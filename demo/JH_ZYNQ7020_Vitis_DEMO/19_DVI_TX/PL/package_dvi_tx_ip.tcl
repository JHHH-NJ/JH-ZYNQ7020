set script_dir [file dirname [file normalize [info script]]]

# 1. 创建 Manage IP 管理工程（仅作为管理容器，完成后关闭）
create_project -ip managed_ip_project "$script_dir/Project/managed_ip_project" -part xc7z020clg484-2 -force
set_property simulator_language Mixed [current_project]
set_property ip_repo_paths [list "$script_dir/DVI_TX_IP/Interface" "$script_dir/DVI_TX_IP/IP"] [current_fileset]
update_ip_catalog
close_project

# 2. 创建临时编辑 IP 工程（对应 Package a specified directory）
set edit_dir "$script_dir/Project/managed_ip_project/edit_ip_project"
create_project edit_ip_project $edit_dir -part xc7z020clg484-2 -force
add_files -norecurse [glob "$script_dir/DVI_TX_IP/IP/src/*.v"]
set_property top dvi_transmitter_top [current_fileset]
update_compile_order -fileset sources_1

set_property ip_repo_paths [list "$script_dir/DVI_TX_IP/Interface"] [current_fileset]
update_ip_catalog

ipx::package_project -root_dir "$script_dir/DVI_TX_IP/IP" -vendor JH -library user -taxonomy /UserIP -force
set core [ipx::current_core]
set_property vendor JH $core
set_property library user $core
set_property name DVI_Transmitter $core
set_property version 1.0 $core
set_property display_name DVI_Transmitter $core
set_property description "RGB888 to DVI" $core
set_property supported_families {artix7 Production zynq Production} $core

ipx::merge_project_changes files $core
ipx::merge_project_changes ports $core

# 移除工具误识别或自动推断的接口，统一重建规范接口列表
foreach bif {tmds_clk_n tmds_clk_p user_TMDS TMDS Video_In} {
    if {[llength [ipx::get_bus_interfaces $bif -of_objects $core]] > 0} {
        ipx::remove_bus_interface $bif $core
    }
}

# 设置 reset_n 极性为 ACTIVE_LOW
set rst_if [ipx::get_bus_interfaces reset_n -of_objects $core]
if {[llength $rst_if] > 0} {
    set pol [ipx::add_bus_parameter POLARITY $rst_if]
    set_property value ACTIVE_LOW $pol
}

# 确保或添加 pclk 时钟接口
if {[llength [ipx::get_bus_interfaces pclk -of_objects $core]] == 0} {
    set pclk_if [ipx::add_bus_interface pclk $core]
    set_property abstraction_type_vlnv xilinx.com:signal:clock_rtl:1.0 $pclk_if
    set_property bus_type_vlnv xilinx.com:signal:clock:1.0 $pclk_if
    set_property interface_mode slave $pclk_if
    set pmap [ipx::add_port_map CLK $pclk_if]
    set_property physical_name pclk $pmap
}

# 确保或添加 clock_x5 时钟接口（物理端口 pclk_x5）
foreach old_clk {pclk_x5 clock_x5} {
    if {[llength [ipx::get_bus_interfaces $old_clk -of_objects $core]] > 0} {
        ipx::remove_bus_interface $old_clk $core
    }
}
set x5_if [ipx::add_bus_interface clock_x5 $core]
set_property abstraction_type_vlnv xilinx.com:signal:clock_rtl:1.0 $x5_if
set_property bus_type_vlnv xilinx.com:signal:clock:1.0 $x5_if
set_property interface_mode slave $x5_if
set pmap_x5 [ipx::add_port_map CLK $x5_if]
set_property physical_name pclk_x5 $pmap_x5

# 添加 Video_In 接口 (vid_io_rtl, slave)
set vid_if [ipx::add_bus_interface Video_In $core]
set_property abstraction_type_vlnv xilinx.com:interface:vid_io_rtl:1.0 $vid_if
set_property bus_type_vlnv xilinx.com:interface:vid_io:1.0 $vid_if
set_property interface_mode slave $vid_if
set_property description "RGB888 Video" $vid_if
foreach {lport pport} {DATA video_din ACTIVE_VIDEO video_de HSYNC video_hsync VSYNC video_vsync} {
    set pm [ipx::add_port_map $lport $vid_if]
    set_property physical_name $pport $pm
}

# 添加自定义 TMDS 接口 (JH:user:TMDS_rtl:1.0, master)
set tmds_if [ipx::add_bus_interface TMDS $core]
set_property abstraction_type_vlnv JH:user:TMDS_rtl:1.0 $tmds_if
set_property bus_type_vlnv JH:user:TMDS:1.0 $tmds_if
set_property interface_mode master $tmds_if
foreach {lport pport} {tmds_clk_p tmds_clk_p tmds_clk_n tmds_clk_n tmds_data_p tmds_data_p tmds_data_n tmds_data_n} {
    set pm [ipx::add_port_map $lport $tmds_if]
    set_property physical_name $pport $pm
}

ipx::create_xgui_files $core
ipx::update_checksums $core
ipx::check_integrity $core
ipx::save_core $core
close_project

# 3. 验证 Manage IP Catalog 可正常索引新封装的 DVI_Transmitter 与 TMDS
open_project "$script_dir/Project/managed_ip_project/managed_ip_project.xpr"
update_ip_catalog -rebuild
puts "FOUND_IP=[get_ipdefs *DVI_Transmitter*]"
puts "FOUND_IF=[get_ipdefs -filter {NAME == TMDS}]"
close_project

puts "IP_PACKAGE_DONE=1"
