#include <rwcore.h>

/* Transforms an array of points by a matrix (the vector module's multPoints) */
RwV3d *VectorMultPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *pointOut = pointsOut;

    while (--numPoints >= 0)
    {
        RwReal scale;
        RwReal imageX;
        RwReal imageY;
        RwReal imageZ;

        scale = pointsIn->x;
        imageX = scale * matrix->right.x;
        imageY = scale * matrix->right.y;
        imageZ = scale * matrix->right.z;

        scale = pointsIn->y;
        imageX += scale * matrix->up.x;
        imageY += scale * matrix->up.y;
        imageZ += scale * matrix->up.z;

        scale = pointsIn->z;
        imageX += scale * matrix->at.x;
        imageY += scale * matrix->at.y;
        imageZ += scale * matrix->at.z;

        pointOut->x = imageX + matrix->pos.x;
        pointOut->y = imageY + matrix->pos.y;
        pointOut->z = imageZ + matrix->pos.z;

        pointsIn++;
        pointOut++;
    }

    return pointsOut;
}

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

/* Transforms an array of vectors by a matrix, ignoring its translation (the vector module's multVectors) */
RwV3d *VectorMultVectors(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *pointOut = pointsOut;

    while (--numPoints >= 0)
    {
        RwReal scale;
        RwReal imageX;
        RwReal imageY;
        RwReal imageZ;

        scale = pointsIn->x;
        imageX = scale * matrix->right.x;
        imageY = scale * matrix->right.y;
        imageZ = scale * matrix->right.z;

        scale = pointsIn->y;
        imageX += scale * matrix->up.x;
        imageY += scale * matrix->up.y;
        imageZ += scale * matrix->up.z;

        scale = pointsIn->z;

        pointOut->x = scale * matrix->at.x + imageX;
        pointOut->y = scale * matrix->at.y + imageY;
        pointOut->z = scale * matrix->at.z + imageZ;

        pointsIn++;
        pointOut++;
    }

    return pointsOut;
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
