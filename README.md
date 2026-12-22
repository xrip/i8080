# i8080

An Intel 8080 CPU emulator for little-endian targets, including ARM Cortex-M0 and Cortex-M0+ (PY32F003, RP2040).

This repository contains two cores:

- **`i8080.h`**: A header-only C core. It uses `switch` dispatch, packed PSW flags, little-endian register unions, and compile-time memory and I/O hooks.
- **`i8080_m0.h` and `i8080_m0.S`**: A standalone ARMv6-M Thumb-1 assembly core for Cortex-M0 and Cortex-M0+. It uses a 4 KB page-table MMU by default, or flat 64 KB RAM when you build with `-DI8080_M0_FLAT_RAM`.

## C Core (`i8080.h`)

Include `i8080.h`. Implement four callbacks, or override the memory and I/O macros. Then call `i8080_run()`.

```c
#include "i8080.h"

/* Implement these four callbacks, or override the I8080_MEM_* and I8080_IO_* macros: */

uint8_t i8080_mem_read8(i8080_t *cpu, uint16_t address) {
    // Return the byte at `address` from your memory array.
}

void i8080_mem_write8(i8080_t *cpu, uint16_t address, uint8_t value) {
    // Write `value` to `address` in your memory array.
}

uint8_t i8080_io_read8(i8080_t *cpu, uint8_t port) {
    // Read a byte from I/O `port`. Return 0 if the port is unused.
}

void i8080_io_write8(i8080_t *cpu, uint8_t port, uint8_t value) {
    // Write `value` to I/O `port`.
}

/* Initialize and run: */

i8080_t cpu = {
    .pc = 0x0100,
    .sp = 0xf000,
};

while (!cpu.halted) {
    i8080_run(&cpu, 100000);  // Run up to 100000 cycles.
}
```

### Compile-time hooks (`i8080.h`)

Define any of these macros before `#include "i8080.h"`:

| Macro | Default | Purpose |
|---|---|---|
| `I8080_MEM_READ8(cpu, addr)` | `i8080_mem_read8(cpu, addr)` | Inline memory read fast-path |
| `I8080_MEM_WRITE8(cpu, addr, val)` | `i8080_mem_write8(cpu, addr, val)` | Inline memory write fast-path |
| `I8080_IO_READ8(cpu, port)` | `i8080_io_read8(cpu, port)` | Inline I/O read |
| `I8080_IO_WRITE8(cpu, port, val)` | `i8080_io_write8(cpu, port, val)` | Inline I/O write |
| `I8080_CYCLES_T` | `uint32_t` | Type of `cpu.cycles` (set `uint64_t` for runs over 4B cycles) |
| `I8080_RUN_ATTR` | `static inline` | Linkage or section attribute for `i8080_run()` (for example `__not_in_flash_func` on RP2040) |

## Cortex-M0/M0+ Assembly Core (`i8080_m0.h` and `i8080_m0.S`)

Add `i8080_m0.S` to your ARM Cortex-M0/M0+ build with `-mcpu=cortex-m0plus -mthumb`. Include `i8080_m0.h`.

- **Default (4 KB page-table MMU, 3332 B):** Map 4 KB pages with `i8080_m0_map_ram()` and `i8080_m0_map_rom()`. Unmapped or read-only pages (`NULL`) trap to `i8080_mmio_read8()` and `i8080_mmio_write8()`.
- **Flat 64 KB RAM (`-DI8080_M0_FLAT_RAM`, 3016 B):** This mode uses `cpu.rd_page[0]` as a direct 64 KB RAM pointer without page-table checks or MMIO traps. Use it on targets with 64 KB of RAM such as RP2040.

```c
#include "i8080_m0.h"

static uint8_t ram[65536];

i8080_m0_t cpu = {
    .pc = 0x0100,
    .sp = 0xf000,
};
i8080_m0_map_ram(&cpu, 0x0000, ram, sizeof(ram));

while (!cpu.halted) {
    i8080_m0_run(&cpu, 100000);
}
```

### Interrupts

To signal an interrupt, call `i8080_interrupt()` or `i8080_m0_interrupt()` with an RST opcode (`0xC7`–`0xFF`). Bits [5:3] encode the interrupt vector:

```c
i8080_interrupt(&cpu, 0xcf);  // RST 1, calls 0x0008
```

The CPU ignores interrupts while `cpu.interrupt_enabled` is `0` (after `DI` or a previous interrupt). `EI` sets `cpu.interrupt_enabled` to `1`.

### CPU state

You can read and write all registers and packed PSW flags on `i8080_t` (20 bytes on ARMv6-M) and `i8080_m0_t`:

| Field | Description |
|---|---|
| `pc`, `sp` | Program counter, stack pointer |
| `a`, `b`, `c`, `d`, `e`, `h`, `l` | 8-bit registers |
| `bc`, `de`, `hl` | 16-bit register pairs (little-endian union) |
| `f` | Packed PSW flags (`I8080_FLAG_S`, `_Z`, `_AC`, `_P`, `_1`, `_CY`) |
| `interrupt_enabled` | Interrupt enable flag |
| `halted` | `HLT` sets this flag to `1` |
| `cycles` | Total cycle count (`I8080_CYCLES_T`, default `uint32_t`) |

## Cortex-M0+ Benchmarks

Measured with `arm-none-eabi-gcc 15.2.1` (`-mcpu=cortex-m0plus -mthumb -O2`) on a cycle-counting ARMv6-M simulator (0 Flash wait states). Estimates for 24 MHz (PY32F003) and 133 MHz (RP2040) come from `TST8080.COM` (`4924` guest T-states).

| Core | Flash (`.o`) | `TST8080.COM` (M0+ cycles) | `8080PRE.COM` (M0+ cycles) | Est. 8080 clock @ 24 MHz / 133 MHz |
|---|---:|---:|---:|---|
| `i8080.h` (C, 4 KB MMU) | 4464 B | 52,633 (10.69/T) | 69,309 (8.87/T) | 2.25 MHz / 12.4 MHz |
| `i8080_m0.S` (Thumb-1, 4 KB MMU) | 3332 B | 34,931 (7.09/T) | 59,486 (7.61/T) | 3.38 MHz / 18.7 MHz |
| `i8080.h` (C, flat 64 KB RAM) | 2824 B | 39,628 (8.05/T) | 50,849 (6.50/T) | 2.98 MHz / 16.5 MHz |
| `i8080_m0.S` (Thumb-1, `-DI8080_M0_FLAT_RAM`) | 3016 B | 30,296 (6.15/T) | 49,838 (6.38/T) | 3.90 MHz / 21.6 MHz |

Flash wait states reduce real-hardware speed unless the core runs from SRAM. Examples include 1 wait state at 32 MHz on PY32F003 and QSPI XIP misses on RP2040.

## Building

```sh
cmake -B build
cmake --build build
```

## Running

```sh
./build/i8080
```

`main.c` runs the 8080 test ROMs from `tests/` (TST8080, 8080PRE, CPUTEST, 8080EXER, 8080EXM) to check instruction accuracy.
