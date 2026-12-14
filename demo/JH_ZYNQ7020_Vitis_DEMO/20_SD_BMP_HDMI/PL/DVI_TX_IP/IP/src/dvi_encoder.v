//--------------------------------------------------------------------------
// 模块名称: dvi_encoder
// 功能说明: TMDS 8b/10b 通道编码器（参考 DVI 1.0 规范）
//--------------------------------------------------------------------------
`timescale 1ps / 1ps

module dvi_encoder (
    input            clkin,     // 像素时钟输入
    input            rstin,     // 异步复位输入（高有效）
    input      [7:0] din,       // 8位像素分量输入
    input            c0,        // 控制信号 c0（蓝通道为 HSYNC）
    input            c1,        // 控制信号 c1（蓝通道为 VSYNC）
    input            de,        // 视频有效使能（DE）
    output reg [9:0] dout       // 10位 TMDS 编码输出
);

    localparam CTRLTOKEN0 = 10'b1101010100;
    localparam CTRLTOKEN1 = 10'b0010101011;
    localparam CTRLTOKEN2 = 10'b0101010100;
    localparam CTRLTOKEN3 = 10'b1010101011;

    reg  [3:0] n1d;
    reg  [7:0] din_q;
    reg  [3:0] n1q_m;
    reg  [3:0] n0q_m;
    reg  [4:0] cnt;             // 直流平衡极性偏差计数器（最高位为符号位）
    reg        de_q, de_reg;
    reg        c0_q, c1_q;
    reg        c0_reg, c1_reg;
    reg  [8:0] q_m_reg;

    wire       decision1;
    wire [8:0] q_m;
    wire       decision2;
    wire       decision3;

    // 统计输入 8 位像素数据中 bit 1 的个数
    always @(posedge clkin) begin
        n1d   <= #1 din[0] + din[1] + din[2] + din[3] +
                    din[4] + din[5] + din[6] + din[7];
        din_q <= #1 din;
    end

    // 第 1 级：8 位转 9 位，降低相邻跳变次数
    assign decision1 = (n1d > 4'h4) |
                       ((n1d == 4'h4) & (din_q[0] == 1'b0));

    assign q_m[0] = din_q[0];
    assign q_m[1] = decision1 ? (q_m[0] ^~ din_q[1]) : (q_m[0] ^ din_q[1]);
    assign q_m[2] = decision1 ? (q_m[1] ^~ din_q[2]) : (q_m[1] ^ din_q[2]);
    assign q_m[3] = decision1 ? (q_m[2] ^~ din_q[3]) : (q_m[2] ^ din_q[3]);
    assign q_m[4] = decision1 ? (q_m[3] ^~ din_q[4]) : (q_m[3] ^ din_q[4]);
    assign q_m[5] = decision1 ? (q_m[4] ^~ din_q[5]) : (q_m[4] ^ din_q[5]);
    assign q_m[6] = decision1 ? (q_m[5] ^~ din_q[6]) : (q_m[5] ^ din_q[6]);
    assign q_m[7] = decision1 ? (q_m[6] ^~ din_q[7]) : (q_m[6] ^ din_q[7]);
    assign q_m[8] = decision1 ? 1'b0 : 1'b1;

    // 统计 q_m 低 8 位中 1 与 0 的数量
    always @(posedge clkin) begin
        n1q_m <= #1 q_m[0] + q_m[1] + q_m[2] + q_m[3] +
                    q_m[4] + q_m[5] + q_m[6] + q_m[7];
        n0q_m <= #1 4'h8 - (q_m[0] + q_m[1] + q_m[2] + q_m[3] +
                            q_m[4] + q_m[5] + q_m[6] + q_m[7]);
    end

    // 控制信号与中间数据流水线对齐
    always @(posedge clkin) begin
        de_q    <= #1 de;
        de_reg  <= #1 de_q;
        c0_q    <= #1 c0;
        c0_reg  <= #1 c0_q;
        c1_q    <= #1 c1;
        c1_reg  <= #1 c1_q;
        q_m_reg <= #1 q_m;
    end

    // 第 2 级：9 位转 10 位直流平衡判决
    assign decision2 = (cnt == 5'h0) | (n1q_m == n0q_m);
    assign decision3 = (~cnt[4] & (n1q_m > n0q_m)) |
                       (cnt[4]  & (n0q_m > n1q_m));

    always @(posedge clkin or posedge rstin) begin
        if (rstin) begin
            dout <= 10'h0;
            cnt  <= 5'h0;
        end else if (de_reg) begin
            if (decision2) begin
                dout[9]   <= #1 ~q_m_reg[8];
                dout[8]   <= #1 q_m_reg[8];
                dout[7:0] <= #1 q_m_reg[8] ? q_m_reg[7:0] : ~q_m_reg[7:0];
                cnt <= #1 (~q_m_reg[8]) ? (cnt + n0q_m - n1q_m) :
                                          (cnt + n1q_m - n0q_m);
            end else if (decision3) begin
                dout[9]   <= #1 1'b1;
                dout[8]   <= #1 q_m_reg[8];
                dout[7:0] <= #1 ~q_m_reg[7:0];
                cnt       <= #1 cnt + {q_m_reg[8], 1'b0} + (n0q_m - n1q_m);
            end else begin
                dout[9]   <= #1 1'b0;
                dout[8]   <= #1 q_m_reg[8];
                dout[7:0] <= #1 q_m_reg[7:0];
                cnt       <= #1 cnt - {~q_m_reg[8], 1'b0} + (n1q_m - n0q_m);
            end
        end else begin
            case ({c1_reg, c0_reg})
                2'b00:   dout <= #1 CTRLTOKEN0;
                2'b01:   dout <= #1 CTRLTOKEN1;
                2'b10:   dout <= #1 CTRLTOKEN2;
                default: dout <= #1 CTRLTOKEN3;
            endcase
            cnt <= #1 5'h0;
        end
    end

endmodule
