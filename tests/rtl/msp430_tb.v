// openMSP430 (0.3:E20.T103): runs +pmem=FILE (2048 words at 0xF000, the
// reset vector last) with 1 KB of data at 0x200. After each instruction it
// prints "I address SP SR R4..R15"; when an instruction jumps to itself, the
// data words ("M address value"), and stops.
`timescale 1ns/1ns
`include "openMSP430_defines.v"
module tb;
  reg clk = 0, reset_n = 0;
  always #5 clk = ~clk;
  wire mclk, puc_rst, pmem_cen, dmem_cen, per_en;
  wire [`PMEM_MSB:0] pmem_addr; wire [`DMEM_MSB:0] dmem_addr;
  wire [15:0] pmem_din, dmem_din; wire [1:0] pmem_wen, dmem_wen;
  reg [15:0] pmem [0:2047]; reg [15:0] dmem [0:511];
  reg [15:0] pmem_dout = 0, dmem_dout = 0;
  always @(posedge clk) begin
    if (!pmem_cen) begin
      if (!pmem_wen[0]) pmem[pmem_addr][7:0] <= pmem_din[7:0];
      if (!pmem_wen[1]) pmem[pmem_addr][15:8] <= pmem_din[15:8];
      pmem_dout <= pmem[pmem_addr];
    end
    if (!dmem_cen) begin
      if (!dmem_wen[0]) dmem[dmem_addr][7:0] <= dmem_din[7:0];
      if (!dmem_wen[1]) dmem[dmem_addr][15:8] <= dmem_din[15:8];
      dmem_dout <= dmem[dmem_addr];
    end
  end
  openMSP430 dut (.mclk(mclk), .puc_rst(puc_rst),
    .pmem_addr(pmem_addr), .pmem_cen(pmem_cen), .pmem_din(pmem_din), .pmem_wen(pmem_wen), .pmem_dout(pmem_dout),
    .dmem_addr(dmem_addr), .dmem_cen(dmem_cen), .dmem_din(dmem_din), .dmem_wen(dmem_wen), .dmem_dout(dmem_dout),
    .dco_clk(clk), .lfxt_clk(1'b0), .reset_n(reset_n), .cpu_en(1'b1), .dbg_en(1'b0),
    .dbg_i2c_addr(7'h0), .dbg_i2c_broadcast(7'h0), .dbg_i2c_scl(1'b1), .dbg_i2c_sda_in(1'b1),
    .dbg_uart_rxd(1'b1), .irq(14'h0), .nmi(1'b0), .per_dout(16'h0), .dma_addr(15'h0),
    .dma_din(16'h0), .dma_en(1'b0), .dma_priority(1'b0), .dma_we(2'b0), .dma_wkup(1'b0),
    .scan_enable(1'b0), .scan_mode(1'b0), .wkup(1'b0));
  `define RF dut.execution_unit_0.register_file_0
  // Sampled at the decode, the registers half a clock later.
  reg pend = 0, have = 0; reg [15:0] pc_q, pc_prev;
  reg [8*1024:1] image;
  integer cycles = 0, i;
  always @(posedge mclk) if (dut.frontend_0.decode && !puc_rst) begin pend <= 1; pc_q <= dut.frontend_0.pc; end
  always @(negedge mclk) if (pend) begin
    pend <= 0;
    if (have) begin
      $display("I %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h %04h",
        pc_prev, `RF.r1, `RF.r2, `RF.r4, `RF.r5, `RF.r6, `RF.r7, `RF.r8, `RF.r9,
        `RF.r10, `RF.r11, `RF.r12, `RF.r13, `RF.r14, `RF.r15);
      if (pc_prev == pc_q) begin
        for (i = 0; i < 512; i = i + 1) $display("M %04h %04h", 16'h200 + 2*i, dmem[i]);
        $finish;
      end
    end
    have = 1; pc_prev = pc_q;
  end
  always @(posedge clk) begin
    cycles <= cycles + 1;
    if (cycles > 100000) begin $display("TIMEOUT"); $finish; end
  end
  initial begin
    for (i = 0; i < 512; i = i + 1) dmem[i] = 0;
    if (!$value$plusargs("pmem=%s", image)) begin $display("no +pmem"); $finish; end
    $readmemh(image, pmem);
    #100 reset_n = 1;
  end
endmodule
