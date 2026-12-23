/* The Sky driver's VU0 matrix and vector multiplies (file name invented). GTA III PS2 has them in a file of their own
 * after basky.c (its gcc2_compiled. marker at 0x0014B070), with no RCS id; here it runs from 0x0035B5E8 to 0x0035B830.
 * Built at -O2: the C ones come out in definition order between the handwritten loops, which -O3 would hold back */
#include <rwcore.h>

/* The VU0 matrix and vector functions the device installs with _rwMatrixSetMultFn and _rwVectorSetMultFn (0x00358140,
 * 0x00358164); matrixASMMult is GTA III's name, the vector ones' are invented. The bodies are VU0 macro-mode code (lqc2, vmulax/vmadday/vmaddz, qmtc2/qmfc2), which
 * ee-gcc never emits from C, and the vector ones use $at (0x0035B670, 0x0035B75C), which ee-gcc never allocates. */
void matrixASMMult(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    /* the product keeps the destination's flags (its right.w). The game leaves the return's delay slot empty
     * (0x0035B658): without noreorder the assembler moves the last sqc2 into it. TODO(#1495) */
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noreorder\n\t"
        "lqc2 $vf1, 0x0(%1)\n\t"
        "lqc2 $vf2, 0x10(%1)\n\t"
        "lqc2 $vf3, 0x20(%1)\n\t"
        "lqc2 $vf4, 0x30(%1)\n\t"
        "lqc2 $vf5, 0x0(%2)\n\t"
        "lqc2 $vf6, 0x10(%2)\n\t"
        "lqc2 $vf7, 0x20(%2)\n\t"
        "lqc2 $vf8, 0x30(%2)\n\t"
        "lqc2 $vf13, 0x0(%0)\n\t"
        "vmulax.xyz ACC, $vf5, $vf1x\n\t"
        "vmadday.xyz ACC, $vf6, $vf1y\n\t"
        "vmaddz.xyz $vf9, $vf7, $vf1z\n\t"
        "vmulax.xyz ACC, $vf5, $vf2x\n\t"
        "vmadday.xyz ACC, $vf6, $vf2y\n\t"
        "vmaddz.xyz $vf10, $vf7, $vf2z\n\t"
        "vmove.w $vf9, $vf13\n\t"
        "vmulax.xyz ACC, $vf5, $vf3x\n\t"
        "vmadday.xyz ACC, $vf6, $vf3y\n\t"
        "vmaddz.xyz $vf11, $vf7, $vf3z\n\t"
        "vmulax.xyz ACC, $vf5, $vf4x\n\t"
        "vmadday.xyz ACC, $vf6, $vf4y\n\t"
        "vmaddaz.xyz ACC, $vf7, $vf4z\n\t"
        "vmaddw.xyz $vf12, $vf8, $vf0w\n\t"
        "sqc2 $vf9, 0x0(%0)\n\t"
        "sqc2 $vf10, 0x10(%0)\n\t"
        "sqc2 $vf11, 0x20(%0)\n\t"
        "sqc2 $vf12, 0x30(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(dstMat), "r"(matA), "r"(matB)
        : "memory");
}

RwV3d *_rwSkyV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noat\n\t"
        "lqc2 $vf1, 0x0(%2)\n\t"
        "lqc2 $vf2, 0x10(%2)\n\t"
        "lqc2 $vf3, 0x20(%2)\n\t"
        "lqc2 $vf4, 0x30(%2)\n\t"
        "lwu $3, 0x0(%1)\n\t"
        "lwu $1, 0x4(%1)\n\t"
        "lwu $2, 0x8(%1)\n\t"
        "dsll32 $1, $1, 0\n\t"
        "or $1, $1, $3\n\t"
        "pcpyld $2, $2, $1\n\t"
        "qmtc2.ni $2, $vf5\n\t"
        "vmulax.xyz ACC, $vf1, $vf5x\n\t"
        "vmadday.xyz ACC, $vf2, $vf5y\n\t"
        "vmaddaz.xyz ACC, $vf3, $vf5z\n\t"
        "vmaddw.xyz $vf5, $vf4, $vf0w\n\t"
        "qmfc2.ni $1, $vf5\n\t"
        "dsrl32 $2, $1, 0\n\t"
        "pcpyud $3, $1, $1\n\t"
        "sw $1, 0x0(%0)\n\t"
        "sw $2, 0x4(%0)\n\t"
        "sw $3, 0x8(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(pointOut), "r"(pointIn), "r"(matrix)
        : "$2", "$3", "memory");

    return pointOut;
}

/* Handwritten, as is the vectors' loop below: the counters and pointers step with addi (0x0035B6F4, 0x0035B714,
 * 0x0035B744), which ee-gcc never emits (spimdisasm flags both functions as handwritten). Each point is loaded while
 * the previous one is transformed */
__asm__(
    ".section .text._rwSkyV3dTransformPoints, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl _rwSkyV3dTransformPoints\n"
    ".type _rwSkyV3dTransformPoints, @function\n"
    ".ent _rwSkyV3dTransformPoints\n"
    "_rwSkyV3dTransformPoints:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    "    daddu   $8, $4, $0\n"
    "    lqc2    $vf1, 0x0($7)\n"
    "    lqc2    $vf2, 0x10($7)\n"
    "    lqc2    $vf3, 0x20($7)\n"
    "    lqc2    $vf4, 0x30($7)\n"
    "    lwu     $13, 0x0($5)\n"
    "    lwu     $11, 0x4($5)\n"
    "    lwu     $12, 0x8($5)\n"
    "    dsll32  $11, $11, 0\n"
    "    or      $11, $11, $13\n"
    "    pcpyld  $12, $12, $11\n"
    "    qmtc2.ni $12, $vf5\n"
    "1:\n"
    "    blez    $6, 2f\n"
    "     addi   $5, $5, 0xC\n"
    "    vmulax.xyz ACC, $vf1, $vf5x\n"
    "    vmadday.xyz ACC, $vf2, $vf5y\n"
    "    vmaddaz.xyz ACC, $vf3, $vf5z\n"
    "    vmaddw.xyz $vf6, $vf4, $vf0w\n"
    "    lwu     $13, 0x0($5)\n"
    "    lwu     $11, 0x4($5)\n"
    "    lwu     $12, 0x8($5)\n"
    "    addi    $6, $6, -1\n"
    "    dsll32  $11, $11, 0\n"
    "    or      $11, $11, $13\n"
    "    pcpyld  $12, $12, $11\n"
    "    qmtc2.ni $12, $vf5\n"
    "    qmfc2.ni $25, $vf6\n"
    "    dsrl32  $2, $25, 0\n"
    "    pcpyud  $3, $25, $25\n"
    "    sw      $25, 0x0($4)\n"
    "    sw      $2, 0x4($4)\n"
    "    sw      $3, 0x8($4)\n"
    "    b       1b\n"
    "     addi   $4, $4, 0xC\n"
    "2:\n"
    "    jr      $31\n"
    "     daddu  $2, $8, $0\n"
    ".set pop\n"
    ".end _rwSkyV3dTransformPoints\n"
    ".size _rwSkyV3dTransformPoints, . - _rwSkyV3dTransformPoints\n"
    ".previous\n");

RwV3d *_rwSkyV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noat\n\t"
        "lqc2 $vf1, 0x0(%2)\n\t"
        "lqc2 $vf2, 0x10(%2)\n\t"
        "lqc2 $vf3, 0x20(%2)\n\t"
        "lwu $1, 0x0(%1)\n\t"
        "lwu $2, 0x4(%1)\n\t"
        "lwu $3, 0x8(%1)\n\t"
        "dsll32 $2, $2, 0\n\t"
        "or $2, $2, $1\n\t"
        "pcpyld $3, $3, $2\n\t"
        "qmtc2.ni $3, $vf4\n\t"
        "vmulax.xyz ACC, $vf1, $vf4x\n\t"
        "vmadday.xyz ACC, $vf2, $vf4y\n\t"
        "vmaddz.xyz $vf4, $vf3, $vf4z\n\t"
        "qmfc2.ni $1, $vf4\n\t"
        "dsrl32 $2, $1, 0\n\t"
        "pcpyud $3, $1, $1\n\t"
        "sw $1, 0x0(%0)\n\t"
        "sw $2, 0x4(%0)\n\t"
        "sw $3, 0x8(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(vectorOut), "r"(vectorIn), "r"(matrix)
        : "$2", "$3", "memory");

    return vectorOut;
}

/* Handwritten (addi at 0x0035B7D8, 0x0035B7F4, 0x0035B824): the vectors' version, without the translation */
__asm__(
    ".section .text._rwSkyV3dTransformVectors, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl _rwSkyV3dTransformVectors\n"
    ".type _rwSkyV3dTransformVectors, @function\n"
    ".ent _rwSkyV3dTransformVectors\n"
    "_rwSkyV3dTransformVectors:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    "    daddu   $8, $4, $0\n"
    "    lqc2    $vf1, 0x0($7)\n"
    "    lqc2    $vf2, 0x10($7)\n"
    "    lqc2    $vf3, 0x20($7)\n"
    "    lwu     $24, 0x0($5)\n"
    "    lwu     $14, 0x4($5)\n"
    "    lwu     $15, 0x8($5)\n"
    "    dsll32  $14, $14, 0\n"
    "    or      $14, $14, $24\n"
    "    pcpyld  $15, $15, $14\n"
    "    qmtc2.ni $15, $vf5\n"
    "1:\n"
    "    blez    $6, 2f\n"
    "     addi   $5, $5, 0xC\n"
    "    vmulax.xyz ACC, $vf1, $vf5x\n"
    "    vmadday.xyz ACC, $vf2, $vf5y\n"
    "    vmaddz.xyz $vf6, $vf3, $vf5z\n"
    "    lwu     $24, 0x0($5)\n"
    "    lwu     $14, 0x4($5)\n"
    "    lwu     $15, 0x8($5)\n"
    "    addi    $6, $6, -1\n"
    "    dsll32  $14, $14, 0\n"
    "    or      $14, $14, $24\n"
    "    pcpyld  $15, $15, $14\n"
    "    qmtc2.ni $15, $vf5\n"
    "    qmfc2.ni $25, $vf6\n"
    "    dsrl32  $2, $25, 0\n"
    "    pcpyud  $3, $25, $25\n"
    "    sw      $25, 0x0($4)\n"
    "    sw      $2, 0x4($4)\n"
    "    sw      $3, 0x8($4)\n"
    "    b       1b\n"
    "     addi   $4, $4, 0xC\n"
    "2:\n"
    "    jr      $31\n"
    "     daddu  $2, $8, $0\n"
    ".set pop\n"
    ".end _rwSkyV3dTransformVectors\n"
    ".size _rwSkyV3dTransformVectors, . - _rwSkyV3dTransformVectors\n"
    ".previous\n");
