#include <string.h>

#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bageomet.c#1 $";

/* Reversed from this binary, with the RW36 SDK's headers for the types; names from the SDK's bageomet.obj */

/* a geometry's format: its texture coordinate sets' count, where rpGEOMETRYTEXCOORDSETS (rpworld.h) puts it */
#define rpGEOMETRYTEXCOORDSETSMASK 0xff0000  /* real name unknown */
#define rpGEOMETRYTEXCOORDSETSSHIFT 16  /* real name unknown */

/* triangles index their vertices with 16 bits, so a geometry has fewer vertices than this */
#define rpGEOMETRYMAXVERTICES 65536  /* real name unknown */

/* a triangle's matIndex when it has no material */
#define rpTRIANGLENOMATERIAL 0xFFFF  /* real name unknown */

/* the bounding sphere's radius is the farthest vertex's distance with this much to spare */
#define rpGEOMETRYBOUNDINGSPHERESCALE 1.001f  /* real name unknown */

extern RwPluginRegistry geometryTKList;

RwUInt32 GeometryStreamGetSizeActual(const RpGeometry *geometry);

const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere)
{
    RwBBox bbox;
    RwSphere sphere;
    const RwV3d *verts;
    RwInt32 numVerts;
    RwReal maxRadSq = 0.0f;

    numVerts = morphTarget->parentGeom->numVertices;
    RwBBoxCalculate(&bbox, morphTarget->verts, numVerts);
    verts = morphTarget->verts;

    RwV3dAdd(&sphere.center, &bbox.inf, &bbox.sup);
    RwV3dScale(&sphere.center, &sphere.center, 0.5f);

    for (; numVerts; numVerts--)
    {
        RwV3d delta;
        RwReal radSq;

        RwV3dSub(&delta, verts, &sphere.center);
        radSq = RwV3dDotProduct(&delta, &delta);

        if (radSq > maxRadSq)
        {
            maxRadSq = radSq;
        }

        verts++;
    }

    if (maxRadSq > 0.0f)
    {
        rwSqrt(&maxRadSq, maxRadSq);
    }

    sphere.radius = maxRadSq * rpGEOMETRYBOUNDINGSPHERESCALE;
    *boundingSphere = sphere;

    return morphTarget;
}

extern RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry);

RpGeometry *_rpGeometryAddRef(RpGeometry *geometry)
{
    geometry->refCount++;

    return geometry;
}

/* GeometryAnnihilate's result isn't used: this function's own code is the same with it returned or kept in a local,
   but its size for VC6's inliner isn't (73 like this, 70 returned from the arm, 80 through a local), and
   RpGeometryStreamRead expands it twelve times off one budget (docs/decompiling.md#vc6s-inliner). At 73 the ninth
   copy still has room for GeometryAnnihilate and the last three don't, as in the original */
/* Static in the SDK's object: how a triangle and a morph target are streamed */
typedef struct _rpTriangle _rpTriangle;
struct _rpTriangle
{
    RwUInt32 vertex01;
    RwUInt32 vertex2Mat;
};

typedef struct _rpMorphTarget _rpMorphTarget;
struct _rpMorphTarget
{
    RwSphere boundingSphere;
    RwBool pointsPresent;
    RwBool normalsPresent;
};

/* bamateri.c's */
#include "bamateri.h"

