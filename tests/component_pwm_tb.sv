`timescale 1ns/1ps
module component_pwm_tb;
    reg clk=0, pwm=0, cs_mode=0, hs=1, cs=1;
    reg [23:0] byte_in=0;
    wire [17:0] code;
    vga_pwm dut(clk,pwm,cs_mode,hs,cs,byte_in,code);
    always #3 clk=~clk;
    integer phase=3,i,j,base,fraction;
    reg [17:0] expected;
    initial begin
        for(i=0;i<16384;i=i+1) begin
            @(negedge clk);
            pwm=i[12]; cs_mode=i[13]; hs=(i%127)<6; cs=(i%61)<9;
            byte_in={i[7:0],~i[7:0],i[9:2]};
            for(j=0;j<3;j=j+1) begin
                base=byte_in[8*j+2+:6]; fraction=byte_in[8*j+:2];
                expected[6*j+:6]=base+(pwm && phase<fraction && base<63);
            end
            @(posedge clk); #1;
            // First active PWM clock occurs at a sync boundary to establish phase.
            if(i>0 && !(pwm && (i%4096)<128) && code!==expected) $fatal(1,"PWM %d",i);
            if(pwm) phase=(cs_mode ? cs:hs) ? 3 : (phase+1)%4;
        end
        $display("PWM phase, saturation and sync selection pass"); $finish;
    end
endmodule
