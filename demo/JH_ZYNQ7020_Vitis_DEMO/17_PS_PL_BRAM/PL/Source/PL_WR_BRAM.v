module PL_WR_BRAM(
    input                clk,          /* 时钟信号 */
    input                rst_n,        /* 低电平复位信号 */
    input                start_rd,     /* 触发读取上升沿信号 */
    input        [31:0]  start_addr,   /* 读取起始地址 */
    input        [31:0]  rd_len,       /* 读取字节长度 */
    /* BRAM 接口信号 */
    output               ram_clk,      /* RAM 工作时钟 */
    input        [31:0]  ram_rd_data,  /* RAM 读出数据 */
    output  reg          ram_en,       /* RAM 端口使能 */
    output  reg  [31:0]  ram_addr,     /* RAM 字节地址 */
    output  reg  [3:0]   ram_we,       /* RAM 写使能控制 */
    output  reg  [31:0]  ram_wr_data,  /* RAM 写入数据 */
    output               ram_rst       /* RAM 复位信号，高有效 */
);

reg  [1:0] flow_cnt;
reg        start_rd_d0;
reg        start_rd_d1;
wire       pos_start_rd;

assign ram_rst = 1'b0;
assign ram_clk = clk;
assign pos_start_rd = ~start_rd_d1 & start_rd_d0;

/* 延时两拍捕获 start_rd 上升沿 */
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        start_rd_d0 <= 1'b0;
        start_rd_d1 <= 1'b0;
    end else begin
        start_rd_d0 <= start_rd;
        start_rd_d1 <= start_rd_d0;
    end
end

/* 依据 start_rd 脉冲顺序读取指定长度的 BRAM 字单元 */
always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        flow_cnt    <= 2'd0;
        ram_en      <= 1'b0;
        ram_addr    <= 32'd0;
        ram_we      <= 4'd0;
        ram_wr_data <= 32'd0;
    end else begin
        case (flow_cnt)
            2'd0: begin
                if (pos_start_rd) begin
                    ram_en   <= 1'b1;
                    ram_addr <= start_addr;
                    flow_cnt <= flow_cnt + 2'd1;
                end
            end
            2'd1: begin
                if (ram_addr - start_addr == rd_len - 32'd4) begin
                    ram_en   <= 1'b0;
                    flow_cnt <= flow_cnt + 2'd1;
                end else begin
                    ram_addr <= ram_addr + 32'd4;
                end
            end
            2'd2: begin
                ram_addr <= 32'd0;
                flow_cnt <= 2'd0;
            end
            default: begin
                ram_en   <= 1'b0;
                ram_addr <= 32'd0;
                flow_cnt <= 2'd0;
            end
        endcase
    end
end

endmodule
