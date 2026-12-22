# i8080

An Intel 8080 CPU emulator for little-endian targets, including ARM Cortex-M0/M0+ (PY32F003, RP2040).

Two implementations are included:

- **`i8080.h`** — header-only portable C core (`switch` dispatch, packed PSW flags, little-endian union register pairs, compile-time memory/I/O hooks).
- **`i8080_m0.h` + `i8080_m0.S`** — standalone ARMv6-M Thumb-1 assembly core for Cortex-M0/M0+ with a 4 KB page-table MMU (or `-DI8080_M0_FLAT_RAM` for flat 64 KB RAM).

## C Core (`i8080.h`)

Include `i8080.h`, implement four callbacks (or override the memory/I/O macros), and call `i8080_run()`:

```c
#include "i8080.h"

/* Implement these four callbacks (or override I8080_MEM_* / I8080_IO_* macros): */

uint8_t i8080_mem_read8(i8080_t *cpu, uint16_t address) {
    // Return the byte at `address` from your memory array.
}

void i8080_mem_write8(i8080_t *cpu, uint16_t address, uint8_t value) {
    // Write `value` to `address` in your memory array.
}

uint8_t i8080_io_read8(i8080_t *cpu, uint8_t port) {
    // Read a byte from I/O `port`. Return 0 if unused.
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
    i8080_run(&cpu, 100000);  // run up to 100000 cycles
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
| `I8080_CYCLES_T` | `uint32_t` | Type of `cpu.cycles` (set `uint64_t` for >4B cycle runs) |
| `I8080_RUN_ATTR` | `static inline` | Linkage or section attribute for `i8080_run()` (e.g. `__not_in_flash_func` on RP2040) |

## Cortex-M0/M0+ Assembly Core (`i8080_m0.h` + `i8080_m0.S`)

Add `i8080_m0.S` to your ARM Cortex-M0/M0+ build (`-mcpu=cortex-m0plus -mthumb`) and include `i8080_m0.h`.

- **Default (4 KB page-table MMU, 3332 B):** Map 4 KB pages with `i8080_m0_map_ram()` and `i8080_m0_map_rom()`. Unmapped or read-only pages (`NULL`) trap to `i8080_mmio_read8()` / `i8080_mmio_write8()`.
- **Flat 64 KB RAM (`-DI8080_M0_FLAT_RAM`, 3016 B):** Uses `cpu.rd_page[0]` as a direct 64 KB RAM pointer with no page-table checks or MMIO traps (ideal for RP2040).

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

To signal an interrupt, call `i8080_interrupt()` (or `i8080_m0_interrupt()`) with an RST opcode (0xC7–0xFF, bits [5:3] encode the vector):

```c
i8080_interrupt(&cpu, 0xcf);  // RST 1, calls 0x0008
```

Interrupts are ignored while `cpu.interrupt_enabled` is `0` (after `DI` or a previous interrupt). `EI` sets it to `1`.

### CPU state

All registers and packed PSW flags are directly accessible on `i8080_t` (20 bytes on ARMv6-M) and `i8080_m0_t`:

| Field | Description |
|---|---|
| `pc`, `sp` | Program counter, stack pointer |
| `a`, `b`, `c`, `d`, `e`, `h`, `l` | 8-bit registers |
| `bc`, `de`, `hl` | 16-bit register pairs (little-endian union) |
| `f` | Packed PSW flags (`I8080_FLAG_S`, `_Z`, `_AC`, `_P`, `_1`, `_CY`) |
| `interrupt_enabled` | Interrupt enable flag |
| `halted` | Set by `HLT` |
| `cycles` | Total cycle count (`I8080_CYCLES_T`, default `uint32_t`) |

## Building

```sh
cmake -B build
cmake --build build
```

## Running

```sh
./build/i8080
```

`main.c` runs the 8080 test ROMs from `tests/` (TST8080, 8080PRE, CPUTEST, 8080EXER, 8080EXM) to verify instruction-level accuracy.
