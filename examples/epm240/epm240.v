// Altera / Intel MAX II EPM240T100C5 CPLD starter module (50 MHz oscillator)
module epm240_top (
    input  wire clk_50m,
    input  wire in_a,
    input  wire in_b,
    output wire logic_and,
    output wire logic_or,
    output reg  led
);
    // Combinational logic matching jbocc Boolean predicates (je / ja)
    assign logic_and = in_a & in_b;
    assign logic_or  = in_a | in_b;

    // 50 MHz -> ~1 Hz LED blink divider
    reg [24:0] cnt = 25'd0;
    always @(posedge clk_50m) begin
        if (cnt == 25'd24_999_999) begin
            cnt <= 25'd0;
            led <= ~led;
        end else begin
            cnt <= cnt + 25'd1;
        end
    end
endmodule
