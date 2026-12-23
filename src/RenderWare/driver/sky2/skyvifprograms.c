#include <rwcore.h>

/* The material pipelines' default VU1 programs, ps2allmaterial.c's when a pipeline wasn't given its own: the empty
 * program (ps2allmaterial.dsm) in every one of the 32 slots (table and file names invented). An object of its own
 * between basky.c's and skyinst.c's data, as GTA III's sky2 has its equivalent (skyVU1Transforms) in a .data section of
 * its own. 64-aligned: basky.c's data ends at 0x00600EB0 and the table is at 0x00600EC0 (128 would put it at
 * 0x00600F00) */
extern const RwUInt32 vu_005A31B0[];

const RwUInt32 *skyDefaultVifPrograms[32] __attribute__((aligned(64))) = {
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0
};
