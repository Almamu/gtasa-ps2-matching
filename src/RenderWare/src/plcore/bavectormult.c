#include <rwcore.h>

RwV3d *VectorMultPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = scale * matrix->right.x;
    imageY = scale * matrix->right.y;
    imageZ = scale * matrix->right.z;

    scale = pointIn->y;
    imageX += scale * matrix->up.x;
    imageY += scale * matrix->up.y;
    imageZ += scale * matrix->up.z;

    scale = pointIn->z;
    imageX += scale * matrix->at.x;
    imageY += scale * matrix->at.y;
    imageZ += scale * matrix->at.z;

    pointOut->x = imageX + matrix->pos.x;
    pointOut->y = imageY + matrix->pos.y;
    pointOut->z = imageZ + matrix->pos.z;

    return pointOut;
}

RwV3d *VectorMultVector(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = scale * matrix->right.x;
    imageY = scale * matrix->right.y;
    imageZ = scale * matrix->right.z;

    scale = pointIn->y;
    imageX += scale * matrix->up.x;
    imageY += scale * matrix->up.y;
    imageZ += scale * matrix->up.z;

    scale = pointIn->z;

    pointOut->x = scale * matrix->at.x + imageX;
    pointOut->y = scale * matrix->at.y + imageY;
    pointOut->z = scale * matrix->at.z + imageZ;

    return pointOut;
}
