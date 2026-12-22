#ifndef I8080_H
#define I8080_H

#include <stdint.h>

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__)
#error "i8080.h requires a little-endian target"
#endif

/* ----------------------------------------------------------------
 * Optional compile-time hooks (define before #include "i8080.h")
 * ---------------------------------------------------------------- */

#ifndef I8080_CYCLES_T
#define I8080_CYCLES_T uint32_t
#endif

#ifndef I8080_RUN_ATTR
#define I8080_RUN_ATTR static inline
#endif

#if defined(__GNUC__) || defined(__clang__)
#define I8080_UNREACHABLE() __builtin_unreachable()
#else
#define I8080_UNREACHABLE() ((void)0)
#endif

/* ----------------------------------------------------------------
 * Intel 8080 flag bits (PSW format: S Z 0 AC 0 P 1 CY)
 * ---------------------------------------------------------------- */

#define I8080_FLAG_S    0x80u
#define I8080_FLAG_Z    0x40u
#define I8080_FLAG_AC   0x10u
#define I8080_FLAG_P    0x04u
#define I8080_FLAG_1    0x02u
#define I8080_FLAG_CY   0x01u
#define I8080_FLAG_MASK 0xD5u

/* ----------------------------------------------------------------
 * Intel 8080 CPU state (20 bytes on ARMv6-M)
 *
 * Little-endian pairs place r[0..7] as C, B, E, D, L, H, A, F.
 * That layout maps 8080 3-bit register codes (0..5, 7) to r[reg ^ 1]
 * without a switch or branch.
 * ---------------------------------------------------------------- */

typedef struct i8080 {
    union {
        struct {
            union { struct { uint8_t c, b; }; uint16_t bc; };
            union { struct { uint8_t e, d; }; uint16_t de; };
            union { struct { uint8_t l, h; }; uint16_t hl; };
            uint8_t a;
            uint8_t f;
        };
        uint8_t  r[8];
        uint16_t rp[3]; /* 0=BC, 1=DE, 2=HL */
    };

    uint16_t sp;
    uint16_t pc;

    uint8_t interrupt_enabled;
    uint8_t halted;

    I8080_CYCLES_T cycles;
} i8080_t;

/* ----------------------------------------------------------------
 * Memory and I/O callbacks (override macros for inline fast-path)
 * ---------------------------------------------------------------- */

#ifndef I8080_MEM_READ8
uint8_t i8080_mem_read8(i8080_t *cpu, uint16_t address);
#define I8080_MEM_READ8(cpu, addr) i8080_mem_read8((cpu), (addr))
#endif

#ifndef I8080_MEM_WRITE8
void i8080_mem_write8(i8080_t *cpu, uint16_t address, uint8_t value);
#define I8080_MEM_WRITE8(cpu, addr, val) i8080_mem_write8((cpu), (addr), (val))
#endif

#ifndef I8080_IO_READ8
uint8_t i8080_io_read8(i8080_t *cpu, uint8_t port);
#define I8080_IO_READ8(cpu, port) i8080_io_read8((cpu), (port))
#endif

#ifndef I8080_IO_WRITE8
void i8080_io_write8(i8080_t *cpu, uint8_t port, uint8_t value);
#define I8080_IO_WRITE8(cpu, port, val) i8080_io_write8((cpu), (port), (val))
#endif

/* ----------------------------------------------------------------
 * Precomputed S, Z, P flags plus fixed bit 1 (0x02)
 * ---------------------------------------------------------------- */

static const uint8_t i8080_szp[256] = {
    0x46,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,
    0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,
    0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,
    0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,
    0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,
    0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,
    0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,
    0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,
    0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,
    0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,
    0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,
    0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,
    0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,
    0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,
    0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,
    0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,
};

static const uint8_t i8080_cond_mask[4] = {
    I8080_FLAG_Z, I8080_FLAG_CY, I8080_FLAG_P, I8080_FLAG_S
};

/* ----------------------------------------------------------------
 * Stack, immediate, condition, and interrupt helpers
 * ---------------------------------------------------------------- */

static inline void i8080_push16(i8080_t *cpu, const uint16_t value) {
    const uint16_t sp = cpu->sp;
    I8080_MEM_WRITE8(cpu, (uint16_t)(sp - 1u), (uint8_t)(value >> 8));
    I8080_MEM_WRITE8(cpu, (uint16_t)(sp - 2u), (uint8_t)value);
    cpu->sp = (uint16_t)(sp - 2u);
}

static inline uint16_t i8080_pop16(i8080_t *cpu) {
    const uint16_t sp = cpu->sp;
    const uint8_t lo = I8080_MEM_READ8(cpu, sp);
    const uint8_t hi = I8080_MEM_READ8(cpu, (uint16_t)(sp + 1u));
    cpu->sp = (uint16_t)(sp + 2u);
    return (uint16_t)(((uint16_t)hi << 8) | lo);
}

static inline uint16_t i8080_read16_imm(i8080_t *cpu, uint16_t *pc) {
    (void)cpu;
    const uint16_t addr = *pc;
    const uint8_t lo = I8080_MEM_READ8(cpu, addr);
    const uint8_t hi = I8080_MEM_READ8(cpu, (uint16_t)(addr + 1u));
    *pc = (uint16_t)(addr + 2u);
    return (uint16_t)(((uint16_t)hi << 8) | lo);
}

static inline int i8080_cond(const i8080_t *cpu, const uint32_t opcode) {
    const uint32_t flag_set = (cpu->f & i8080_cond_mask[(opcode >> 4) & 3u]) != 0u;
    return flag_set == ((opcode >> 3) & 1u);
}

static inline void i8080_interrupt(i8080_t *cpu, const uint8_t rst_opcode) {
    if (!cpu->interrupt_enabled) {
        return;
    }

    cpu->interrupt_enabled = 0;
    cpu->halted = 0;

    i8080_push16(cpu, cpu->pc);
    cpu->pc = (uint16_t)(rst_opcode & 0x38u);
}

/* ----------------------------------------------------------------
 * ALU helpers
 * ---------------------------------------------------------------- */

static inline void i8080_alu(i8080_t *cpu, const uint32_t op, const uint8_t value) {
    const uint32_t a = cpu->a;
    uint32_t r;

    switch (op & 7u) {
        case 0: /* ADD */
            r = a + value;
            cpu->a = (uint8_t)r;
            cpu->f = (uint8_t)(i8080_szp[(uint8_t)r] | ((a ^ value ^ r) & I8080_FLAG_AC) | (r >> 8));
            break;
        case 1: /* ADC */
            r = a + value + (cpu->f & I8080_FLAG_CY);
            cpu->a = (uint8_t)r;
            cpu->f = (uint8_t)(i8080_szp[(uint8_t)r] | ((a ^ value ^ r) & I8080_FLAG_AC) | (r >> 8));
            break;
        case 2: /* SUB */
            r = a - value;
            cpu->a = (uint8_t)r;
            cpu->f = (uint8_t)(i8080_szp[(uint8_t)r] | (~(a ^ value ^ r) & I8080_FLAG_AC) | (r >> 31));
            break;
        case 3: /* SBB */
            r = a - value - (cpu->f & I8080_FLAG_CY);
            cpu->a = (uint8_t)r;
            cpu->f = (uint8_t)(i8080_szp[(uint8_t)r] | (~(a ^ value ^ r) & I8080_FLAG_AC) | (r >> 31));
            break;
        case 4: /* ANA */
            r = a & value;
            cpu->a = (uint8_t)r;
            cpu->f = (uint8_t)(i8080_szp[r] | (((a | value) << 1) & I8080_FLAG_AC));
            break;
        case 5: /* XRA */
            r = a ^ value;
            cpu->a = (uint8_t)r;
            cpu->f = i8080_szp[r];
            break;
        case 6: /* ORA */
            r = a | value;
            cpu->a = (uint8_t)r;
            cpu->f = i8080_szp[r];
            break;
        case 7: /* CMP */
            r = a - value;
            cpu->f = (uint8_t)(i8080_szp[(uint8_t)r] | (~(a ^ value ^ r) & I8080_FLAG_AC) | (r >> 31));
            break;
        default:
            I8080_UNREACHABLE();
    }
}

static inline void i8080_DAA(i8080_t *cpu) {
    const uint8_t a = cpu->a;
    const uint8_t f = cpu->f;
    uint8_t da = 0;
    uint8_t cy = f & I8080_FLAG_CY;

    if ((f & I8080_FLAG_AC) || (a & 0x0fu) > 9u) {
        da = 0x06u;
    }
    if (cy || a > 0x99u) {
        da |= 0x60u;
        cy = I8080_FLAG_CY;
    }

    const uint8_t r = (uint8_t)(a + da);
    cpu->a = r;
    cpu->f = (uint8_t)(i8080_szp[r] | ((a ^ da ^ r) & I8080_FLAG_AC) | cy);
}

/* ----------------------------------------------------------------
 * Opcode dispatch and execution loop
 *
 * Countdown cycles and local pc keep pc in a register on Cortex-M0+
 * with zero stack spills. Dedicated M and SP cases remove runtime
 * r==6 and rp==3 checks while keeping standard switch readability.
 * ---------------------------------------------------------------- */

I8080_RUN_ATTR int i8080_run(i8080_t *cpu, const int max_cycles) {
    if (cpu->halted || max_cycles <= 0) {
        return 0;
    }

    int cycles = max_cycles;
    uint16_t pc = cpu->pc;

    do {
        const uint32_t opcode = I8080_MEM_READ8(cpu, pc++);

        switch (opcode) {
            case 0x00: case 0x08: case 0x10: case 0x18: /* NOP (+ illegal) */
            case 0x20: case 0x28: case 0x30: case 0x38:
                cycles -= 4;
                break;

            /* ---- 16-bit loads, inc, dec, add (SP split out) ---- */

            case 0x01: case 0x11: case 0x21: /* LXI B/D/H, d16 */
                cpu->rp[(opcode >> 4) & 3u] = i8080_read16_imm(cpu, &pc);
                cycles -= 10;
                break;

            case 0x31: /* LXI SP, d16 */
                cpu->sp = i8080_read16_imm(cpu, &pc);
                cycles -= 10;
                break;

            case 0x02: case 0x12: /* STAX B / D */
                I8080_MEM_WRITE8(cpu, cpu->rp[(opcode >> 4) & 1u], cpu->a);
                cycles -= 7;
                break;

            case 0x0a: case 0x1a: /* LDAX B / D */
                cpu->a = I8080_MEM_READ8(cpu, cpu->rp[(opcode >> 4) & 1u]);
                cycles -= 7;
                break;

            case 0x03: case 0x13: case 0x23: /* INX B/D/H */
                cpu->rp[(opcode >> 4) & 3u]++;
                cycles -= 5;
                break;

            case 0x33: /* INX SP */
                cpu->sp++;
                cycles -= 5;
                break;

            case 0x0b: case 0x1b: case 0x2b: /* DCX B/D/H */
                cpu->rp[(opcode >> 4) & 3u]--;
                cycles -= 5;
                break;

            case 0x3b: /* DCX SP */
                cpu->sp--;
                cycles -= 5;
                break;

            case 0x09: case 0x19: case 0x29: /* DAD B/D/H */
            {
                const uint32_t r = (uint32_t)cpu->hl + cpu->rp[(opcode >> 4) & 3u];
                cpu->hl = (uint16_t)r;
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | (r >> 16));
                cycles -= 10;
                break;
            }

            case 0x39: /* DAD SP */
            {
                const uint32_t r = (uint32_t)cpu->hl + cpu->sp;
                cpu->hl = (uint16_t)r;
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | (r >> 16));
                cycles -= 10;
                break;
            }

            /* ---- 8-bit INR, DCR, MVI (M split out) ---- */

            case 0x04: case 0x0c: case 0x14: case 0x1c: /* INR r */
            case 0x24: case 0x2c: case 0x3c:
            {
                const uint32_t idx = ((opcode >> 3) & 7u) ^ 1u;
                const uint8_t old = cpu->r[idx];
                const uint8_t val = (uint8_t)(old + 1u);
                cpu->r[idx] = val;
                cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | ((old ^ val) & I8080_FLAG_AC));
                cycles -= 5;
                break;
            }

            case 0x34: /* INR M */
            {
                const uint16_t hl = cpu->hl;
                const uint8_t old = I8080_MEM_READ8(cpu, hl);
                const uint8_t val = (uint8_t)(old + 1u);
                cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | ((old ^ val) & I8080_FLAG_AC));
                I8080_MEM_WRITE8(cpu, hl, val);
                cycles -= 10;
                break;
            }

            case 0x05: case 0x0d: case 0x15: case 0x1d: /* DCR r */
            case 0x25: case 0x2d: case 0x3d:
            {
                const uint32_t idx = ((opcode >> 3) & 7u) ^ 1u;
                const uint8_t old = cpu->r[idx];
                const uint8_t val = (uint8_t)(old - 1u);
                cpu->r[idx] = val;
                cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | (~(old ^ val) & I8080_FLAG_AC));
                cycles -= 5;
                break;
            }

            case 0x35: /* DCR M */
            {
                const uint16_t hl = cpu->hl;
                const uint8_t old = I8080_MEM_READ8(cpu, hl);
                const uint8_t val = (uint8_t)(old - 1u);
                cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | (~(old ^ val) & I8080_FLAG_AC));
                I8080_MEM_WRITE8(cpu, hl, val);
                cycles -= 10;
                break;
            }

            case 0x06: case 0x0e: case 0x16: case 0x1e: /* MVI r, d8 */
            case 0x26: case 0x2e: case 0x3e:
                cpu->r[((opcode >> 3) & 7u) ^ 1u] = I8080_MEM_READ8(cpu, pc++);
                cycles -= 7;
                break;

            case 0x36: /* MVI M, d8 */
                I8080_MEM_WRITE8(cpu, cpu->hl, I8080_MEM_READ8(cpu, pc++));
                cycles -= 10;
                break;

            /* ---- Rotates, DAA, CMA, carry, direct memory ---- */

            case 0x07: /* RLC */
            {
                const uint8_t cy = cpu->a >> 7;
                cpu->a = (uint8_t)((cpu->a << 1) | cy);
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | cy);
                cycles -= 4;
                break;
            }

            case 0x0f: /* RRC */
            {
                const uint8_t cy = cpu->a & 1u;
                cpu->a = (uint8_t)((cpu->a >> 1) | (cy << 7));
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | cy);
                cycles -= 4;
                break;
            }

            case 0x17: /* RAL */
            {
                const uint8_t new_cy = cpu->a >> 7;
                cpu->a = (uint8_t)((cpu->a << 1) | (cpu->f & I8080_FLAG_CY));
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | new_cy);
                cycles -= 4;
                break;
            }

            case 0x1f: /* RAR */
            {
                const uint8_t new_cy = cpu->a & 1u;
                cpu->a = (uint8_t)((cpu->a >> 1) | ((cpu->f & I8080_FLAG_CY) << 7));
                cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | new_cy);
                cycles -= 4;
                break;
            }

            case 0x22: /* SHLD a16 */
            {
                const uint16_t addr = i8080_read16_imm(cpu, &pc);
                I8080_MEM_WRITE8(cpu, addr, cpu->l);
                I8080_MEM_WRITE8(cpu, (uint16_t)(addr + 1u), cpu->h);
                cycles -= 16;
                break;
            }

            case 0x27: /* DAA */ i8080_DAA(cpu); cycles -= 4; break;

            case 0x2a: /* LHLD a16 */
            {
                const uint16_t addr = i8080_read16_imm(cpu, &pc);
                cpu->l = I8080_MEM_READ8(cpu, addr);
                cpu->h = I8080_MEM_READ8(cpu, (uint16_t)(addr + 1u));
                cycles -= 16;
                break;
            }

            case 0x2f: /* CMA */ cpu->a = (uint8_t)~cpu->a; cycles -= 4; break;

            case 0x32: /* STA a16 */
                I8080_MEM_WRITE8(cpu, i8080_read16_imm(cpu, &pc), cpu->a);
                cycles -= 13;
                break;

            case 0x37: /* STC */ cpu->f |= I8080_FLAG_CY; cycles -= 4; break;

            case 0x3a: /* LDA a16 */
                cpu->a = I8080_MEM_READ8(cpu, i8080_read16_imm(cpu, &pc));
                cycles -= 13;
                break;

            case 0x3f: /* CMC */ cpu->f ^= I8080_FLAG_CY; cycles -= 4; break;

            /* ---- 0x40..0x7F: MOV r,r / MOV r,M / MOV M,r / HLT ---- */

            case 0x46: case 0x4e: case 0x56: case 0x5e: /* MOV r, M */
            case 0x66: case 0x6e: case 0x7e:
                cpu->r[((opcode >> 3) & 7u) ^ 1u] = I8080_MEM_READ8(cpu, cpu->hl);
                cycles -= 7;
                break;

            case 0x70: case 0x71: case 0x72: case 0x73: /* MOV M, r */
            case 0x74: case 0x75: case 0x77:
                I8080_MEM_WRITE8(cpu, cpu->hl, cpu->r[(opcode & 7u) ^ 1u]);
                cycles -= 7;
                break;

            case 0x76: /* HLT */
                cpu->halted = 1;
                cycles -= 7;
                goto done;

            case 0x40 ... 0x45: case 0x47:
            case 0x48 ... 0x4d: case 0x4f:
            case 0x50 ... 0x55: case 0x57:
            case 0x58 ... 0x5d: case 0x5f:
            case 0x60 ... 0x65: case 0x67:
            case 0x68 ... 0x6d: case 0x6f:
            case 0x78 ... 0x7d: case 0x7f: /* MOV r, r */
                cpu->r[((opcode >> 3) & 7u) ^ 1u] = cpu->r[(opcode & 7u) ^ 1u];
                cycles -= 5;
                break;

            /* ---- 0x80..0xBF: ALU r / ALU M ---- */

            case 0x86: case 0x8e: case 0x96: case 0x9e: /* ALU M */
            case 0xa6: case 0xae: case 0xb6: case 0xbe:
                i8080_alu(cpu, (opcode >> 3) & 7u, I8080_MEM_READ8(cpu, cpu->hl));
                cycles -= 7;
                break;

            case 0x80 ... 0x85: case 0x87:
            case 0x88 ... 0x8d: case 0x8f:
            case 0x90 ... 0x95: case 0x97:
            case 0x98 ... 0x9d: case 0x9f:
            case 0xa0 ... 0xa5: case 0xa7:
            case 0xa8 ... 0xad: case 0xaf:
            case 0xb0 ... 0xb5: case 0xb7:
            case 0xb8 ... 0xbd: case 0xbf: /* ALU r */
                i8080_alu(cpu, (opcode >> 3) & 7u, cpu->r[(opcode & 7u) ^ 1u]);
                cycles -= 4;
                break;

            /* ---- 0xC0..0xFF: Control flow, stack, I/O ---- */

            case 0xc0: case 0xc8: case 0xd0: case 0xd8: /* Rcc */
            case 0xe0: case 0xe8: case 0xf0: case 0xf8:
                if (i8080_cond(cpu, opcode)) {
                    pc = i8080_pop16(cpu);
                    cycles -= 11;
                } else {
                    cycles -= 5;
                }
                break;

            case 0xc1: case 0xd1: case 0xe1: /* POP B/D/H */
                cpu->rp[(opcode >> 4) & 3u] = i8080_pop16(cpu);
                cycles -= 10;
                break;

            case 0xf1: /* POP PSW */
            {
                const uint16_t psw = i8080_pop16(cpu);
                cpu->a = (uint8_t)(psw >> 8);
                cpu->f = (uint8_t)((psw & I8080_FLAG_MASK) | I8080_FLAG_1);
                cycles -= 10;
                break;
            }

            case 0xc2: case 0xca: case 0xd2: case 0xda: /* Jcc */
            case 0xe2: case 0xea: case 0xf2: case 0xfa:
            {
                const uint16_t addr = i8080_read16_imm(cpu, &pc);
                if (i8080_cond(cpu, opcode)) pc = addr;
                cycles -= 10;
                break;
            }

            case 0xc3: case 0xcb: /* JMP (+ illegal) */
                pc = i8080_read16_imm(cpu, &pc);
                cycles -= 10;
                break;

            case 0xc4: case 0xcc: case 0xd4: case 0xdc: /* Ccc */
            case 0xe4: case 0xec: case 0xf4: case 0xfc:
            {
                const uint16_t addr = i8080_read16_imm(cpu, &pc);
                if (i8080_cond(cpu, opcode)) {
                    i8080_push16(cpu, pc);
                    pc = addr;
                    cycles -= 17;
                } else {
                    cycles -= 11;
                }
                break;
            }

            case 0xc5: case 0xd5: case 0xe5: /* PUSH B/D/H */
                i8080_push16(cpu, cpu->rp[(opcode >> 4) & 3u]);
                cycles -= 11;
                break;

            case 0xf5: /* PUSH PSW */
                i8080_push16(cpu, (uint16_t)(((uint16_t)cpu->a << 8) | cpu->f | I8080_FLAG_1));
                cycles -= 11;
                break;

            case 0xc6: case 0xce: case 0xd6: case 0xde: /* ADI/ACI/SUI/SBI */
            case 0xe6: case 0xee: case 0xf6: case 0xfe: /* ANI/XRI/ORI/CPI */
                i8080_alu(cpu, (opcode >> 3) & 7u, I8080_MEM_READ8(cpu, pc++));
                cycles -= 7;
                break;

            case 0xc7: case 0xcf: case 0xd7: case 0xdf: /* RST 0..7 */
            case 0xe7: case 0xef: case 0xf7: case 0xff:
                i8080_push16(cpu, pc);
                pc = (uint16_t)(opcode & 0x38u);
                cycles -= 11;
                break;

            case 0xc9: case 0xd9: /* RET (+ illegal) */
                pc = i8080_pop16(cpu);
                cycles -= 10;
                break;

            case 0xcd: case 0xdd: case 0xed: case 0xfd: /* CALL (+ illegal) */
            {
                const uint16_t addr = i8080_read16_imm(cpu, &pc);
                i8080_push16(cpu, pc);
                pc = addr;
                cycles -= 17;
                break;
            }

            case 0xd3: /* OUT d8 */
            {
                const uint8_t port = I8080_MEM_READ8(cpu, pc++);
                cpu->pc = pc;
                I8080_IO_WRITE8(cpu, port, cpu->a);
                cycles -= 10;
                if (cpu->halted) goto done;
                break;
            }

            case 0xdb: /* IN d8 */
            {
                const uint8_t port = I8080_MEM_READ8(cpu, pc++);
                cpu->pc = pc;
                cpu->a = I8080_IO_READ8(cpu, port);
                cycles -= 10;
                if (cpu->halted) goto done;
                break;
            }

            case 0xe3: /* XTHL */
            {
                const uint16_t sp = cpu->sp;
                const uint8_t lo = I8080_MEM_READ8(cpu, sp);
                const uint8_t hi = I8080_MEM_READ8(cpu, (uint16_t)(sp + 1u));
                I8080_MEM_WRITE8(cpu, sp, cpu->l);
                I8080_MEM_WRITE8(cpu, (uint16_t)(sp + 1u), cpu->h);
                cpu->l = lo;
                cpu->h = hi;
                cycles -= 18;
                break;
            }

            case 0xe9: /* PCHL */
                pc = cpu->hl;
                cycles -= 5;
                break;

            case 0xeb: /* XCHG */
            {
                const uint16_t tmp = cpu->hl;
                cpu->hl = cpu->de;
                cpu->de = tmp;
                cycles -= 4;
                break;
            }

            case 0xf3: /* DI */
                cpu->interrupt_enabled = 0;
                cycles -= 4;
                break;

            case 0xf9: /* SPHL */
                cpu->sp = cpu->hl;
                cycles -= 5;
                break;

            case 0xfb: /* EI */
                cpu->interrupt_enabled = 1;
                cycles -= 4;
                break;

            default:
                I8080_UNREACHABLE();
        }
    } while (cycles > 0);

done:
    cpu->pc = pc;
    {
        const int ran = max_cycles - cycles;
        cpu->cycles += (I8080_CYCLES_T)ran;
        return ran;
    }
}

#endif
