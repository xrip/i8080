#ifndef I8080_M0_H
#define I8080_M0_H

#include <stddef.h>
#include <stdint.h>

#define I8080_FLAG_S    0x80u
#define I8080_FLAG_Z    0x40u
#define I8080_FLAG_AC   0x10u
#define I8080_FLAG_P    0x04u
#define I8080_FLAG_1    0x02u
#define I8080_FLAG_CY   0x01u
#define I8080_FLAG_MASK 0xD5u

/*
 * CPU state for the Cortex-M0/M0+ Thumb-1 assembly core (i8080_m0.S).
 * Assemble i8080_m0.S with -DI8080_M0_FLAT_RAM to use rd_page[0] as a
 * flat 64 KB RAM base without page-table checks or MMIO traps.
 *
 * Fixed byte offsets are used directly by i8080_m0.S:
 *   0..7   r[8] (C, B, E, D, L, H, A, F) / rp[3] (BC, DE, HL)
 *   8..9   sp
 *   10..11 pc
 *   12     interrupt_enabled
 *   13     halted
 *   16..19 cycles
 *   20..83 rd_page[16]  (pre-biased: host_ptr - guest_page_base, or NULL for MMIO)
 *   84..147 wr_page[16] (pre-biased: host_ptr - guest_page_base, or NULL for MMIO/ROM)
 */
typedef struct i8080_m0 {
    union {
        struct {
            union { struct { uint8_t c, b; }; uint16_t bc; };
            union { struct { uint8_t e, d; }; uint16_t de; };
            union { struct { uint8_t l, h; }; uint16_t hl; };
            uint8_t a;
            uint8_t f;
        };
        uint8_t  r[8];
        uint16_t rp[3];
    };

    uint16_t sp;
    uint16_t pc;

    uint8_t interrupt_enabled;
    uint8_t halted;
    uint8_t _pad[2];

    uint32_t cycles;

    const uint8_t *rd_page[16];
    uint8_t       *wr_page[16];
} i8080_m0_t;

#if defined(__arm__) || defined(__thumb__)
_Static_assert(offsetof(i8080_m0_t, sp) == 8, "sp offset mismatch");
_Static_assert(offsetof(i8080_m0_t, pc) == 10, "pc offset mismatch");
_Static_assert(offsetof(i8080_m0_t, interrupt_enabled) == 12, "ie offset mismatch");
_Static_assert(offsetof(i8080_m0_t, halted) == 13, "halted offset mismatch");
_Static_assert(offsetof(i8080_m0_t, cycles) == 16, "cycles offset mismatch");
_Static_assert(offsetof(i8080_m0_t, rd_page) == 20, "rd_page offset mismatch");
_Static_assert(offsetof(i8080_m0_t, wr_page) == 84, "wr_page offset mismatch");
#endif

/* Slow-path MMIO and I/O callbacks implemented by host firmware */
uint8_t i8080_mmio_read8(i8080_m0_t *cpu, uint16_t address);
void    i8080_mmio_write8(i8080_m0_t *cpu, uint16_t address, uint8_t value);
uint8_t i8080_io_read8(i8080_m0_t *cpu, uint8_t port);
void    i8080_io_write8(i8080_m0_t *cpu, uint8_t port, uint8_t value);

/* Implemented in i8080_m0.S */
int i8080_m0_run(i8080_m0_t *cpu, int max_cycles);

/* Map a 4 KB-aligned guest range [guest_addr, guest_addr + size) to host RAM */
static inline void i8080_m0_map_ram(i8080_m0_t *cpu, uint16_t guest_addr,
                                    uint8_t *host_ptr, uint32_t size) {
    uint32_t first = guest_addr >> 12;
    uint32_t count = size >> 12;
    for (uint32_t i = 0; i < count && (first + i) < 16u; ++i) {
        uint8_t *biased = host_ptr + (i << 12) - ((first + i) << 12);
        cpu->rd_page[first + i] = biased;
        cpu->wr_page[first + i] = biased;
    }
}

/* Map a 4 KB-aligned guest range to read-only host ROM (writes trap to MMIO) */
static inline void i8080_m0_map_rom(i8080_m0_t *cpu, uint16_t guest_addr,
                                    const uint8_t *host_ptr, uint32_t size) {
    uint32_t first = guest_addr >> 12;
    uint32_t count = size >> 12;
    for (uint32_t i = 0; i < count && (first + i) < 16u; ++i) {
        cpu->rd_page[first + i] = host_ptr + (i << 12) - ((first + i) << 12);
        cpu->wr_page[first + i] = NULL;
    }
}

static inline void i8080_m0_write8(i8080_m0_t *cpu, uint16_t addr, uint8_t val) {
    uint8_t *p = cpu->wr_page[addr >> 12];
    if (p) {
        p[addr] = val;
    } else {
        i8080_mmio_write8(cpu, addr, val);
    }
}

static inline void i8080_m0_interrupt(i8080_m0_t *cpu, uint8_t rst_opcode) {
    if (!cpu->interrupt_enabled) {
        return;
    }
    cpu->interrupt_enabled = 0;
    cpu->halted = 0;
    uint16_t sp = cpu->sp;
    i8080_m0_write8(cpu, (uint16_t)(sp - 1u), (uint8_t)(cpu->pc >> 8));
    i8080_m0_write8(cpu, (uint16_t)(sp - 2u), (uint8_t)cpu->pc);
    cpu->sp = (uint16_t)(sp - 2u);
    cpu->pc = (uint16_t)(rst_opcode & 0x38u);
}

#endif
