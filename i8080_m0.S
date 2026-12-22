/*
 * Intel 8080 CPU core in ARM Cortex-M0 / M0+ (ARMv6-M Thumb-1) assembly.
 *
 * Build modes:
 *   Default               - 4 KB page-table MMU (rd_page[16]/wr_page[16] + MMIO)
 *   -DI8080_M0_FLAT_RAM   - Flat 64 KB RAM using cpu->rd_page[0] (fastest, no MMIO)
 *
 * Register allocation inside i8080_m0_run:
 *   r0..r3  scratch (and AAPCS arguments for MMIO/IO callbacks)
 *   r4      i8080_m0_t *cpu
 *   r5      guest PC (0..0xFFFF)
 *   r6      countdown cycles (exits when <= 0)
 *   r7      &i8080_m0_jt[0] (256-entry direct jump table)
 *   r8      &cpu->rd_page[0] (MMU mode only)
 *   r9      &cpu->wr_page[0] (MMU mode only)
 *   r10     cached rd_page[pc >> 12] (MMU mode) or flat 64 KB RAM base
 *   r11     &i8080_m0_szp[0] (256-byte S|Z|P|0x02 LUT)
 *   r12     scratch (ip)
 *   [sp]    saved max_cycles
 */

    .syntax unified
    .cpu cortex-m0plus
    .thumb

    .equ OFF_BC,      0
    .equ OFF_DE,      2
    .equ OFF_HL,      4
    .equ OFF_L,       4
    .equ OFF_H,       5
    .equ OFF_A,       6
    .equ OFF_F,       7
    .equ OFF_SP,      8
    .equ OFF_PC,      10
    .equ OFF_IE,      12
    .equ OFF_HALTED,  13
    .equ OFF_CYCLES,  16
    .equ OFF_RD_PAGE, 20
    .equ OFF_WR_PAGE, 84

    .macro RELOAD_PC
#ifndef I8080_M0_FLAT_RAM
    bl      reload_pc_base
#endif
    .endm

    .text
    .align 2
    .global i8080_m0_run
    .thumb_func
    .type i8080_m0_run, %function
i8080_m0_run:
    ldrb    r2, [r0, #OFF_HALTED]
    cmp     r2, #0
    bne     .Lret_zero
    cmp     r1, #0
    ble     .Lret_zero

    push    {r1, r4, r5, r6, r7, lr}
    mov     r4, r8
    mov     r5, r9
    mov     r6, r10
    mov     r7, r11
    push    {r4, r5, r6, r7}

    movs    r4, r0              /* r4 = cpu */
    ldrh    r5, [r4, #OFF_PC]   /* r5 = pc */
    movs    r6, r1              /* r6 = cycles countdown */
    ldr     r7, .Ljt_addr       /* r7 = jt[256] */

    ldr     r2, .Lszp_addr
    mov     r11, r2             /* r11 = &i8080_m0_szp[0] */

#ifdef I8080_M0_FLAT_RAM
    ldr     r2, [r4, #OFF_RD_PAGE]
    mov     r10, r2             /* r10 = flat 64 KB RAM base */
#else
    movs    r2, r4
    adds    r2, r2, #OFF_RD_PAGE
    mov     r8, r2              /* r8 = &cpu->rd_page[0] */
    movs    r2, r4
    adds    r2, r2, #OFF_WR_PAGE
    mov     r9, r2              /* r9 = &cpu->wr_page[0] */

    /* Load initial pc_base = rd_page[pc >> 12] */
    lsrs    r1, r5, #12
    lsls    r1, r1, #2
    mov     r2, r8
    ldr     r2, [r2, r1]
    mov     r10, r2
#endif

    b       fetch

.Lret_zero:
    movs    r0, #0
    bx      lr

/* ----------------------------------------------------------------
 * Shared fetch + dispatch loop and hot cycle tails
 * ---------------------------------------------------------------- */

next10:
    subs    r6, r6, #10
next_bgt:
    bgt     fetch
    b       done

next7:
    subs    r6, r6, #7
    bgt     fetch
    b       done

next5:
    subs    r6, r6, #5
    bgt     fetch
    b       done

next4:
    subs    r6, r6, #4
    ble     done

fetch:
#ifdef I8080_M0_FLAT_RAM
    mov     r1, r10
    ldrb    r0, [r1, r5]
    adds    r5, r5, #1
    uxth    r5, r5
    lsls    r1, r0, #2
    ldr     r1, [r7, r1]
    mov     pc, r1
#else
    mov     r1, r10
    cmp     r1, #0
    beq     fetch_mmio
    ldrb    r0, [r1, r5]
    adds    r5, r5, #1
    lsls    r2, r5, #20
    beq     fetch_refill
dispatch:
    lsls    r1, r0, #2
    ldr     r1, [r7, r1]
    mov     pc, r1

fetch_refill:
    uxth    r5, r5
    lsrs    r1, r5, #12
    lsls    r1, r1, #2
    mov     r2, r8
    ldr     r2, [r2, r1]
    mov     r10, r2
    b       dispatch

fetch_mmio:
    movs    r1, r5
    movs    r0, r4
    strh    r5, [r4, #OFF_PC]
    bl      i8080_mmio_read8
    adds    r5, r5, #1
    uxth    r5, r5
    lsrs    r1, r5, #12
    lsls    r1, r1, #2
    mov     r2, r8
    ldr     r2, [r2, r1]
    mov     r10, r2
    b       dispatch
#endif

done:
    strh    r5, [r4, #OFF_PC]
    pop     {r0, r1, r2, r3}
    mov     r8, r0
    mov     r9, r1
    mov     r10, r2
    mov     r11, r3
    pop     {r1}                /* saved max_cycles */
    subs    r0, r1, r6          /* ran = max_cycles - cycles */
    ldr     r2, [r4, #OFF_CYCLES]
    adds    r2, r2, r0
    str     r2, [r4, #OFF_CYCLES]
    pop     {r4, r5, r6, r7, pc}

/* ----------------------------------------------------------------
 * Internal helpers (preserve r3, r4-r11)
 * ---------------------------------------------------------------- */

#ifdef I8080_M0_FLAT_RAM

mem_read:
    mov     r1, r10
    ldrb    r0, [r1, r0]
    bx      lr

mem_write:
    mov     r2, r10
    strb    r1, [r2, r0]
    bx      lr

fetch_imm8:
    mov     r1, r10
    ldrb    r0, [r1, r5]
    adds    r5, r5, #1
    uxth    r5, r5
    bx      lr

fetch_imm16:
    mov     r1, r10
    ldrb    r0, [r1, r5]
    adds    r2, r5, #1
    uxth    r2, r2
    ldrb    r1, [r1, r2]
    adds    r5, r2, #1
    uxth    r5, r5
    lsls    r1, r1, #8
    orrs    r0, r1
    bx      lr

push16:
    mov     r12, r0
    ldrh    r1, [r4, #OFF_SP]
    subs    r1, r1, #1
    uxth    r1, r1
    mov     r2, r10
    lsrs    r0, r0, #8
    strb    r0, [r2, r1]
    subs    r1, r1, #1
    uxth    r1, r1
    strh    r1, [r4, #OFF_SP]
    mov     r0, r12
    strb    r0, [r2, r1]
    bx      lr

pop16:
    mov     r2, r10
    ldrh    r1, [r4, #OFF_SP]
    ldrb    r0, [r2, r1]
    adds    r1, r1, #1
    uxth    r1, r1
    ldrb    r2, [r2, r1]
    adds    r1, r1, #1
    uxth    r1, r1
    strh    r1, [r4, #OFF_SP]
    lsls    r2, r2, #8
    orrs    r0, r2
    bx      lr

#else

/* Reload r10 = rd_page[pc >> 12], then return via lr */
reload_pc_base:
    lsrs    r1, r5, #12
    lsls    r1, r1, #2
    mov     r2, r8
    ldr     r2, [r2, r1]
    mov     r10, r2
    bx      lr

/* Read byte at 16-bit addr r0 -> r0. Preserves r3, r4-r11. */
mem_read:
    lsrs    r1, r0, #12
    lsls    r1, r1, #2
    mov     r2, r8
    ldr     r2, [r2, r1]
    cmp     r2, #0
    beq     mem_read_mmio
    ldrb    r0, [r2, r0]
    bx      lr
mem_read_mmio:
    push    {r3, lr}
    movs    r1, r0
    movs    r0, r4
    strh    r5, [r4, #OFF_PC]
    bl      i8080_mmio_read8
    pop     {r3, pc}

/* Write byte r1 to 16-bit addr r0. Preserves r3, r4-r11. */
mem_write:
    mov     r12, r1
    lsrs    r1, r0, #12
    lsls    r1, r1, #2
    mov     r2, r9
    ldr     r2, [r2, r1]
    cmp     r2, #0
    beq     mem_write_mmio
    mov     r1, r12
    strb    r1, [r2, r0]
    bx      lr
mem_write_mmio:
    push    {r3, lr}
    mov     r2, r12
    movs    r1, r0
    movs    r0, r4
    strh    r5, [r4, #OFF_PC]
    bl      i8080_mmio_write8
    pop     {r3, pc}

/* Fetch 8-bit immediate at pc++ -> r0. Preserves r3, r4-r11. */
fetch_imm8:
    mov     r1, r10
    cmp     r1, #0
    beq     fetch_imm8_mmio
    ldrb    r0, [r1, r5]
    adds    r5, r5, #1
    lsls    r2, r5, #20
    beq     fetch_imm8_refill
    bx      lr
fetch_imm8_refill:
    uxth    r5, r5
    b       reload_pc_base
fetch_imm8_mmio:
    push    {r3, lr}
    movs    r1, r5
    movs    r0, r4
    strh    r5, [r4, #OFF_PC]
    bl      i8080_mmio_read8
    adds    r5, r5, #1
    uxth    r5, r5
    bl      reload_pc_base
    pop     {r3, pc}

/* Fetch 16-bit immediate at pc (pc += 2) -> r0. Preserves r3, r4-r11. */
fetch_imm16:
    mov     r1, r10
    cmp     r1, #0
    beq     fetch_imm16_slow
    adds    r2, r5, #1
    lsls    r0, r2, #20
    beq     fetch_imm16_slow    /* straddles 4 KB boundary */
    ldrb    r0, [r1, r5]        /* lo */
    ldrb    r1, [r1, r2]        /* hi */
    adds    r5, r2, #1
    lsls    r1, r1, #8
    orrs    r0, r1
    lsls    r2, r5, #20
    beq     fetch_imm8_refill   /* ended on 4 KB boundary */
    bx      lr
fetch_imm16_slow:
    push    {r3, lr}
    bl      fetch_imm8
    movs    r3, r0              /* lo */
    bl      fetch_imm8          /* hi */
    lsls    r0, r0, #8
    orrs    r0, r3
    pop     {r3, pc}

/* Push 16-bit value r0 onto stack. Preserves r3, r4-r11. */
push16:
    ldrh    r1, [r4, #OFF_SP]
    subs    r1, r1, #2
    uxth    r1, r1
    adds    r2, r1, #1
    lsls    r2, r2, #20
    beq     push16_slow         /* sp == 0x?001 -> straddles 4 KB page */
    lsrs    r2, r1, #12
    lsls    r2, r2, #2
    mov     r12, r0
    mov     r0, r9
    ldr     r2, [r0, r2]        /* wr_page[sp >> 12] */
    mov     r0, r12
    cmp     r2, #0
    beq     push16_slow
    strh    r1, [r4, #OFF_SP]
    strb    r0, [r2, r1]        /* lo at sp-2 */
    adds    r1, r1, #1
    lsrs    r0, r0, #8
    strb    r0, [r2, r1]        /* hi at sp-1 */
    bx      lr
push16_slow:
    push    {r3, lr}
    movs    r3, r0              /* save value */
    ldrh    r0, [r4, #OFF_SP]
    subs    r0, r0, #1
    uxth    r0, r0
    lsrs    r1, r3, #8          /* hi */
    bl      mem_write
    ldrh    r0, [r4, #OFF_SP]
    subs    r0, r0, #2
    uxth    r0, r0
    strh    r0, [r4, #OFF_SP]
    uxtb    r1, r3              /* lo */
    bl      mem_write
    pop     {r3, pc}

/* Pop 16-bit value from stack -> r0. Preserves r3, r4-r11. */
pop16:
    ldrh    r1, [r4, #OFF_SP]
    adds    r2, r1, #1
    lsls    r0, r2, #20
    beq     pop16_slow          /* sp == 0x?FFF -> crosses 4 KB page */
    lsrs    r0, r1, #12
    lsls    r0, r0, #2
    mov     r12, r2
    mov     r2, r8
    ldr     r2, [r2, r0]        /* rd_page[sp >> 12] */
    cmp     r2, #0
    beq     pop16_slow
    ldrb    r0, [r2, r1]        /* lo */
    mov     r1, r12             /* sp + 1 */
    ldrb    r2, [r2, r1]        /* hi */
    adds    r1, r1, #1
    uxth    r1, r1
    strh    r1, [r4, #OFF_SP]
    lsls    r2, r2, #8
    orrs    r0, r2
    bx      lr
pop16_slow:
    push    {r3, lr}
    ldrh    r0, [r4, #OFF_SP]
    bl      mem_read
    movs    r3, r0              /* lo */
    ldrh    r0, [r4, #OFF_SP]
    adds    r0, r0, #1
    uxth    r0, r0
    bl      mem_read            /* hi */
    ldrh    r1, [r4, #OFF_SP]
    adds    r1, r1, #2
    uxth    r1, r1
    strh    r1, [r4, #OFF_SP]
    lsls    r0, r0, #8
    orrs    r0, r3
    pop     {r3, pc}

#endif

/* Evaluate 8080 condition in opcode r3 -> Z=0 if taken, Z=1 if not taken.
 * Preserves r0, r3, r4-r11. Clobbers r1, r2. */
check_cond:
    lsrs    r1, r3, #4
    movs    r2, #3
    ands    r1, r2
    ldr     r2, .Lcond_addr
    ldrb    r1, [r2, r1]        /* flag bit mask */
    ldrb    r2, [r4, #OFF_F]
    ands    r1, r2              /* non-zero if flag set */
    subs    r2, r1, #1
    sbcs    r1, r1, r2          /* r1 = (flag != 0) ? 1 : 0 */
    lsrs    r2, r3, #3
    mov     r12, r1
    movs    r1, #1
    ands    r2, r1              /* expected bit */
    mov     r1, r12
    eors    r1, r2              /* 0 if match, 1 if mismatch */
    subs    r1, r1, #1          /* 0 if mismatch (Z=1), -1 if match (Z=0) */
    bx      lr

    .align 2
.Ljt_addr:
    .word   i8080_m0_jt
.Lszp_addr:
    .word   i8080_m0_szp
.Lcond_addr:
    .word   i8080_m0_cond_mask

/* ----------------------------------------------------------------
 * Opcode handlers
 * On entry: r0 = opcode (0..255)
 * ---------------------------------------------------------------- */

op_nop:
    b       next4

/* ---- 16-bit loads, inc, dec, add ---- */

op_lxi:
    lsrs    r3, r0, #4
    movs    r1, #3
    ands    r3, r1
    lsls    r3, r3, #1          /* rp byte offset: 0, 2, 4 */
    bl      fetch_imm16
    strh    r0, [r4, r3]
    b       next10

op_lxis:
    bl      fetch_imm16
    strh    r0, [r4, #OFF_SP]
    b       next10

op_stax:
    lsrs    r0, r0, #4
    movs    r1, #1
    ands    r0, r1
    lsls    r0, r0, #1          /* 0=BC, 2=DE */
    ldrh    r0, [r4, r0]
    ldrb    r1, [r4, #OFF_A]
    bl      mem_write
    b       next7

op_ldax:
    lsrs    r0, r0, #4
    movs    r1, #1
    ands    r0, r1
    lsls    r0, r0, #1
    ldrh    r0, [r4, r0]
    bl      mem_read
    strb    r0, [r4, #OFF_A]
    b       next7

op_inx:
    lsrs    r0, r0, #4
    movs    r1, #3
    ands    r0, r1
    lsls    r0, r0, #1
    ldrh    r1, [r4, r0]
    adds    r1, r1, #1
    strh    r1, [r4, r0]
    b       next5

op_inxs:
    ldrh    r1, [r4, #OFF_SP]
    adds    r1, r1, #1
    strh    r1, [r4, #OFF_SP]
    b       next5

op_dcx:
    lsrs    r0, r0, #4
    movs    r1, #3
    ands    r0, r1
    lsls    r0, r0, #1
    ldrh    r1, [r4, r0]
    subs    r1, r1, #1
    strh    r1, [r4, r0]
    b       next5

op_dcxs:
    ldrh    r1, [r4, #OFF_SP]
    subs    r1, r1, #1
    strh    r1, [r4, #OFF_SP]
    b       next5

op_dad:
    lsrs    r0, r0, #4
    movs    r1, #3
    ands    r0, r1
    lsls    r0, r0, #1
    ldrh    r1, [r4, r0]
    b       .Ldad_common

op_dads:
    ldrh    r1, [r4, #OFF_SP]
.Ldad_common:
    ldrh    r0, [r4, #OFF_HL]
    adds    r0, r0, r1
    strh    r0, [r4, #OFF_HL]
    lsrs    r0, r0, #16         /* new CY */
    ldrb    r2, [r4, #OFF_F]
    movs    r1, #1
    bics    r2, r1
    orrs    r2, r0
    strb    r2, [r4, #OFF_F]
    b       next10

/* ---- 8-bit INR, DCR, MVI ---- */

op_inr:
    lsrs    r0, r0, #3
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1              /* r index */
    ldrb    r1, [r4, r0]        /* old */
    adds    r2, r1, #1
    uxtb    r2, r2              /* val */
    strb    r2, [r4, r0]
    eors    r1, r2              /* old ^ val */
    movs    r0, #0x10
    ands    r1, r0              /* AC */
    mov     r3, r11
    ldrb    r3, [r3, r2]        /* szp[val] */
    orrs    r1, r3
    ldrb    r0, [r4, #OFF_F]
    movs    r2, #1
    ands    r0, r2              /* keep CY */
    orrs    r0, r1
    strb    r0, [r4, #OFF_F]
    b       next5

op_inrm:
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r3, r0              /* old */
    adds    r1, r3, #1
    uxtb    r1, r1              /* val */
    eors    r3, r1              /* old ^ val */
    movs    r0, #0x10
    ands    r3, r0              /* AC */
    mov     r2, r11
    ldrb    r2, [r2, r1]        /* szp[val] */
    orrs    r3, r2
    ldrb    r0, [r4, #OFF_F]
    movs    r2, #1
    ands    r0, r2
    orrs    r0, r3
    strb    r0, [r4, #OFF_F]
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_write
    b       next10

op_dcr:
    lsrs    r0, r0, #3
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]        /* old */
    subs    r2, r1, #1
    uxtb    r2, r2              /* val */
    strb    r2, [r4, r0]
    eors    r1, r2              /* old ^ val */
    movs    r0, #0x10
    bics    r0, r1              /* AC = ~(old ^ val) & 0x10 */
    mov     r3, r11
    ldrb    r3, [r3, r2]
    orrs    r0, r3
    ldrb    r1, [r4, #OFF_F]
    movs    r2, #1
    ands    r1, r2
    orrs    r0, r1
    strb    r0, [r4, #OFF_F]
    b       next5

op_dcrm:
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r3, r0              /* old */
    subs    r1, r3, #1
    uxtb    r1, r1              /* val */
    eors    r3, r1
    movs    r0, #0x10
    bics    r0, r3
    mov     r2, r11
    ldrb    r2, [r2, r1]
    orrs    r0, r2
    ldrb    r3, [r4, #OFF_F]
    movs    r2, #1
    ands    r3, r2
    orrs    r0, r3
    strb    r0, [r4, #OFF_F]
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_write
    b       next10

op_mvi:
    lsrs    r3, r0, #3
    movs    r1, #7
    ands    r3, r1
    movs    r1, #1
    eors    r3, r1
    bl      fetch_imm8
    strb    r0, [r4, r3]
    b       next7

op_mvim:
    bl      fetch_imm8
    movs    r1, r0
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_write
    b       next10

/* ---- Rotates, DAA, CMA, STC, CMC, direct memory ---- */

op_rlc:
    ldrb    r0, [r4, #OFF_A]
    lsrs    r1, r0, #7          /* cy */
    lsls    r0, r0, #1
    orrs    r0, r1
    strb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    movs    r3, #1
    bics    r2, r3
    orrs    r2, r1
    strb    r2, [r4, #OFF_F]
    b       next4

op_rrc:
    ldrb    r0, [r4, #OFF_A]
    movs    r3, #1
    movs    r1, r0
    ands    r1, r3              /* cy */
    lsrs    r0, r0, #1
    lsls    r2, r1, #7
    orrs    r0, r2
    strb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    bics    r2, r3
    orrs    r2, r1
    strb    r2, [r4, #OFF_F]
    b       next4

op_ral:
    ldrb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    movs    r3, #1
    movs    r1, r2
    ands    r1, r3              /* old cy */
    bics    r2, r3
    lsrs    r3, r0, #7          /* new cy */
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    lsls    r0, r0, #1
    orrs    r0, r1
    strb    r0, [r4, #OFF_A]
    b       next4

op_rar:
    ldrb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    movs    r3, #1
    movs    r1, r2
    ands    r1, r3              /* old cy */
    bics    r2, r3
    ands    r3, r0              /* new cy */
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    lsrs    r0, r0, #1
    lsls    r1, r1, #7
    orrs    r0, r1
    strb    r0, [r4, #OFF_A]
    b       next4

op_daa:
    ldrb    r0, [r4, #OFF_A]    /* a */
    ldrb    r1, [r4, #OFF_F]    /* f */
    movs    r2, #0              /* da */
    movs    r3, #0x0f
    ands    r3, r0
    cmp     r3, #9
    bhi     .Ldaa_lo
    movs    r3, #0x10
    tst     r1, r3
    beq     .Ldaa_hi_chk
.Ldaa_lo:
    movs    r2, #0x06
.Ldaa_hi_chk:
    movs    r3, #1
    ands    r1, r3              /* cy = f & 1 */
    bne     .Ldaa_hi
    cmp     r0, #0x99
    bls     .Ldaa_done
.Ldaa_hi:
    movs    r3, #0x60
    orrs    r2, r3
    movs    r1, #1              /* cy = 1 */
.Ldaa_done:
    adds    r3, r0, r2
    uxtb    r3, r3              /* r */
    strb    r3, [r4, #OFF_A]
    eors    r0, r2
    eors    r0, r3
    movs    r2, #0x10
    ands    r0, r2              /* AC */
    mov     r2, r11
    ldrb    r2, [r2, r3]        /* szp[r] */
    orrs    r0, r2
    orrs    r0, r1              /* | cy */
    strb    r0, [r4, #OFF_F]
    b       next4

op_cma:
    ldrb    r0, [r4, #OFF_A]
    mvns    r0, r0
    strb    r0, [r4, #OFF_A]
    b       next4

op_stc:
    ldrb    r0, [r4, #OFF_F]
    movs    r1, #1
    orrs    r0, r1
    strb    r0, [r4, #OFF_F]
    b       next4

op_cmc:
    ldrb    r0, [r4, #OFF_F]
    movs    r1, #1
    eors    r0, r1
    strb    r0, [r4, #OFF_F]
    b       next4

op_shld:
    bl      fetch_imm16
    movs    r3, r0
    ldrb    r1, [r4, #OFF_L]
    bl      mem_write
    adds    r0, r3, #1
    uxth    r0, r0
    ldrb    r1, [r4, #OFF_H]
    bl      mem_write
    subs    r6, r6, #16
    b       next_bgt

op_lhld:
    bl      fetch_imm16
    movs    r3, r0
    bl      mem_read
    strb    r0, [r4, #OFF_L]
    adds    r0, r3, #1
    uxth    r0, r0
    bl      mem_read
    strb    r0, [r4, #OFF_H]
    subs    r6, r6, #16
    b       next_bgt

op_sta:
    bl      fetch_imm16
    ldrb    r1, [r4, #OFF_A]
    bl      mem_write
    subs    r6, r6, #13
    b       next_bgt

op_lda:
    bl      fetch_imm16
    bl      mem_read
    strb    r0, [r4, #OFF_A]
    subs    r6, r6, #13
    b       next_bgt

/* ---- 0x40..0x7F: MOV and HLT ---- */

op_mov:
    movs    r1, #7
    movs    r2, r1
    ands    r1, r0              /* src */
    lsrs    r0, r0, #3
    ands    r2, r0              /* dst */
    movs    r0, #1
    eors    r1, r0
    ldrb    r3, [r4, r1]
    eors    r2, r0
    strb    r3, [r4, r2]
    b       next5

op_movrm:
    lsrs    r3, r0, #3
    movs    r1, #7
    ands    r3, r1
    movs    r1, #1
    eors    r3, r1
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    strb    r0, [r4, r3]
    b       next7

op_movmr:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_write
    b       next7

op_hlt:
    movs    r0, #1
    strb    r0, [r4, #OFF_HALTED]
    subs    r6, r6, #7
    b       done

/* ---- 0x80..0xBF & immediates: direct ALU handlers (no sub-switch!) ---- */

/* Helper macro-like pattern: _m and _i subtract 3 cycles and join _r core */

op_add_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_add
op_adi:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_add
op_add_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_add:
    ldrb    r0, [r4, #OFF_A]
    adds    r3, r0, r1
    eors    r0, r1
    uxtb    r1, r3
    strb    r1, [r4, #OFF_A]
    eors    r0, r1
    movs    r2, #0x10
    ands    r0, r2
    mov     r2, r11
    ldrb    r2, [r2, r1]
    orrs    r0, r2
    lsrs    r3, r3, #8
    orrs    r0, r3
    strb    r0, [r4, #OFF_F]
    b       next4

op_adc_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_adc
op_aci:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_adc
op_adc_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_adc:
    ldrb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    movs    r3, #1
    ands    r2, r3              /* cy */
    adds    r3, r0, r1
    adds    r3, r3, r2          /* r = a + val + cy */
    eors    r0, r1
    uxtb    r1, r3
    strb    r1, [r4, #OFF_A]
    eors    r0, r1
    movs    r2, #0x10
    ands    r0, r2
    mov     r2, r11
    ldrb    r2, [r2, r1]
    orrs    r0, r2
    lsrs    r3, r3, #8
    orrs    r0, r3
    strb    r0, [r4, #OFF_F]
    b       next4

op_sub_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_sub
op_sui:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_sub
op_sub_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_sub:
    ldrb    r0, [r4, #OFF_A]
    subs    r3, r0, r1
    eors    r0, r1
    uxtb    r1, r3
    strb    r1, [r4, #OFF_A]
    eors    r0, r1
    movs    r2, #0x10
    bics    r2, r0
    mov     r0, r11
    ldrb    r0, [r0, r1]
    orrs    r2, r0
    lsrs    r3, r3, #31
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    b       next4

op_sbb_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_sbb
op_sbi:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_sbb
op_sbb_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_sbb:
    ldrb    r0, [r4, #OFF_A]
    ldrb    r2, [r4, #OFF_F]
    movs    r3, #1
    ands    r2, r3
    subs    r3, r0, r1
    subs    r3, r3, r2          /* r = a - val - cy */
    eors    r0, r1
    uxtb    r1, r3
    strb    r1, [r4, #OFF_A]
    eors    r0, r1
    movs    r2, #0x10
    bics    r2, r0
    mov     r0, r11
    ldrb    r0, [r0, r1]
    orrs    r2, r0
    lsrs    r3, r3, #31
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    b       next4

op_ana_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_ana
op_ani:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_ana
op_ana_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_ana:
    ldrb    r0, [r4, #OFF_A]
    movs    r2, r0
    orrs    r2, r1
    lsls    r2, r2, #1
    movs    r3, #0x10
    ands    r2, r3              /* AC = ((a | val) << 1) & 0x10 */
    ands    r0, r1
    strb    r0, [r4, #OFF_A]
    mov     r3, r11
    ldrb    r3, [r3, r0]
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    b       next4

op_xra_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_xra
op_xri:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_xra
op_xra_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_xra:
    ldrb    r0, [r4, #OFF_A]
    eors    r0, r1
    strb    r0, [r4, #OFF_A]
    mov     r3, r11
    ldrb    r0, [r3, r0]
    strb    r0, [r4, #OFF_F]
    b       next4

op_ora_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_ora
op_ori:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_ora
op_ora_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_ora:
    ldrb    r0, [r4, #OFF_A]
    orrs    r0, r1
    strb    r0, [r4, #OFF_A]
    mov     r3, r11
    ldrb    r0, [r3, r0]
    strb    r0, [r4, #OFF_F]
    b       next4

op_cmp_m:
    subs    r6, r6, #3
    ldrh    r0, [r4, #OFF_HL]
    bl      mem_read
    movs    r1, r0
    b       .Lalu_cmp
op_cpi:
    subs    r6, r6, #3
    bl      fetch_imm8
    movs    r1, r0
    b       .Lalu_cmp
op_cmp_r:
    movs    r1, #7
    ands    r0, r1
    movs    r1, #1
    eors    r0, r1
    ldrb    r1, [r4, r0]
.Lalu_cmp:
    ldrb    r0, [r4, #OFF_A]
    subs    r3, r0, r1
    eors    r0, r1
    uxtb    r1, r3
    eors    r0, r1
    movs    r2, #0x10
    bics    r2, r0
    mov     r0, r11
    ldrb    r0, [r0, r1]
    orrs    r2, r0
    lsrs    r3, r3, #31
    orrs    r2, r3
    strb    r2, [r4, #OFF_F]
    b       next4

/* ---- 0xC0..0xFF: Control flow, stack, I/O ---- */

op_rcc:
    movs    r3, r0
    bl      check_cond
    bne     .Lrcc_taken
    b       next5
.Lrcc_taken:
    bl      pop16
    movs    r5, r0
    RELOAD_PC
    subs    r6, r6, #11
    b       next_bgt

op_ret:
    bl      pop16
    movs    r5, r0
    RELOAD_PC
    b       next10

op_jcc:
    movs    r3, r0
    bl      fetch_imm16
    bl      check_cond
    bne     .Ljcc_taken
    b       next10
.Ljcc_taken:
    movs    r5, r0
    RELOAD_PC
    b       next10

op_jmp:
    bl      fetch_imm16
    movs    r5, r0
    RELOAD_PC
    b       next10

op_ccc:
    movs    r3, r0
    bl      fetch_imm16
    bl      check_cond
    beq     .Lccc_not_taken
    movs    r3, r0              /* target addr */
    movs    r0, r5              /* return pc */
    bl      push16
    movs    r5, r3
    RELOAD_PC
    subs    r6, r6, #17
    b       next_bgt
.Lccc_not_taken:
    subs    r6, r6, #11
    b       next_bgt

op_call:
    bl      fetch_imm16
    movs    r3, r0
    movs    r0, r5
    bl      push16
    movs    r5, r3
    RELOAD_PC
    subs    r6, r6, #17
    b       next_bgt

op_push:
    lsrs    r0, r0, #4
    movs    r1, #3
    ands    r0, r1
    lsls    r0, r0, #1
    ldrh    r0, [r4, r0]
    bl      push16
    subs    r6, r6, #11
    b       next_bgt

op_pushp:
    ldrb    r0, [r4, #OFF_A]
    ldrb    r1, [r4, #OFF_F]
    movs    r2, #2
    orrs    r1, r2
    lsls    r0, r0, #8
    orrs    r0, r1
    bl      push16
    subs    r6, r6, #11
    b       next_bgt

op_pop:
    lsrs    r3, r0, #4
    movs    r1, #3
    ands    r3, r1
    lsls    r3, r3, #1
    bl      pop16
    strh    r0, [r4, r3]
    b       next10

op_popp:
    bl      pop16
    lsrs    r1, r0, #8
    strb    r1, [r4, #OFF_A]
    movs    r1, #0xD5
    ands    r0, r1
    movs    r1, #2
    orrs    r0, r1
    strb    r0, [r4, #OFF_F]
    b       next10

op_rst:
    movs    r3, #0x38
    ands    r3, r0              /* vector */
    movs    r0, r5
    bl      push16
    movs    r5, r3
    RELOAD_PC
    subs    r6, r6, #11
    b       next_bgt

op_out:
    bl      fetch_imm8
    movs    r1, r0              /* port */
    movs    r0, r4              /* cpu */
    ldrb    r2, [r4, #OFF_A]    /* val */
    strh    r5, [r4, #OFF_PC]
    bl      i8080_io_write8
    ldrb    r0, [r4, #OFF_HALTED]
    subs    r6, r6, #10
    cmp     r0, #0
    beq     .Lio_cont
    b       done
.Lio_cont:
    cmp     r6, #0
    b       next_bgt

op_in:
    bl      fetch_imm8
    movs    r1, r0              /* port */
    movs    r0, r4              /* cpu */
    strh    r5, [r4, #OFF_PC]
    bl      i8080_io_read8
    strb    r0, [r4, #OFF_A]
    ldrb    r0, [r4, #OFF_HALTED]
    subs    r6, r6, #10
    cmp     r0, #0
    beq     .Lio_cont
    b       done

op_xthl:
    ldrh    r0, [r4, #OFF_SP]
    bl      mem_read
    movs    r3, r0              /* lo */
    ldrh    r0, [r4, #OFF_SP]
    ldrb    r1, [r4, #OFF_L]
    bl      mem_write
    strb    r3, [r4, #OFF_L]

    ldrh    r0, [r4, #OFF_SP]
    adds    r0, r0, #1
    uxth    r0, r0
    bl      mem_read
    movs    r3, r0              /* hi */
    ldrh    r0, [r4, #OFF_SP]
    adds    r0, r0, #1
    uxth    r0, r0
    ldrb    r1, [r4, #OFF_H]
    bl      mem_write
    strb    r3, [r4, #OFF_H]

    subs    r6, r6, #18
    b       next_bgt

op_pchl:
    ldrh    r5, [r4, #OFF_HL]
    RELOAD_PC
    b       next5

op_xchg:
    ldrh    r0, [r4, #OFF_HL]
    ldrh    r1, [r4, #OFF_DE]
    strh    r1, [r4, #OFF_HL]
    strh    r0, [r4, #OFF_DE]
    b       next4

op_di:
    movs    r0, #0
    strb    r0, [r4, #OFF_IE]
    b       next4

op_sphl:
    ldrh    r0, [r4, #OFF_HL]
    strh    r0, [r4, #OFF_SP]
    b       next5

op_ei:
    movs    r0, #1
    strb    r0, [r4, #OFF_IE]
    b       next4

    .size   i8080_m0_run, .-i8080_m0_run

/* ----------------------------------------------------------------
 * Read-only tables in Flash
 * ---------------------------------------------------------------- */

    .section .rodata
    .align 2
i8080_m0_jt:
    /* 0x00 */
    .word op_nop,  op_lxi,  op_stax, op_inx,  op_inr,  op_dcr,  op_mvi,  op_rlc
    .word op_nop,  op_dad,  op_ldax, op_dcx,  op_inr,  op_dcr,  op_mvi,  op_rrc
    /* 0x10 */
    .word op_nop,  op_lxi,  op_stax, op_inx,  op_inr,  op_dcr,  op_mvi,  op_ral
    .word op_nop,  op_dad,  op_ldax, op_dcx,  op_inr,  op_dcr,  op_mvi,  op_rar
    /* 0x20 */
    .word op_nop,  op_lxi,  op_shld, op_inx,  op_inr,  op_dcr,  op_mvi,  op_daa
    .word op_nop,  op_dad,  op_lhld, op_dcx,  op_inr,  op_dcr,  op_mvi,  op_cma
    /* 0x30 */
    .word op_nop,  op_lxis, op_sta,  op_inxs, op_inrm, op_dcrm, op_mvim, op_stc
    .word op_nop,  op_dads, op_lda,  op_dcxs, op_inr,  op_dcr,  op_mvi,  op_cmc

    /* 0x40 */
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    /* 0x50 */
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    /* 0x60 */
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov
    /* 0x70 */
    .word op_movmr,op_movmr,op_movmr,op_movmr,op_movmr,op_movmr,op_hlt,  op_movmr
    .word op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_mov,  op_movrm,op_mov

    /* 0x80 */
    .word op_add_r,op_add_r,op_add_r,op_add_r,op_add_r,op_add_r,op_add_m,op_add_r
    .word op_adc_r,op_adc_r,op_adc_r,op_adc_r,op_adc_r,op_adc_r,op_adc_m,op_adc_r
    /* 0x90 */
    .word op_sub_r,op_sub_r,op_sub_r,op_sub_r,op_sub_r,op_sub_r,op_sub_m,op_sub_r
    .word op_sbb_r,op_sbb_r,op_sbb_r,op_sbb_r,op_sbb_r,op_sbb_r,op_sbb_m,op_sbb_r
    /* 0xA0 */
    .word op_ana_r,op_ana_r,op_ana_r,op_ana_r,op_ana_r,op_ana_r,op_ana_m,op_ana_r
    .word op_xra_r,op_xra_r,op_xra_r,op_xra_r,op_xra_r,op_xra_r,op_xra_m,op_xra_r
    /* 0xB0 */
    .word op_ora_r,op_ora_r,op_ora_r,op_ora_r,op_ora_r,op_ora_r,op_ora_m,op_ora_r
    .word op_cmp_r,op_cmp_r,op_cmp_r,op_cmp_r,op_cmp_r,op_cmp_r,op_cmp_m,op_cmp_r

    /* 0xC0 */
    .word op_rcc,  op_pop,  op_jcc,  op_jmp,  op_ccc,  op_push, op_adi,  op_rst
    .word op_rcc,  op_ret,  op_jcc,  op_jmp,  op_ccc,  op_call, op_aci,  op_rst
    /* 0xD0 */
    .word op_rcc,  op_pop,  op_jcc,  op_out,  op_ccc,  op_push, op_sui,  op_rst
    .word op_rcc,  op_ret,  op_jcc,  op_in,   op_ccc,  op_call, op_sbi,  op_rst
    /* 0xE0 */
    .word op_rcc,  op_pop,  op_jcc,  op_xthl, op_ccc,  op_push, op_ani,  op_rst
    .word op_rcc,  op_pchl, op_jcc,  op_xchg, op_ccc,  op_call, op_xri,  op_rst
    /* 0xF0 */
    .word op_rcc,  op_popp, op_jcc,  op_di,   op_ccc,  op_pushp,op_ori,  op_rst
    .word op_rcc,  op_sphl, op_jcc,  op_ei,   op_ccc,  op_call, op_cpi,  op_rst

i8080_m0_szp:
    .byte 0x46,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06
    .byte 0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02
    .byte 0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02
    .byte 0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06
    .byte 0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02
    .byte 0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06
    .byte 0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02,0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06
    .byte 0x02,0x06,0x06,0x02,0x06,0x02,0x02,0x06,0x06,0x02,0x02,0x06,0x02,0x06,0x06,0x02
    .byte 0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82
    .byte 0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86
    .byte 0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86
    .byte 0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82
    .byte 0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86
    .byte 0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82
    .byte 0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86,0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82
    .byte 0x86,0x82,0x82,0x86,0x82,0x86,0x86,0x82,0x82,0x86,0x86,0x82,0x86,0x82,0x82,0x86

i8080_m0_cond_mask:
    .byte 0x40, 0x01, 0x04, 0x80
