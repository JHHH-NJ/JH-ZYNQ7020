//--------------------------------------------------------------------------
// 模块名称: asyn_rst_syn
// 功能说明: 异步复位同步释放模块（输出高电平有效同步复位）
//--------------------------------------------------------------------------
module asyn_rst_syn (
    input  clk,         // 目的时钟域时钟
    input  reset_n,     // 异步复位输入（低有效）
    output syn_reset    // 同步释放后的复位输出（高有效）
);

    reg reset_1;
    reg reset_2;

    assign syn_reset = reset_2;

    // 异步置位、两级寄存器同步释放
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin
            reset_1 <= 1'b1;
            reset_2 <= 1'b1;
        end else begin
            reset_1 <= 1'b0;
            reset_2 <= reset_1;
        end
    end

endmodule
