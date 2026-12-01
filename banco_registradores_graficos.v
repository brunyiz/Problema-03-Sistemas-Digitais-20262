// R0..R15 visiveis na ISA. Indices 16..20 guardam vertices multiword.
module banco_registradores_graficos (
    input wire clk, reset_n, write_enable,
    input wire [4:0] write_addr,
    input wire [31:0] write_data,
    input wire [3:0] ra, rb,
    output wire [31:0] a, b,
    output wire [31:0] p0, p1, p2, p3, p4
);
    reg [31:0] r [0:20];
    integer i;
    always @(posedge clk or negedge reset_n) begin
        if (!reset_n)
            for (i=0; i<21; i=i+1) r[i] <= 32'd0;
        else if (write_enable && write_addr <= 5'd20)
            r[write_addr] <= write_data;
    end
    assign a = r[{1'b0,ra}];
    assign b = r[{1'b0,rb}];
    assign p0 = r[16];
    assign p1 = r[17];
    assign p2 = r[18];
    assign p3 = r[19];
    assign p4 = r[20];
endmodule
