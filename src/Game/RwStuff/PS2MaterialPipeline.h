#pragma once

#include <rwcore.h>

struct RxClusterDefinition;

struct PS2MaterialCluster
{
    const RxClusterDefinition *definition;
    RwUInt32 flags;
    RwUInt32 vifCommand;
    const void *format;
};

extern const PS2MaterialCluster D_00601590;
extern const PS2MaterialCluster D_006015A0;
extern const PS2MaterialCluster D_006015B0;
extern const PS2MaterialCluster D_006015C0;

static const RwUInt32 VIF_UNPACK_V2_16 = 0x5;
static const RwUInt32 VIF_UNPACK_V4_16 = 0xD;
static const RwUInt32 VIF_UNPACK_V4_8 = 0xE;
static const RwUInt32 VIF_UNPACK_UNSIGNED = 0x4000;

static inline RwUInt32 VifUnpackCommand(RwUInt32 format, RwUInt32 immediate = 0)
{
    return ((0x60 | format) << 24) | immediate;
}

static inline void SetPS2MaterialClusterUnpack(PS2MaterialCluster &cluster, RwUInt32 unpack, RwUInt32 unpackFlags = 1)
{
    cluster.vifCommand = unpack;
    cluster.vifCommand |= 4;
    cluster.vifCommand |= unpackFlags;
    cluster.vifCommand |= 8;
}
