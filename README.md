# ECE 481 — Lab 6: UART Transmitter

## Project Overview

This project involves designing and implementing a UART transmitter using SystemVerilog on the Basys3 FPGA board. The transmitter uses a finite-state machine (FSM), a baud-rate generator, and a shift register to send data through serial communication.

The design operates at 115200 baud using the 8-N-1 format, which consists of one start bit, eight data bits, no parity bit, and one stop bit.

## Project Files

### Source Files (`src/`)

**baud_tick.sv**

- Generates the timing pulses needed for UART transmission.
- Uses the clock frequency and baud rate to calculate the number of clock cycles per bit.
- Generates a one-cycle tick when the required number of clock cycles has passed.

**uart_frame_shift.sv**

- Loads the 8-bit input data into a 10-bit UART frame.
- Adds the start bit (0) and stop bit (1).
- Shifts the frame to the right, transmitting the least significant bit first.
- Inserts 1s during shifting to maintain the UART idle-high behavior.

**uart_tx_controller.sv**

- Contains the finite-state machine that controls transmission.
- Uses four states: IDLE, LOAD, TRANSMIT, and DONE.
- Generates control signals for loading, shifting, and counting bits.
- Controls the busy and done output signals.

**uart_tx.sv**

- Connects the FSM controller, baud-rate generator, shift register, and bit counter.
- Captures the input data when a transmission begins.
- Tracks the number of bits transmitted.
- Provides the main UART transmitter interface.

**lab6_top.sv**

- Connects the UART transmitter to the Basys3 hardware.
- Uses switches SW0–SW7 to select the transmitted data.
- Uses the 100 MHz onboard clock.
- Automatically starts another transmission when the previous transmission finishes.
- Uses BTNU as a reset button and LED0 to indicate the busy signal.

### Simulation Files (`sim/`)

**tb_baud_tick.sv**

- Tests the baud-rate generator.
- Checks that timing pulses occur at the correct intervals.
- Verifies reset and enable behavior.

**tb_uart_frame_shift.sv**

- Tests the UART frame shift register.
- Verifies that the start bit, data bits, and stop bit are loaded correctly.
- Checks that the register shifts correctly.

**tb_uart_tx.sv**

- Tests the complete UART transmitter.
- Verifies the start bit, stop bit, and data ordering.
- Checks the busy and done signals.
- Tests multiple bytes and verifies that changes to input data do not affect an active transmission.
- Displays a PASS message when all tests complete without errors.

### Constraint File (`constr/`)

**Basys3.xdc**

- Assigns the input and output signals to the physical FPGA pins.
- Configures the 100 MHz clock with a 10 ns timing constraint.
- Assigns the UART transmit output to pin A18.
- Defines pin assignments for the switches, reset button, and LED.
- Uses the LVCMOS33 I/O standard.

## Running the Project

### Simulation

1. Open the project in Vivado.
2. Set the desired testbench as the simulation top.
3. Run Behavioral Simulation.
4. Examine the waveforms and simulation messages.
5. Verify that the testbench completes with zero errors.

### Hardware Implementation

1. Set the hardware top-level module as the synthesis top.
2. Run Synthesis and Implementation.
3. Generate the bitstream.
4. Program the Basys3 FPGA.
5. Open PuTTY and connect to the board's USB serial COM port.

PuTTY settings:

- Baud rate: 115200
- Data bits: 8
- Parity: None
- Stop bits: 1
- Flow control: None

Example switch values:

| Character | Hexadecimal | Binary |
|---|---|---|
| A | 0x41 | 01000001 |
| B | 0x42 | 01000010 |
| C | 0x43 | 01000011 |

The selected character is transmitted repeatedly until the switch values are changed.

## Verification and Results

Behavioral simulation was used to verify that the UART transmitter operated correctly. The integrated testbench checked multiple data patterns, bit timing, control signals, and transmission completion.

The design was also synthesized and implemented on the Basys3 FPGA.

Post-implementation timing results:

- Clock frequency: 100 MHz
- Clock period: 10 ns
- Worst Negative Slack (WNS): +5.990 ns
- Total Negative Slack (TNS): 0.000 ns
- Failing endpoints: 0

The positive WNS confirmed that the design met the required 100 MHz timing constraint.

## Conclusion

This project demonstrates how an FSM controller and datapath can be combined to implement UART serial communication. The design was verified using SystemVerilog testbenches and tested on the Basys3 FPGA. The simulation and implementation results demonstrated correct UART operation and successful timing verification.