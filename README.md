# STM32C031C6 Cycle Benchmark

This project compares the execution cost of selected C operations and hand-written
ARM Thumb assembly on the STM32C031C6 (Cortex-M0+). It is designed to illustrate
compiler optimization, instruction timing, and the limitations of the ARMv6-M
core.

## What it benchmarks

The firmware runs each test once at startup, subtracts a measurement-overhead
baseline, prints the result over USART2, and stores the result for the LCD:

| Test | Comparison |
| --- | --- |
| T0 | SysTick measurement overhead |
| T1 | Sum 256 32-bit values in C at `-O0` and `-O2` |
| T2 | Integer addition vs. multiplication |
| T3 | Integer division vs. a right shift |
| T4 | Floating-point multiplication |
| T5 | Byte copy at `-O0` and `-O2`, 32-bit word copy, and `memcpy` (256 bytes) |
| T6 | C `-O2` array sum vs. assembly sum, including a four-word unrolled version |
| T7 | 100 `NOP` instructions, used to calibrate the chart |

The assembly routines are in [`Core/Src/asm_sum.s`](Core/Src/asm_sum.s). They
use the Cortex-M0+ Thumb instruction set and the AAPCS calling convention.

## Hardware and peripherals

- **Target:** STM32C031C6Tx / NUCLEO-C031C6
- **Core and clock:** Cortex-M0+, 48 MHz HSI SYSCLK
- **Cycle source:** 24-bit SysTick counter, clocked from the processor
- **Serial output:** USART2, 115200 baud, 8 data bits, no parity, 1 stop bit
  (PA2 TX, PA3 RX)
- **Display:** 1602 LCD in 4-bit mode (PA0, PA1, PA4, PA7, PA8, PA9)
- **LEDs:** PA5 toggles during tests; PA6 turns on when the benchmark completes

The LCD displays each stored test name and result in turn after the run. UART
output is emitted as `test_name,value` lines.

## Build and run

1. Open this folder as an existing STM32 project in STM32CubeIDE.
2. Build the **Debug** configuration. Wokwi is configured to load
   `Debug/BenchC031.elf`.
3. Run the firmware on a NUCLEO-C031C6 or start the Wokwi simulation with the
   VS Code Wokwi extension.
4. Open a serial monitor at **115200 8N1** to view the benchmark output.

The Wokwi board, LCD, LEDs, and wiring are described in [`diagram.json`](diagram.json);
the firmware paths are configured in [`wokwi.toml`](wokwi.toml).

## Current results

[`results.csv`](results.csv) contains the checked-in readings:

| Test | Reading |
| --- | ---: |
| T1_sum_C_O0 | 46408 |
| T1_sum_C_O2 | 12470 |
| T2_int_add | 50 |
| T2_int_mul | 50 |
| T3_int_div | 706 |
| T3_shift | 38 |
| T4_float_mul | 1312 |
| T5_byte_O0 | 46142 |
| T5_byte_O2 | 15482 |
| T5_word_O2 | 3962 |
| T5_memcpy | 18578 |
| T6_sum_C_O2 | 12470 |
| T6_sum_ASM | 12446 |
| T6_sum_ASM4 | 5558 |
| T7_nop_x100 | 1196 |

Treat these as **counter readings from the current dataset**, not confirmed
physical CPU-cycle counts. In particular, the 100-NOP calibration reads 1196,
so the simulator-derived values should not be presented as one SysTick tick per
instruction or as validated real-board timings. Wokwi is useful for functional
testing, but its timing model can differ from the actual microcontroller.
Re-run the firmware on the target hardware before making claims about silicon
cycle counts.

The checked-in [`chart.py`](chart.py) uses the T7 reading to estimate
instructions from the readings and writes [`benchmark.png`](benchmark.png).
That chart is a calibration-based estimate, not a direct cycle-count plot. To
regenerate it after updating `results.csv`, run:

```bash
python3 chart.py
```

The script requires `matplotlib`.

## Measurement notes

- The firmware uses SysTick because the Cortex-M0+ does not provide the DWT
  cycle counter available on some higher Cortex-M cores.
- The counter is 24-bit; at 48 MHz, one uninterrupted measurement must remain
  below approximately 0.35 seconds to avoid wraparound.
- The benchmark subtracts a startup/stop overhead sample. For single-operation
  tests, volatile operand reads and result writes are included in the measured
  region.
- The Cortex-M0+ has no hardware floating-point unit or integer divider, so
  floating-point operations and division may use software routines. Exact
  performance depends on compiler output and target timing.
- Useful comparisons include cycles per instruction (CPI), execution time
  (`cycles / clock_frequency`), and speedup
  (`reference_cycles / optimized_cycles`). Use verified hardware cycle counts
  when applying these formulas to the physical MCU.

## Project files

- [`Core/Src/main.c`](Core/Src/main.c): initialization, benchmark harness,
  SysTick measurement, UART output, LCD display, and LED status
- [`Core/Src/asm_sum.s`](Core/Src/asm_sum.s): standard and unrolled assembly sums
- [`BenchC031.ioc`](BenchC031.ioc): STM32CubeMX configuration
- [`results.csv`](results.csv), [`chart.py`](chart.py),
  [`benchmark.png`](benchmark.png): readings and chart generation
- [`diagram.json`](diagram.json), [`wokwi.toml`](wokwi.toml): Wokwi setup
- `STM32C031C6 Mini-Project Cycle Benchmark, C vs ARM Assembly.docx` and
  `STM32C031C6 Cycle Benchmark_ C vs ARM Assembly.pdf`: project brief and report
