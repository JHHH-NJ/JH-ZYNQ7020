`ifndef TMDS_v1_0
`define TMDS_v1_0

interface TMDS_v1_0();
  logic tmds_clk_p = 0;
  logic tmds_clk_n = 0;
  logic [2:0] tmds_data_p = 0;
  logic [2:0] tmds_data_n = 0;

  modport MASTER (
    output tmds_clk_p, tmds_clk_n, tmds_data_p, tmds_data_n
    );

  modport SLAVE (
    input tmds_clk_p, tmds_clk_n, tmds_data_p, tmds_data_n
    );

  modport MONITOR (
    input tmds_clk_p, tmds_clk_n, tmds_data_p, tmds_data_n
    );

endinterface // TMDS_v1_0

`endif
