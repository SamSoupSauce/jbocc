# Altera / Intel MAX II EPM240 CPLD Board

The **EPM240T100C5** is a **CPLD** (Complex Programmable Logic Device, 240 logic elements, 50 MHz onboard oscillator, 10-pin JTAG header, 5V power input), not a general-purpose microcontroller. It does not execute CPU assembly directly.

This subfolder provides a synthesizable Verilog starter design ([epm240.v](epm240.v)) that implements:
- Combinational Boolean gates (`logic_and` / `logic_or`) corresponding to `jbocc`'s `je` and `ja` operators
- A 50 MHz clock divider driving an LED blink output (~1 Hz)

## Synthesis & Programming

1. Open Intel Quartus Prime Lite (or Quartus II 13.0sp1 for legacy MAX II devices).
2. Create a project targeting **`EPM240T100C5`**.
3. Add [epm240.v](epm240.v) as the top-level entity `epm240_top`.
4. Assign pins to match your board's 50 MHz oscillator, inputs, and LED headers.
5. Compile and flash via the onboard 10-pin JTAG header using USB-Blaster.

See the [examples index](../README.md) and the [language reference](../../docs/language.md).
