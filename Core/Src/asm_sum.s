    .syntax unified
    .cpu cortex-m0plus
    .thumb

    .global asm_sum
    .type   asm_sum, %function

/* uint32_t asm_sum(const uint32_t *p, uint32_t n)
   AAPCS: r0 = p, r1 = n, result in r0 */
asm_sum:
    movs r2, #0            @ accumulator
    cmp  r1, #0
    beq  2f
1:  ldm  r0!, {r3}         @ load word, pointer += 4
    adds r2, r2, r3        @ accumulate
    subs r1, r1, #1        @ n--
    bne  1b
2:  movs r0, r2            @ return value
    bx   lr


    .global asm_sum4
    .type   asm_sum4, %function

/* uint32_t asm_sum4(const uint32_t *p, uint32_t n)   n must be a multiple of 4 */
asm_sum4:
    push {r4-r6}           @ r4-r7 are callee-saved (AAPCS)
    movs r2, #0
    lsrs r1, r1, #2        @ n / 4 iterations
    beq  2f
1:  ldm  r0!, {r3-r6}      @ load 4 words at once
    adds r2, r2, r3
    adds r2, r2, r4
    adds r2, r2, r5
    adds r2, r2, r6
    subs r1, r1, #1
    bne  1b
2:  movs r0, r2
    pop  {r4-r6}
    bx   lr
