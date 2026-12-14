//--------------------------------------------------------------------------
// 模块名称: dvi_transmitter_top
// 功能说明: DVI 发送端顶层模块（RGB888 编码并转为 TMDS 差分输出）
//--------------------------------------------------------------------------
module dvi_transmitter_top (
    input        pclk,              // 像素时钟（1x）
    input        pclk_x5,           // 串行发送时钟（5x）
    input        reset_n,           // 异步复位（低有效）

    input [23:0] video_din,         // RGB888 并行像素输入
    input        video_hsync,       // 行同步信号
    input        video_vsync,       // 场同步信号
    input        video_de,          // 像素有效使能

    output       tmds_clk_p,        // TMDS 时钟差分正端
    output       tmds_clk_n,        // TMDS 时钟差分负端
    output [2:0] tmds_data_p,       // TMDS 数据差分正端
    output [2:0] tmds_data_n,       // TMDS 数据差分负端
    output       tmds_oen           // TMDS 输出使能
);

    wire        reset;
    wire [9:0]  red_10bit;
    wire [9:0]  green_10bit;
    wire [9:0]  blue_10bit;
    wire [9:0]  clk_10bit;
    wire [2:0]  tmds_data_serial;
    wire        tmds_clk_serial;

    assign tmds_oen  = 1'b1;
    assign clk_10bit = 10'b1111100000;

    // 异步复位、同步释放
    asyn_rst_syn reset_syn (
        .reset_n    (reset_n),
        .clk        (pclk),
        .syn_reset  (reset)
    );

    // 对蓝、绿、红三个颜色通道分别进行 TMDS 8b/10b 编码
    dvi_encoder encoder_b (
        .clkin      (pclk),
        .rstin      (reset),
        .din        (video_din[7:0]),
        .c0         (video_hsync),
        .c1         (video_vsync),
        .de         (video_de),
        .dout       (blue_10bit)
    );

    dvi_encoder encoder_g (
        .clkin      (pclk),
        .rstin      (reset),
        .din        (video_din[15:8]),
        .c0         (1'b0),
        .c1         (1'b0),
        .de         (video_de),
        .dout       (green_10bit)
    );

    dvi_encoder encoder_r (
        .clkin      (pclk),
        .rstin      (reset),
        .din        (video_din[23:16]),
        .c0         (1'b0),
        .c1         (1'b0),
        .de         (video_de),
        .dout       (red_10bit)
    );

    // 对三路视频数据通道与时钟通道进行 10:1 并串转换
    serializer_10_to_1 serializer_b (
        .reset           (reset),
        .paralell_clk    (pclk),
        .serial_clk_5x   (pclk_x5),
        .paralell_data   (blue_10bit),
        .serial_data_out (tmds_data_serial[0])
    );

    serializer_10_to_1 serializer_g (
        .reset           (reset),
        .paralell_clk    (pclk),
        .serial_clk_5x   (pclk_x5),
        .paralell_data   (green_10bit),
        .serial_data_out (tmds_data_serial[1])
    );

    serializer_10_to_1 serializer_r (
        .reset           (reset),
        .paralell_clk    (pclk),
        .serial_clk_5x   (pclk_x5),
        .paralell_data   (red_10bit),
        .serial_data_out (tmds_data_serial[2])
    );

    serializer_10_to_1 serializer_clk (
        .reset           (reset),
        .paralell_clk    (pclk),
        .serial_clk_5x   (pclk_x5),
        .paralell_data   (clk_10bit),
        .serial_data_out (tmds_clk_serial)
    );

    // 转换单端串行信号为 TMDS_33 差分信号输出
    OBUFDS #(.IOSTANDARD("TMDS_33")) TMDS0 (
        .I  (tmds_data_serial[0]),
        .O  (tmds_data_p[0]),
        .OB (tmds_data_n[0])
    );

    OBUFDS #(.IOSTANDARD("TMDS_33")) TMDS1 (
        .I  (tmds_data_serial[1]),
        .O  (tmds_data_p[1]),
        .OB (tmds_data_n[1])
    );

    OBUFDS #(.IOSTANDARD("TMDS_33")) TMDS2 (
        .I  (tmds_data_serial[2]),
        .O  (tmds_data_p[2]),
        .OB (tmds_data_n[2])
    );

    OBUFDS #(.IOSTANDARD("TMDS_33")) TMDS3 (
        .I  (tmds_clk_serial),
        .O  (tmds_clk_p),
        .OB (tmds_clk_n)
    );

endmodule
