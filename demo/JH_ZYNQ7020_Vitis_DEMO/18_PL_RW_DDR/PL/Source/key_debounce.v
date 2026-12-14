module key_debounce(
    input       sys_clk,
    input       sys_rst_n,
    input       key,         /* 外部按键输入信号 */
    output reg  key_filter   /* 消抖后的稳定按键电平 */
);

parameter CNT_MAX = 20'd100_0000; /* 50 MHz 下对应 20 ms 消抖计数值 */

reg [19:0] cnt;
reg        key_d0;
reg        key_d1;

/* 同步打拍两级消除亚稳态并用于边沿跳变检测 */
always @(posedge sys_clk or negedge sys_rst_n) begin
    if (!sys_rst_n) begin
        key_d0 <= 1'b1;
        key_d1 <= 1'b1;
    end else begin
        key_d0 <= key;
        key_d1 <= key_d0;
    end
end

/* 检测到电平变化即重载计数器，稳定后向下递减至 0 */
always @(posedge sys_clk or negedge sys_rst_n) begin
    if (!sys_rst_n) begin
        cnt <= 20'd0;
    end else if (key_d1 != key_d0) begin
        cnt <= CNT_MAX;
    end else if (cnt > 20'd0) begin
        cnt <= cnt - 1'b1;
    end else begin
        cnt <= 20'd0;
    end
end

/* 连续稳定保持 20 ms 后更新输出电平 */
always @(posedge sys_clk or negedge sys_rst_n) begin
    if (!sys_rst_n) begin
        key_filter <= 1'b1;
    end else if (cnt == 20'd1) begin
        key_filter <= key_d1;
    end else begin
        key_filter <= key_filter;
    end
end

endmodule
