#ifndef I8080_H
#define I8080_H

#include <stdint.h>

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__)
#error "i8080_fast.h requires a little-endian target"
#endif

/* ----------------------------------------------------------------
 * Optional compile-time hooks (define before #include "i8080_fast.h")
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
 * Stack, condition, and interrupt helpers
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
 * Direct-threaded execution loop (requires GCC or Clang)
 *
 * Countdown cycles and one 256-entry jump table free two registers
 * on Cortex-M0+, which keeps pc in a register with zero stack spills.
 * Dedicated M and SP labels remove all runtime r==6 and rp==3 checks.
 * ---------------------------------------------------------------- */

#define I8080_IMM8() I8080_MEM_READ8(cpu, pc++)
#define I8080_IMM16(dst) do { \
    const uint8_t _lo = I8080_MEM_READ8(cpu, pc); \
    const uint8_t _hi = I8080_MEM_READ8(cpu, (uint16_t)(pc + 1u)); \
    pc = (uint16_t)(pc + 2u); \
    (dst) = (uint16_t)(((uint16_t)_hi << 8) | _lo); \
} while (0)

#define I8080_DISPATCH() do { \
    if (cycles <= 0) goto done; \
    opcode = I8080_MEM_READ8(cpu, pc++); \
    goto *jt[opcode]; \
} while (0)

I8080_RUN_ATTR int i8080_run(i8080_t *cpu, const int max_cycles) {
    if (cpu->halted || max_cycles <= 0) {
        return 0;
    }

    static const void *const jt[256] = {
        /* 0x00 */ &&op_nop,  &&op_lxi,  &&op_stax, &&op_inx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_rlc,
                   &&op_nop,  &&op_dad,  &&op_ldax, &&op_dcx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_rrc,
        /* 0x10 */ &&op_nop,  &&op_lxi,  &&op_stax, &&op_inx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_ral,
                   &&op_nop,  &&op_dad,  &&op_ldax, &&op_dcx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_rar,
        /* 0x20 */ &&op_nop,  &&op_lxi,  &&op_shld, &&op_inx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_daa,
                   &&op_nop,  &&op_dad,  &&op_lhld, &&op_dcx,  &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_cma,
        /* 0x30 */ &&op_nop,  &&op_lxis, &&op_sta,  &&op_inxs, &&op_inrm, &&op_dcrm, &&op_mvim, &&op_stc,
                   &&op_nop,  &&op_dads, &&op_lda,  &&op_dcxs, &&op_inr,  &&op_dcr,  &&op_mvi,  &&op_cmc,

        /* 0x40 */ &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
                   &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
        /* 0x50 */ &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
                   &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
        /* 0x60 */ &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
                   &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,
        /* 0x70 */ &&op_movmr,&&op_movmr,&&op_movmr,&&op_movmr,&&op_movmr,&&op_movmr,&&op_hlt,  &&op_movmr,
                   &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_mov,  &&op_movrm,&&op_mov,

        /* 0x80 */ &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
                   &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
        /* 0x90 */ &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
                   &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
        /* 0xA0 */ &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
                   &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
        /* 0xB0 */ &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,
                   &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alur, &&op_alum, &&op_alur,

        /* 0xC0 */ &&op_rcc,  &&op_pop,  &&op_jcc,  &&op_jmp,  &&op_ccc,  &&op_push, &&op_alui, &&op_rst,
                   &&op_rcc,  &&op_ret,  &&op_jcc,  &&op_jmp,  &&op_ccc,  &&op_call, &&op_alui, &&op_rst,
        /* 0xD0 */ &&op_rcc,  &&op_pop,  &&op_jcc,  &&op_out,  &&op_ccc,  &&op_push, &&op_alui, &&op_rst,
                   &&op_rcc,  &&op_ret,  &&op_jcc,  &&op_in,   &&op_ccc,  &&op_call, &&op_alui, &&op_rst,
        /* 0xE0 */ &&op_rcc,  &&op_pop,  &&op_jcc,  &&op_xthl, &&op_ccc,  &&op_push, &&op_alui, &&op_rst,
                   &&op_rcc,  &&op_pchl, &&op_jcc,  &&op_xchg, &&op_ccc,  &&op_call, &&op_alui, &&op_rst,
        /* 0xF0 */ &&op_rcc,  &&op_popp, &&op_jcc,  &&op_di,   &&op_ccc,  &&op_pushp,&&op_alui, &&op_rst,
                   &&op_rcc,  &&op_sphl, &&op_jcc,  &&op_ei,   &&op_ccc,  &&op_call, &&op_alui, &&op_rst,
    };

    int cycles = max_cycles;
    uint16_t pc = cpu->pc;
    uint32_t opcode = I8080_MEM_READ8(cpu, pc++);
    goto *jt[opcode];

next4:  cycles -= 4;  I8080_DISPATCH();
next5:  cycles -= 5;  I8080_DISPATCH();
next7:  cycles -= 7;  I8080_DISPATCH();
next10: cycles -= 10; I8080_DISPATCH();

op_nop:
    goto next4;

op_lxi: {
    uint16_t imm;
    I8080_IMM16(imm);
    cpu->rp[(opcode >> 4) & 3u] = imm;
    goto next10;
}

op_lxis:
    I8080_IMM16(cpu->sp);
    goto next10;

op_stax:
    I8080_MEM_WRITE8(cpu, cpu->rp[(opcode >> 4) & 1u], cpu->a);
    goto next7;

op_ldax:
    cpu->a = I8080_MEM_READ8(cpu, cpu->rp[(opcode >> 4) & 1u]);
    goto next7;

op_inx:
    cpu->rp[(opcode >> 4) & 3u]++;
    goto next5;

op_inxs:
    cpu->sp++;
    goto next5;

op_dcx:
    cpu->rp[(opcode >> 4) & 3u]--;
    goto next5;

op_dcxs:
    cpu->sp--;
    goto next5;

op_dad: {
    const uint32_t r = (uint32_t)cpu->hl + cpu->rp[(opcode >> 4) & 3u];
    cpu->hl = (uint16_t)r;
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | (r >> 16));
    goto next10;
}

op_dads: {
    const uint32_t r = (uint32_t)cpu->hl + cpu->sp;
    cpu->hl = (uint16_t)r;
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | (r >> 16));
    goto next10;
}

op_inr: {
    const uint32_t idx = ((opcode >> 3) & 7u) ^ 1u;
    const uint8_t old = cpu->r[idx];
    const uint8_t val = (uint8_t)(old + 1u);
    cpu->r[idx] = val;
    cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | ((old ^ val) & I8080_FLAG_AC));
    goto next5;
}

op_inrm: {
    const uint16_t hl = cpu->hl;
    const uint8_t old = I8080_MEM_READ8(cpu, hl);
    const uint8_t val = (uint8_t)(old + 1u);
    cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | ((old ^ val) & I8080_FLAG_AC));
    I8080_MEM_WRITE8(cpu, hl, val);
    goto next10;
}

op_dcr: {
    const uint32_t idx = ((opcode >> 3) & 7u) ^ 1u;
    const uint8_t old = cpu->r[idx];
    const uint8_t val = (uint8_t)(old - 1u);
    cpu->r[idx] = val;
    cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | (~(old ^ val) & I8080_FLAG_AC));
    goto next5;
}

op_dcrm: {
    const uint16_t hl = cpu->hl;
    const uint8_t old = I8080_MEM_READ8(cpu, hl);
    const uint8_t val = (uint8_t)(old - 1u);
    cpu->f = (uint8_t)((cpu->f & I8080_FLAG_CY) | i8080_szp[val] | (~(old ^ val) & I8080_FLAG_AC));
    I8080_MEM_WRITE8(cpu, hl, val);
    goto next10;
}

op_mvi:
    cpu->r[((opcode >> 3) & 7u) ^ 1u] = I8080_IMM8();
    goto next7;

op_mvim:
    I8080_MEM_WRITE8(cpu, cpu->hl, I8080_IMM8());
    goto next10;

op_rlc: {
    const uint8_t cy = cpu->a >> 7;
    cpu->a = (uint8_t)((cpu->a << 1) | cy);
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | cy);
    goto next4;
}

op_rrc: {
    const uint8_t cy = cpu->a & 1u;
    cpu->a = (uint8_t)((cpu->a >> 1) | (cy << 7));
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | cy);
    goto next4;
}

op_ral: {
    const uint8_t new_cy = cpu->a >> 7;
    cpu->a = (uint8_t)((cpu->a << 1) | (cpu->f & I8080_FLAG_CY));
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | new_cy);
    goto next4;
}

op_rar: {
    const uint8_t new_cy = cpu->a & 1u;
    cpu->a = (uint8_t)((cpu->a >> 1) | ((cpu->f & I8080_FLAG_CY) << 7));
    cpu->f = (uint8_t)((cpu->f & ~I8080_FLAG_CY) | new_cy);
    goto next4;
}

op_shld: {
    uint16_t addr;
    I8080_IMM16(addr);
    I8080_MEM_WRITE8(cpu, addr, cpu->l);
    I8080_MEM_WRITE8(cpu, (uint16_t)(addr + 1u), cpu->h);
    cycles -= 16;
    I8080_DISPATCH();
}

op_lhld: {
    uint16_t addr;
    I8080_IMM16(addr);
    cpu->l = I8080_MEM_READ8(cpu, addr);
    cpu->h = I8080_MEM_READ8(cpu, (uint16_t)(addr + 1u));
    cycles -= 16;
    I8080_DISPATCH();
}

op_daa: i8080_DAA(cpu); goto next4;
op_cma: cpu->a = (uint8_t)~cpu->a; goto next4;
op_stc: cpu->f |= I8080_FLAG_CY; goto next4;
op_cmc: cpu->f ^= I8080_FLAG_CY; goto next4;

op_sta: {
    uint16_t addr;
    I8080_IMM16(addr);
    I8080_MEM_WRITE8(cpu, addr, cpu->a);
    cycles -= 13;
    I8080_DISPATCH();
}

op_lda: {
    uint16_t addr;
    I8080_IMM16(addr);
    cpu->a = I8080_MEM_READ8(cpu, addr);
    cycles -= 13;
    I8080_DISPATCH();
}

op_mov:
    cpu->r[((opcode >> 3) & 7u) ^ 1u] = cpu->r[(opcode & 7u) ^ 1u];
    goto next5;

op_movrm:
    cpu->r[((opcode >> 3) & 7u) ^ 1u] = I8080_MEM_READ8(cpu, cpu->hl);
    goto next7;

op_movmr:
    I8080_MEM_WRITE8(cpu, cpu->hl, cpu->r[(opcode & 7u) ^ 1u]);
    goto next7;

op_hlt:
    cpu->halted = 1;
    cycles -= 7;
    goto done;

op_alur:
    i8080_alu(cpu, (opcode >> 3) & 7u, cpu->r[(opcode & 7u) ^ 1u]);
    goto next4;

op_alum:
    i8080_alu(cpu, (opcode >> 3) & 7u, I8080_MEM_READ8(cpu, cpu->hl));
    goto next7;

op_alui:
    i8080_alu(cpu, (opcode >> 3) & 7u, I8080_IMM8());
    goto next7;

op_rcc:
    if (i8080_cond(cpu, opcode)) {
        pc = i8080_pop16(cpu);
        cycles -= 11;
        I8080_DISPATCH();
    }
    goto next5;

op_ret:
    pc = i8080_pop16(cpu);
    goto next10;

op_jcc: {
    uint16_t addr;
    I8080_IMM16(addr);
    if (i8080_cond(cpu, opcode)) pc = addr;
    goto next10;
}

op_jmp:
    I8080_IMM16(pc);
    goto next10;

op_ccc: {
    uint16_t addr;
    I8080_IMM16(addr);
    if (i8080_cond(cpu, opcode)) {
        i8080_push16(cpu, pc);
        pc = addr;
        cycles -= 17;
        I8080_DISPATCH();
    }
    cycles -= 11;
    I8080_DISPATCH();
}

op_call: {
    uint16_t addr;
    I8080_IMM16(addr);
    i8080_push16(cpu, pc);
    pc = addr;
    cycles -= 17;
    I8080_DISPATCH();
}

op_push:
    i8080_push16(cpu, cpu->rp[(opcode >> 4) & 3u]);
    cycles -= 11;
    I8080_DISPATCH();

op_pushp:
    i8080_push16(cpu, (uint16_t)(((uint16_t)cpu->a << 8) | cpu->f | I8080_FLAG_1));
    cycles -= 11;
    I8080_DISPATCH();

op_pop:
    cpu->rp[(opcode >> 4) & 3u] = i8080_pop16(cpu);
    goto next10;

op_popp: {
    const uint16_t psw = i8080_pop16(cpu);
    cpu->a = (uint8_t)(psw >> 8);
    cpu->f = (uint8_t)((psw & I8080_FLAG_MASK) | I8080_FLAG_1);
    goto next10;
}

op_rst:
    i8080_push16(cpu, pc);
    pc = (uint16_t)(opcode & 0x38u);
    cycles -= 11;
    I8080_DISPATCH();

op_out: {
    const uint8_t port = I8080_IMM8();
    cpu->pc = pc;
    I8080_IO_WRITE8(cpu, port, cpu->a);
    cycles -= 10;
    if (cpu->halted) goto done;
    I8080_DISPATCH();
}

op_in: {
    const uint8_t port = I8080_IMM8();
    cpu->pc = pc;
    cpu->a = I8080_IO_READ8(cpu, port);
    cycles -= 10;
    if (cpu->halted) goto done;
    I8080_DISPATCH();
}

op_xthl: {
    const uint16_t sp = cpu->sp;
    const uint8_t lo = I8080_MEM_READ8(cpu, sp);
    const uint8_t hi = I8080_MEM_READ8(cpu, (uint16_t)(sp + 1u));
    I8080_MEM_WRITE8(cpu, sp, cpu->l);
    I8080_MEM_WRITE8(cpu, (uint16_t)(sp + 1u), cpu->h);
    cpu->l = lo;
    cpu->h = hi;
    cycles -= 18;
    I8080_DISPATCH();
}

op_pchl: pc = cpu->hl; goto next5;
op_xchg: { const uint16_t tmp = cpu->hl; cpu->hl = cpu->de; cpu->de = tmp; goto next4; }
op_di:   cpu->interrupt_enabled = 0; goto next4;
op_sphl: cpu->sp = cpu->hl; goto next5;
op_ei:   cpu->interrupt_enabled = 1; goto next4;

done:
    cpu->pc = pc;
    {
        const int ran = max_cycles - cycles;
        cpu->cycles += (I8080_CYCLES_T)ran;
        return ran;
    }
}

#undef I8080_IMM8
#undef I8080_IMM16
#undef I8080_DISPATCH

#endif
