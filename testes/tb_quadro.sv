`timescale 1ns/1ps
module tb_quadro;
    reg clk=0, reset_n=0, pedir=0;
    always #5 clk=~clk;
    wire vblank, concluido, visivel;
    wire [9:0] numero;
    integer eventos=0, ciclos_blank=0;

    controlador_vga #(.H_ATIVO(10'd4),.H_TOTAL(10'd8),
       .V_ATIVO(10'd2),.V_TOTAL(10'd4),.H_FRONT_PORCH(10'd1),
       .H_SYNC_PULSE(10'd1),.V_FRONT_PORCH(10'd1),.V_SYNC_PULSE(10'd1))
       vga(.vga_clk(clk),.vga_rst_n(reset_n),.o_vblank(vblank),.o_blank_n(visivel));
    unidade_controle_quadro u(.clk(clk),.reset_n(reset_n),.vblank_vga(vblank),
       .solicitar(pedir),.concluido(concluido),.numero_quadro(numero));
    always @(negedge clk) if (reset_n) begin
        if (vblank) ciclos_blank=ciclos_blank+1;
        if (vblank && visivel) $fatal(1,"Video ativo no VBlank");
        if (concluido) eventos=eventos+1;
    end
    initial begin
        repeat(3) @(negedge clk); reset_n=1;
        wait(numero==1);
        @(negedge clk); pedir=1;
        @(negedge clk); pedir=0;
        wait(concluido);
        if (numero!=2 || !vblank) $fatal(1,"Pedido durante VBlank liberado cedo");
        @(posedge clk); @(negedge clk);
        if (concluido) $fatal(1,"Conclusao nao e um pulso");
        wait(numero==3);
        @(posedge clk);
        if (eventos!=1 || ciclos_blank<32) $fatal(1,"Quadro nao livre");
        $display("OK: VGA e unidade de quadro operam continuamente");
        $finish;
    end
    initial begin #5000; $fatal(1,"Timeout do teste VGA"); end
endmodule
