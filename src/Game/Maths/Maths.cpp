#include "Maths.h"
#include "VuVector.h"

float CMaths::ms_SinTable[SIN_TABLE_SIZE];

void CMaths::InitMathsTables()
{
    for (int32 i = 0; i < SIN_TABLE_SIZE; i++)
        ms_SinTable[i] = Sin(i * (TWOPI / SIN_TABLE_SIZE));
}

// Hand-written on the PS2 (322900): VU0 macro code with `addi` for the count (an instruction Metrowerks never emits,
// spimdisasm flags the function as handwritten). Each quadword vector by the matrix's rotation, two loads ahead
asm void TransformVectors(CVuVector *pResult, int32 num, const CMatrix &m, const CVuVector *pSource)
{
    .set noreorder
    lqc2 vf2, 0(a2)
    lqc2 vf3, 16(a2)
    lqc2 vf4, 32(a2)
    lqc2 vf1, 0(a3)
@loop:
    vmulax.xyz ACC, vf2, vf1x
    vmadday.xyz ACC, vf3, vf1y
    vmaddz.xyz vf6, vf4, vf1z
    lqc2 vf1, 16(a3)
    addiu a0, a0, 16
    addi a1, a1, -1
    addiu a3, a3, 16
    bnez a1, @loop
    sqc2 vf6, -16(a0)
    jr ra
    nop
}

// Hand-written on the PS2 (322940), as TransformVectors (`add` and `addi`): each point read unaligned, stride bytes
// after the last, transformed with w = 1
asm void TransformPoints(CVuVector *pResult, int32 num, const CMatrix &m, const void *pSource, int32 stride)
{
    .set noreorder
    daddu v1, t0, zero
    lqc2 vf2, 0(a2)
    lqc2 vf3, 16(a2)
    lqc2 vf4, 32(a2)
    lqc2 vf5, 48(a2)
    ldr t0, 0(a3)
    ldl t0, 7(a3)
    lw t1, 8(a3)
    pcpyld t2, t1, t0
    qmtc2.ni t2, vf1
@loop:
    vmulax.xyz ACC, vf2, vf1x
    vmadday.xyz ACC, vf3, vf1y
    vmaddaz.xyz ACC, vf4, vf1z
    vmaddw.xyz vf6, vf5, vf0w
    add a3, a3, v1
    ldr t0, 0(a3)
    addi a1, a1, -1
    ldl t0, 7(a3)
    addiu a0, a0, 16
    lw t1, 8(a3)
    pcpyld t2, t1, t0
    qmtc2.ni t2, vf1
    bnez a1, @loop
    sqc2 vf6, -16(a0)
    jr ra
    nop
}
