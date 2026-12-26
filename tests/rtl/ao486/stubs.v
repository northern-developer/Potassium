// The three modules ao486's core needs under Verilator: two Altera RAMs and the
// state hook pipeline.v names cpu_export. ptasm's own (plan 0.3:E20.T104).
/* verilator lint_off DECLFILENAME */
module altdpram #(parameter width=1, parameter widthad=1, parameter width_byteena=1,
  parameter indata_aclr="", indata_reg="", intended_device_family="", lpm_type="", outdata_aclr="",
  outdata_reg="", ram_block_type="", rdaddress_aclr="", rdaddress_reg="", rdcontrol_aclr="", rdcontrol_reg="",
  read_during_write_mode_mixed_ports="", wraddress_aclr="", wraddress_reg="", wrcontrol_aclr="", wrcontrol_reg="")
 (input [width-1:0] data, input inclock, outclock, input [widthad-1:0] rdaddress, wraddress, input wren,
  input aclr, byteena, inclocken, outclocken, rdaddressstall, rden, sclr, wraddressstall,
  output [width-1:0] q);
  reg [width-1:0] mem [0:(1<<widthad)-1];
  always @(posedge inclock) if (wren) mem[wraddress] <= data;
  assign q = mem[rdaddress];
endmodule
module altsyncram #(parameter widthad_a=1, widthad_b=1, width_a=32, width_b=32, width_byteena_a=4,
  numwords_a=1, numwords_b=1, byte_size=8,
  parameter address_aclr_b="", address_reg_b="", clock_enable_input_a="", clock_enable_input_b="",
  clock_enable_output_b="", intended_device_family="", lpm_type="", operation_mode="", outdata_aclr_b="",
  outdata_reg_b="", power_up_uninitialized="", read_during_write_mode_mixed_ports="")
 (input clock0, clock1, clocken0, clocken1, clocken2, clocken3, aclr0, aclr1, addressstall_a, addressstall_b,
  input [widthad_a-1:0] address_a, input [widthad_b-1:0] address_b, input [width_byteena_a-1:0] byteena_a,
  input byteena_b, input [width_a-1:0] data_a, input [width_b-1:0] data_b, input wren_a, wren_b, rden_a, rden_b,
  output [width_a-1:0] q_a, output reg [width_b-1:0] q_b, output [2:0] eccstatus);
  reg [width_a-1:0] mem [0:(1<<widthad_a)-1];
  integer i;
  always @(posedge clock0) begin
    if (wren_a) for (i=0;i<width_byteena_a;i=i+1) if (byteena_a[i]) mem[address_a][i*8+:8] <= data_a[i*8+:8];
    q_b <= mem[address_b];
  end
endmodule
// The state after each instruction: wr_eip when the write stage finishes one,
// the registers and flags a cycle later (0.3:E20.T99).
module cpu_export (input clk, rst_n, new_export, input [31:0] eax,ebx,ecx,edx,esp,ebp,esi,edi,eip);
  reg fin = 0; reg [31:0] eipq;
  always @(posedge clk) begin
    fin <= rst_n && pipeline.write_inst.wr_finished;
    eipq <= pipeline.write_inst.wr_eip;
    if (fin) $display("S %h %h %h %h %h %h %h %h %h %b%b%b%b%b%b", eax,ebx,ecx,edx,esi,edi,ebp,esp,eipq,
      pipeline.cflag,pipeline.pflag,pipeline.aflag,pipeline.zflag,pipeline.sflag,pipeline.oflag);
  end
endmodule
