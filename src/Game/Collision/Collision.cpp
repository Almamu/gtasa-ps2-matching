// the PS2's file was compiled with auto-inlining: CLink's Insert and Remove copies are its (CLinkList's Init inlines
// Insert, though, which ours doesn't: its instance comes first)
#pragma auto_inline on
// the PS2 inlines deeper than Metrowerks' default here (CVector's constructor in ProcessSphereSphere), but no deeper
// than 6: SphereCastVersusVsPoly calls operator*(float, const CVector &) out of line (0x129240), and the dead-stripped
// ClosestPointOnPoly calls CVector's constructor out of line, its copy left between PointInPoly and
// SphereCastVersusVsPoly (0x128BD0)
#pragma inline_depth(6)
// ColLine.h after Camera.h and ahead of <new> and ColBox.h, and TaskCar.h ahead of ColModel.h: the original's run has
// CColLine()'s copy (4119c0) between the precompiled CVector() and operator/(const CVector &, float), and ColModel.h's
// (CCollisionData's accessors, 411af0 on) after the precompiled CVector and CMatrix ones (411a00-411a80), so its unit
// read that much IL of its own ahead of each (PC #4885). Which headers gave it isn't known; these are ones the unit
// uses.
#include "../Core/Camera.h"
#include "ColLine.h"
#include <new>
#include "ColBox.h"
#include "../Task/TaskCar.h"
#include "ColModel.h"
#include "ColPoint.h"
#include "Collision.h"
#include "ColSphere.h"
#include "ColStore.h"
#include "StoredCollPoly.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Maths/VuVector.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "ColTriangle.h"
#include "../Vehicles/Bike.h"
#include "../Core/World.h"
#include "../Peds/Ped.h"
#include "../Core/SurfaceTable.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskSecondary.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"


// libGTASA's DWARF has this class (Collision.cpp:51, size 0x32c) and an unused file static of it (Collision.cpp:85,
// _ZL9loopTimer, no location); Android's text leaves both out. Nothing reads loopTimer, but its constructor's copy is
// what the original emits at 411e10, the last of this file's inline copies. UpdateAverage's body isn't known (nothing
// calls it)
class CLoopTimer
{
public:
    uint32 v0[100];
    uint32 v1[100];
    uint32 average0;
    uint32 average1;
    uint32 num;

    CLoopTimer() { num = 0; }

    void UpdateAverage();
};

static CLoopTimer loopTimer;

// The file's .bss, defined last to first of the original's (965590-9655ff), as the precompiled header lays out the
// last defined first; after loopTimer, whose constructor makes it one of the dynamically initialised ones, which come
// in the order they're met, and the original has it ahead of ms_colModelCache (965600)
CLinkList<CCollisionData *> CCollision::ms_colModelCache;
static bool gbTryDoubleSidedCollision;
// real name unknown: nothing in the original refers to 9655e0-9655e3, between gNumEntitiesSetInvisible and
// gbTryDoubleSidedCollision (was the end of unk_9655dc)
int32 collisionUnreferencedWord;
eLevelName CCollision::ms_collisionInMemory;
uint32 CCollision::ms_iProcessLineNumCrossings;
CColCacheEntry *gpColCache;
CColCacheEntry *gpColCache2;

int32 gNumColCacheEntries;

int32 gNumEntitiesSetInvisible;
CEntity *gpMadeInvisibleEntities[MAX_MADE_INVISIBLE_ENTITIES];
int32 gnLeft;
int32 gnBottom;
int32 gnRight;
int32 gnTop;

// libGTASA's (Collision.cpp:7620; Android's :2851), which Camera.cpp's CCam::Process_FollowCar_SA sets. Its zero
// initialiser puts it after the plain globals and gbTryDoubleSidedCollision, at 9655e5, where the original's .bss has
// it (class K, PC #3296)
bool gTopSphereCastTest = false;

// libGTASA's (Collision.cpp:368-370; Android's :68-70): nothing on PC reads them, and the original's .data has them
// ahead of gLimitPrecisionOfBinarySearch (8a5b0c)
UInt8 Reds[1] = {255};
UInt8 Greens[1] = {255};
UInt8 Blues[1] = {255};

// libGTASA's DWARF const variables (Collision.cpp:2759-2760), in that order: the file's last two named constants
// (858c0c, 858c10, after the headers' three), so both are defined ahead of their first use here.
// DISK_MOVEMENT_HIT: ProcessColModels takes a disk's line hit when its ratio moved by more than this share of the radius
static const float DISK_MOVEMENT_HIT = 0.35f;
// DISK_NORM_DOTPROD_LIM: a disk hits as a wheel only where the normal is this far off its axis
static const float DISK_NORM_DOTPROD_LIM = 0.77f;

// One component of a collision vertex, which is 1/128 of a unit here (Android's vertices are floats). libGTASA's rows put
// all of each such read in TestLineTriangle and ProcessLineTriangle, the triangle's index load and the vertex's load,
// at one column, where `aVectors[triangle.m_nIndex1].y` written out has a column for each: a macro (PC #2777). real
// name unknown: named from what it does
#define DECOMPRESS_COL_COORD(i) ((i) / COMPRESSED_TRANSLATION_SCALE)

// TestLineBox_DW's outcode bits: a point outside the box past one face, each axis's minimum then maximum. real names
// unknown: named from what they mean there
#define LINEBOX_OUT_MIN_X 1
#define LINEBOX_OUT_MAX_X 2
#define LINEBOX_OUT_MIN_Y 4
#define LINEBOX_OUT_MAX_Y 8
#define LINEBOX_OUT_MIN_Z 16
#define LINEBOX_OUT_MAX_Z 32

// The numbers left bare in this file (PC #4452) are geometry's own and Android's Collision.cpp writes them as literals
// too: a triangle's 3 edges and vertices (the `case 3:` of a sphere within all three edges), epsilons against zero
// divides, 1.0e24f as a squared distance farther than any hit (-1.0e8f a ratio before any), the quadratic's 4.0f, and
// the tuning globals below, named by their variables

float gLimitPrecisionOfBinarySearch = 0.001f;
bool CCollision::bCamCollideWithVehicles = true;
bool CCollision::bCamCollideWithObjects = true;
bool CCollision::bCamCollideWithBuildings = true;
bool CCollision::bCamCollideWithPeds = true;
float CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;

void CCollision::Init()
{
    ms_colModelCache.Init(COL_MODEL_CACHE_SIZE);
    ms_collisionInMemory = LEVEL_GENERIC;
    CColStore::Initialise();
}

void CCollision::Shutdown()
{
    CLink<CCollisionData *> *pNextLink = ms_colModelCache.GetLast()->GetPrevious();
    while (pNextLink != ms_colModelCache.GetFirst())
    {
        if (pNextLink->item)
            pNextLink->item->RemoveTrianglePlanes();
        pNextLink = pNextLink->GetPrevious();
    }
    ms_colModelCache.Shutdown();
    CColStore::Shutdown();
}

void CCollision::Update()
{
}

void CCollision::SortOutCollisionAfterLoad()
{
    CColStore::LoadCollision(TheCamera.m_cameraMatrix.GetTranslate(), false);
    CStreaming::LoadAllRequestedModels(false);
}

void CCollision::CalculateTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        CalculateTrianglePlanes(pColData);
}

void CCollision::CalculateTrianglePlanes(CCollisionData *pColData)
{
    CLink<CCollisionData *> *pLink;

    if (pColData->m_nNoOfTriangles == 0)
        return;

    if (pColData->m_pTrianglePlaneArray)
    {
        pLink = pColData->GetLinkPtr();
        pLink->Remove();
        ms_colModelCache.GetFirst()->Insert(pLink);
    }
    else
    {
        pLink = ms_colModelCache.Insert(pColData);
        if (pLink == NULL)
        {
            CLink<CCollisionData *> *pOldLink = ms_colModelCache.GetLast()->GetPrevious();
            pOldLink->item->RemoveTrianglePlanes();
            ms_colModelCache.Remove(pOldLink);
            pLink = ms_colModelCache.Insert(pColData);
        }
        pColData->CalculateTrianglePlanes();
        pColData->SetLinkPtr(pLink);
    }
}

void CCollision::RemoveTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        RemoveTrianglePlanes(pColData);
}

void CCollision::RemoveTrianglePlanes(CCollisionData *pColData)
{
    if (pColData->m_pTrianglePlaneArray == NULL)
        return;
    CLink<CCollisionData *> *pLink = pColData->GetLinkPtr();
    ms_colModelCache.Remove(pLink);
    pColData->RemoveTrianglePlanes();
}

bool CCollision::TestSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB)
{
    return (sphereA.m_vecCentre - sphereB.m_vecCentre).MagnitudeSqr() <
           CMaths::Sqr(sphereA.m_fRadius + sphereB.m_fRadius);
}

bool CCollision::ProcessSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB, CColPoint &colPoint,
                                     float &fDistanceSqr)
{
    CVector vec = sphereA.m_vecCentre - sphereB.m_vecCentre;
    float fMagnitude = vec.Magnitude() - sphereB.m_fRadius;
    float fDepth = sphereA.m_fRadius - fMagnitude;
    if (fMagnitude < 0.0f)
        fMagnitude = 0.0f;

    float fMagnitudeSqr = CMaths::Sqr(fMagnitude);
    if (fMagnitudeSqr < fDistanceSqr && fMagnitude < sphereA.m_fRadius)
    {
        vec.Normalise();
        colPoint.SetPosition(sphereA.m_vecCentre - vec * fMagnitude);
        colPoint.SetNormal(vec);
        colPoint.SetDataA(sphereA.m_data);
        colPoint.SetDataB(sphereB.m_data);
        colPoint.SetDepth(fDepth);
        fDistanceSqr = fMagnitudeSqr;
        return true;
    }
    return false;
}

// The parentheses round the depths' differences (z's is the one that counts) make the original copy the position
// (push esi; mov esi, [edx]) before it stores fDepthZ; without them cl stores fDepthZ first
void CalculateColPointInsideBox(const CBox &box, const CVector &vec, CColPoint &colPoint)
{
    CVector vecDistanceAlt = vec - (box.m_vecMax + box.m_vecMin) / 2.0f;
    float fDepthX = vecDistanceAlt.x > 0.0f ? (box.m_vecMax.x - vec.x) : (vec.x - box.m_vecMin.x);
    float fDepthY = vecDistanceAlt.y > 0.0f ? (box.m_vecMax.y - vec.y) : (vec.y - box.m_vecMin.y);
    float fDepthZ = vecDistanceAlt.z > 0.0f ? (box.m_vecMax.z - vec.z) : (vec.z - box.m_vecMin.z);

    colPoint.SetPosition(vec);

    if (fDepthX < fDepthY && fDepthX < fDepthZ)
    {
        if (vecDistanceAlt.x > 0.0f)
            colPoint.SetNormal(CVector(1.0f, 0.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(-1.0f, 0.0f, 0.0f));
        colPoint.SetDepth(fDepthX);
    }
    else if (fDepthY < fDepthX && fDepthY < fDepthZ)
    {
        if (vecDistanceAlt.y > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 1.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(0.0f, -1.0f, 0.0f));
        colPoint.SetDepth(fDepthY);
    }
    else
    {
        if (vecDistanceAlt.z > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 0.0f, 1.0f));
        else
            colPoint.SetNormal(CVector(0.0f, 0.0f, -1.0f));
        colPoint.SetDepth(fDepthZ);
    }
}

// Parentheses round each side's sum, as written here, give the original's load order in the y test (radius first);
// without them cl loads y first whichever way round the sum is written. The PS2 adds centre + radius in every axis
// (0x11F440)
bool CCollision::TestSphereBox(const CSphere &sphere, const CBox &box)
{
    if ((sphere.m_vecCentre.x + sphere.m_fRadius) < box.m_vecMin.x ||
        (sphere.m_vecCentre.x - sphere.m_fRadius) > box.m_vecMax.x)
        return false;
    if ((sphere.m_vecCentre.y + sphere.m_fRadius) < box.m_vecMin.y ||
        (sphere.m_vecCentre.y - sphere.m_fRadius) > box.m_vecMax.y)
        return false;
    if ((sphere.m_vecCentre.z + sphere.m_fRadius) < box.m_vecMin.z ||
        (sphere.m_vecCentre.z - sphere.m_fRadius) > box.m_vecMax.z)
        return false;
    return true;
}
// The PS2 adds the radius to the centre everywhere here (0x11F534: add.s $f1, $f6, $f0)
bool CCollision::ProcessSphereBox(const CColSphere &sphere, const CColBox &box, CColPoint &colPoint,
                                  float &fDistanceSqr)
{
    CVector vec;

    if (sphere.m_vecCentre.x + sphere.m_fRadius < box.m_vecMin.x ||
        sphere.m_vecCentre.x - sphere.m_fRadius > box.m_vecMax.x)
        return false;
    if (sphere.m_vecCentre.x < box.m_vecMin.x)
    {
        if (sphere.m_vecCentre.y + sphere.m_fRadius < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else if (sphere.m_vecCentre.x > box.m_vecMax.x)
    {
        if (sphere.m_vecCentre.y + sphere.m_fRadius < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else
    {
        if (sphere.m_vecCentre.y + sphere.m_fRadius < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_vecCentre.z + sphere.m_fRadius < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                CalculateColPointInsideBox(box, sphere.m_vecCentre, colPoint);
                colPoint.SetDepth(colPoint.GetDepth() + sphere.m_fRadius);
                colPoint.SetPosition(colPoint.GetPosition() - colPoint.GetNormal() * sphere.m_fRadius);
                colPoint.SetDataA(sphere.m_data);
                colPoint.SetDataB(box.m_data);
                fDistanceSqr = 0.0f;
                return true;
            }
        }
    }

    CVector vecDistance = sphere.m_vecCentre - vec;
    float fMagnitudeSqr = vecDistance.MagnitudeSqr();
    if (fMagnitudeSqr < fDistanceSqr)
    {
        float fMagnitude = CMaths::Sqrt(fMagnitudeSqr);
        if (fMagnitude <= sphere.m_fRadius)
        {
            colPoint.SetPosition(vec);
            colPoint.SetNormal(vecDistance / fMagnitude);
            colPoint.SetDataA(sphere.m_data);
            colPoint.SetDataB(box.m_data);
            colPoint.SetDepth(sphere.m_fRadius - fMagnitude);
            fDistanceSqr = fMagnitudeSqr;
            return true;
        }
    }
    return false;
}

bool CCollision::PointInTriangle(const CVector &testPoint, const CVector *triPts)
{
    CVector e10 = triPts[1] - triPts[0];
    CVector e20 = triPts[2] - triPts[0];

    float a = DotProduct(e10, e10);
    float c = DotProduct(e20, e20);
    float b = DotProduct(e10, e20);

    float ac_bb = a * c - b * b;

    CVector vp = testPoint - triPts[0];

    float d = DotProduct(vp, e10);
    float e = DotProduct(vp, e20);

    float x = d * c - e * b;
    if (x < 0.0f)
        return false;
    float y = e * a - d * b;
    if (y < 0.0f)
        return false;
    if (x + y > ac_bb)
        return false;
    return true;
}

// Android's, without its default case (the original's switch goes straight to the test after it when no case is
// taken). Each edge and corner case works out fFinalDistance BEFORE it copies vecFinalPoint (the original's calls to
// operator- and Magnitude come ahead of the vector's copy in every case, and case 3's fabs copy ahead of its vector),
// where Android sets the point first; with that order each case keeps its own temporaries' slots, as the original's
// 0x138 frame does. The last scheduling difference (the axis's third faddp issued after three xors) needed one #615
// node fewer ahead of it, which was the bracket round CVector::operator/='s reciprocal in Vector.h (free3,
// 2026-11-13; no matched function needed it).
bool CCollision::ProcessSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                       const CColTriangle &triangle, const CColTrianglePlane &plane,
                                       CColPoint &colPoint, float &fDistanceSqr)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius || CMaths::Sqr(fDistanceToPlane) > fDistanceSqr)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vecAxisA, vec);
    float fCoorVec2B = DotProduct(vecAxisB, vec);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vecAxisA, vec);
    float fCoorPointB = DotProduct(vecAxisB, vec);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorVec1B * fCoorPointA) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorVec2B * fCoorPointA - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) -
         (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;
    CVector vecFinalPoint;

    switch (nNoOfEdgesWithin)
    {
    case 3:
        fFinalDistance = CMaths::Abs(fDistanceToPlane);
        vecFinalPoint = sphere.m_vecCentre - normal * fDistanceToPlane;
        break;
    case 2:
        if (!bWithin1)
        {
            float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
            float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else
            {
                float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec1 + (vec2 - vec1) * fOnAxis;
            }
        }
        else if (!bWithin2)
        {
            float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
            float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec1 + (vec3 - vec1) * fOnAxis;
            }
        }
        else
        {
            float fDeltaA = fCoorVec2A - fCoorVec1A;
            float fDeltaB = fCoorVec2B - fCoorVec1B;
            float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
            float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) /
                                    CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(fToLineDist * fToLineDist + CMaths::Sqr(fDistanceToPlane));
                vecFinalPoint = vec2 + (vec3 - vec2) * fOnAxis;
            }
        }
        break;
    case 1:
        if (bWithin1)
        {
            fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            vecFinalPoint = vec3;
        }
        else if (bWithin2)
        {
            fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            vecFinalPoint = vec2;
        }
        else
        {
            fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            vecFinalPoint = vec1;
        }
        break;
    }

    float fFinalDistanceSqr = CMaths::Sqr(fFinalDistance);

    if (fFinalDistance < sphere.m_fRadius && fFinalDistanceSqr < fDistanceSqr)
    {
        CVector vecNormal = sphere.m_vecCentre - vecFinalPoint;
        vecNormal.Normalise();
        colPoint.SetPosition(vecFinalPoint);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataA(sphere.m_data);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDepth(sphere.m_fRadius - fFinalDistance);
        fDistanceSqr = fFinalDistanceSqr;
        return true;
    }

    return false;
}
// c squares the centre and the start with MagnitudeSqr (libGTASA's DWARF inlines it twice on that line, 1968) and the
// radius with CMaths::Sqr. The PS2's has no test of a zero-length line (11ff20), and its dot product's loads are the
// vector's first
bool CCollision::TestLineSphere(const CColLine &line, const CColSphere &sphere)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitude = vecDirection.Magnitude();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;

    float fDistance = DotProduct(vec, vecDirection);

    float b = -2.0f * fDistance;
    float c = sphere.m_vecCentre.MagnitudeSqr() + line.m_vecStart.MagnitudeSqr() -
              2.0f * DotProduct(sphere.m_vecCentre, line.m_vecStart) - CMaths::Sqr(sphere.m_fRadius);
    float d = b * b - 4.0f * CMaths::Sqr(fMagnitude) * c;
    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / (2.0f * CMaths::Sqr(fMagnitude));
    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;
    return true;
}

float CCollision::DistToLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vec, vecDirection);  // the PS2's operand order (120100, 1202c0)
    if (fDistanceAlongLine <= 0.0f)
        return vec.Magnitude();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).Magnitude();

    // the product in brackets, or cl divides first (docs/decompiling.md, floats)
    // the PS2 works the direction's squared length out again here
    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / vecDirection.MagnitudeSqr();
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToLineSqr(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vec, vecDirection);  // the PS2's operand order (120100, 1202c0)
    if (fDistanceAlongLine <= 0.0f)
        return vec.MagnitudeSqr();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).MagnitudeSqr();

    // the product in brackets, or cl divides first (docs/decompiling.md, floats)
    // the PS2 works the direction's squared length out again here
    float Val = vec.MagnitudeSqr() - (fDistanceAlongLine * fDistanceAlongLine) / vecDirection.MagnitudeSqr();
    if (Val <= 0.0f)
        return 0.0f;  // a return of its own on the PS2 (120450)
    return Val;
}

float CCollision::DistToMathematicalLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;

    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vec, vecDirection);

    float Val = vec.MagnitudeSqr() - fDistanceAlongLine * fDistanceAlongLine / vecDirection.MagnitudeSqr();
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToMathematicalLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY,
                                           float PointX, float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;

    float Val = DeltaX * DeltaX + DeltaY * DeltaY - fDistanceAlongLine * fDistanceAlongLine;
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistAlongLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY, float PointX,
                                  float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;
    return fDistanceAlongLine;
}

bool CCollision::ProcessLineSphere(const CColLine &line, const CColSphere &sphere, CColPoint &colPoint,
                                   float &fCollisionRatio)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitudeSqr = vecDirection.MagnitudeSqr();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;
    float fDistance = DotProduct(vec, vecDirection);  // the PS2's operand order (120654)

    float b = -fDistance;
    float c = vec.MagnitudeSqr() - CMaths::Sqr(sphere.m_fRadius);
    float d = CMaths::Sqr(b) - fMagnitudeSqr * c;

    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / fMagnitudeSqr;

    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;

    if (fRatio < fCollisionRatio)
    {
        CVector vecPosition = line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * fRatio;
        CVector vecNormal = vecPosition - sphere.m_vecCentre;
        vecNormal.Normalise();
        colPoint.SetPosition(vecPosition);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataB(sphere.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fRatio;
        ms_iProcessLineNumCrossings += 2;
        return true;
    }
    return false;
}

bool CCollision::TestLineBox_DW(const CColLine &line, const CBox &box)
{
    // One element per line, as the DWARF's inlined operator- calls (lines 2208-2211) have them: the order sets the
    // order of the loads, and so Reassociate's ranks (rd.z * r in the x block).
    // clang-format off
    CVector d[4] = {box.m_vecMax - line.m_vecStart,
                    line.m_vecStart - box.m_vecMin,
                    box.m_vecMax - line.m_vecEnd,
                    line.m_vecEnd - box.m_vecMin};
    // clang-format on

    // An outcode per point from the differences' sign bits: a bit per box face the point is outside (bit 0: x below
    // the minimum, bit 1: above the maximum, then y and z). Both points outside one face: no hit; either inside the
    // box: a hit; otherwise the line is tested against each face it crosses. The PS2's shifts each sign bit into place
    // on its own (120890; PC masks and shifts them down together); p[] is d's floats in order
    uint32 *p = (uint32 *)d;
    int32 s = (p[0] >> 31) << 1 | (p[1] >> 31) << 3 | (p[2] >> 31) << 5 | (p[3] >> 31) | (p[4] >> 31) << 2 |
              (p[5] >> 31) << 4;
    int32 e = (p[6] >> 31) << 1 | (p[7] >> 31) << 3 | (p[8] >> 31) << 5 | (p[9] >> 31) | (p[10] >> 31) << 2 |
              (p[11] >> 31) << 4;
    if (s & e)
        return false;
    if (s * e == 0)
        return true;
    int32 b = s | e;
    CVector rd = line.m_vecEnd - line.m_vecStart;
    float r, x, y, z, recip;

    if (b & (LINEBOX_OUT_MIN_X | LINEBOX_OUT_MAX_X))
    {
        recip = 1.0f / rd.x;
        if (b & LINEBOX_OUT_MIN_X)
        {
            r = d[1].x * -recip;
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_X)
        {
            r = d[0].x * recip;
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & (LINEBOX_OUT_MIN_Y | LINEBOX_OUT_MAX_Y))
    {
        recip = 1.0f / rd.y;
        if (b & LINEBOX_OUT_MIN_Y)
        {
            r = d[1].y * -recip;
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_Y)
        {
            r = d[0].y * recip;
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & (LINEBOX_OUT_MIN_Z | LINEBOX_OUT_MAX_Z))
    {
        recip = 1.0f / rd.z;
        if (b & LINEBOX_OUT_MIN_Z)
        {
            r = d[1].z * -recip;
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
        if (b & LINEBOX_OUT_MAX_Z)
        {
            r = d[0].z * recip;
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
    }
    return false;
}

// inline on the PS2: every call is inlined and the game has no copy of its own (TestLineOfSight, 1217e0)
inline bool CCollision::TestLineBox(const CColLine &line, const CBox &box)
{
    bool res = TestLineBox_DW(line, box);
    return res;
}

bool CCollision::TestVerticalLineBox(const CColLine &Line, const CBox &box)
{
    float MinZ, MaxZ;

    if (Line.m_vecStart.x > box.m_vecMin.x && Line.m_vecStart.y > box.m_vecMin.y &&
        Line.m_vecStart.x < box.m_vecMax.x && Line.m_vecStart.y < box.m_vecMax.y)
    {
        if (Line.m_vecStart.z < Line.m_vecEnd.z)
        {
            MinZ = Line.m_vecStart.z;
            MaxZ = Line.m_vecEnd.z;
        }
        else
        {
            MinZ = Line.m_vecEnd.z;
            MaxZ = Line.m_vecStart.z;
        }

        if (MinZ > box.m_vecMax.z || MaxZ < box.m_vecMin.z)
            return false;

        return true;
    }
    return false;
}

// each face's position and normal are set before its ratio on the PS2 (0x120D60's registers)
bool CCollision::ProcessLineBox(const CColLine &line, const CColBox &box, CColPoint &colPoint, float &fCollisionRatio)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float fFinalRatio = 1.0f;

    if (line.m_vecStart.x > box.m_vecMin.x && line.m_vecStart.y > box.m_vecMin.y &&
        line.m_vecStart.z > box.m_vecMin.z && line.m_vecStart.x < box.m_vecMax.x &&
        line.m_vecStart.y < box.m_vecMax.y && line.m_vecStart.z < box.m_vecMax.z)
    {
        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings++;

        CalculateColPointInsideBox(box, line.m_vecStart, colPoint);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDataB(box.m_data);
        fCollisionRatio = 0.0f;
        return true;
    }

    float fDistance1 = box.m_vecMin.x - line.m_vecStart.x;
    float fDistance2 = box.m_vecMin.x - line.m_vecEnd.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(box.m_vecMin.x, y, z);
                vecFinalNormal = CVector(-1.0f, 0.0f, 0.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    fDistance1 = line.m_vecStart.x - box.m_vecMax.x;
    fDistance2 = line.m_vecEnd.x - box.m_vecMax.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(box.m_vecMax.x, y, z);
                vecFinalNormal = CVector(1.0f, 0.0f, 0.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    fDistance1 = box.m_vecMin.y - line.m_vecStart.y;
    fDistance2 = box.m_vecMin.y - line.m_vecEnd.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(x, box.m_vecMin.y, z);
                vecFinalNormal = CVector(0.0f, -1.0f, 0.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    fDistance1 = line.m_vecStart.y - box.m_vecMax.y;
    fDistance2 = line.m_vecEnd.y - box.m_vecMax.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(x, box.m_vecMax.y, z);
                vecFinalNormal = CVector(0.0f, 1.0f, 0.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    fDistance1 = box.m_vecMin.z - line.m_vecStart.z;
    fDistance2 = box.m_vecMin.z - line.m_vecEnd.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(x, y, box.m_vecMin.z);
                vecFinalNormal = CVector(0.0f, 0.0f, -1.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    fDistance1 = line.m_vecStart.z - box.m_vecMax.z;
    fDistance2 = line.m_vecEnd.z - box.m_vecMax.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                vecFinalPosition = CVector(x, y, box.m_vecMax.z);
                vecFinalNormal = CVector(0.0f, 0.0f, 1.0f);
                fFinalRatio = fRatio;
            }
        }
    }

    if (fFinalRatio < fCollisionRatio)
    {
        colPoint.SetPosition(vecFinalPosition);
        colPoint.SetNormal(vecFinalNormal);
        colPoint.SetDataB(box.m_data);
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fFinalRatio;

        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings += 2;
        else
            ms_iProcessLineNumCrossings++;
        return true;
    }
    return false;
}

bool CCollision::Test2DLineAgainst2DLine(float Start1X, float Start1Y, float Delta1X, float Delta1Y, float Start2X,
                                         float Start2Y, float Delta2X, float Delta2Y)
{
    float DotPr1 = (Start2X - Start1X) * Delta1Y - (Start2Y - Start1Y) * Delta1X;
    float DotPr2 = (Start2X - Start1X + Delta2X) * Delta1Y - (Start2Y - Start1Y + Delta2Y) * Delta1X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    DotPr1 = (Start1X - Start2X) * Delta2Y - (Start1Y - Start2Y) * Delta2X;
    DotPr2 = (Start1X - Start2X + Delta1X) * Delta2Y - (Start1Y - Start2Y + Delta1Y) * Delta2X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    return true;
}

// The PS2's planes keep no principal axis (ColTriangle.h): worked out here from the normal as PC's
// CColTrianglePlane::Set does, for the triangle tests below (not the PS2's code: it tests with PointInPoly)
static ePrincipalAxis GetPrincipalAxis(const CVector &normal)
{
    if (ABS(normal.x) > ABS(normal.y) && ABS(normal.x) > ABS(normal.z))
        return normal.x > 0.0f ? COLTRIANGLE_AXIS_POSX : COLTRIANGLE_AXIS_NEGX;
    if (ABS(normal.y) > ABS(normal.z))
        return normal.y > 0.0f ? COLTRIANGLE_AXIS_POSY : COLTRIANGLE_AXIS_NEGY;
    return normal.z > 0.0f ? COLTRIANGLE_AXIS_POSZ : COLTRIANGLE_AXIS_NEGZ;
}

// The macro's parentheses round each vertex's quotient in the switch give the original's scheduling: without them cl
// copies fInterA and fInterB after the third vertex's loads, where the original does it between the second and third
bool CCollision::TestLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                  const CColTrianglePlane &plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) /
                  (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (GetPrincipalAxis(normal))
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        return true;
    }
    return false;
}

// ProcessLineOfSight and ProcessVerticalLine only match with its body visible. As in TestLineTriangle, the
// parentheses DECOMPRESS_COL_COORD puts round the vertices' quotients set the scheduling of the switch's cases
bool CCollision::ProcessLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                     const CColTriangle &triangle, const CColTrianglePlane &plane, CColPoint &colPoint,
                                     float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) /
                  (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (GetPrincipalAxis(normal))
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].z);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].z);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].z);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].x);
            fVertex1B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex1].y);
            fVertex3A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].x);
            fVertex3B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex2].y);
            fVertex2A = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].x);
            fVertex2B = DECOMPRESS_COL_COORD(aVectors[triangle.m_nIndex3].y);
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        if (t < fCollisionRatio)
        {
            colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
            colPoint.SetNormal(normal);
            colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
            colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingB(triangle.m_nLighting);
            colPoint.SetSurfaceTypeA(0);
            colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

            if (pStoredPoly)
            {
                DecompressTranslationVector((CVector &)pStoredPoly->V1, aVectors[triangle.m_nIndex1]);
                DecompressTranslationVector((CVector &)pStoredPoly->V2, aVectors[triangle.m_nIndex2]);
                DecompressTranslationVector((CVector &)pStoredPoly->V3, aVectors[triangle.m_nIndex3]);
                pStoredPoly->bValidPolyStored = true;
                pStoredPoly->lighting = triangle.m_nLighting;
            }

            fCollisionRatio = t;
            return true;
        }
    }
    return false;
}

// Defined ahead of ProcessLineOfSight and ProcessVerticalLine, as Android has it and as its address (417730) is, so
// that its static matrix and guard come out first, at the original's 965960 and 9659a8 (PC #3750). Equivalent: every
// instruction is the original's but four surface-type loads, where the original has base and index the other way
// round (movzx eax, [edi + edx + 0x10] for cl's [edx + edi + 0x10]). The cracked exe (deps/game/gta_sa.exe) starts
// this function with a jmp into .HOODLUM and has other bytes at each of the four, so they were put back by hand and no
// source change fixes them

// How the VU0 code below is written. Metrowerks 3.0b52 keeps a per-function asm state: an asm volatile's first
// instruction sets 0x80 in it, `.set noreorder` sets 0x4088 and `.set reorder` clears 0x4088 (0x80 included), each
// directive starting a new basic block, and every block holding an asm instruction takes the state on. A block with
// 0x80 gets no CSE, copy propagation or zero-extension elimination (lhu then andi 0xffff), one with 0x4000 no
// delay-slot filling and one with 0x8 no scheduling; an asm holding vcallms or vcallmsr sets 0x80 on its own block. (So
// a volatile asm starts a block only when the state hasn't 0x80: once one has set it, until a `.set reorder`, any asm
// lands in the current block, which takes the 0x80 on with the C code around it.) One placement fits every VU0
// collision function: each macro below that reads or writes VU0's data for the microprograms is a `.set noreorder` ...
// `.set reorder` pair (LOAD_COL_QUADS with its first vertex ahead of it), the microprograms' starts included, which end
// in their vcallms. So a triangle's loads are a noreorder block of their own (the plane's address worked out again
// after the triangle's, 1227b4, 123814); a start's operands are worked out in the block before it and a spilled one is
// reloaded in the start's block, after them (ProcessColModels' aQuads ahead of the sphere's reload, 1247bc); the code
// after a start is scheduled (ProcessVerticalLineTriangles' pLastTriangle copy between the 1/128's lui and mtc1,
// 122800, and ProcessColModels' 1.0e24f's ori in the loop jump's delay slot, 1247f8); and a result read keeps its hit
// test's delay slot empty (1234f0) and gives the code after it its CSE back (SphereCastVersusVsPoly, 128d60). The one
// plain start is TestSphereTriangle's, whose result read follows it straight away: its block has the vcallms's 0x80
// (sp+0 worked out again, 1270ac), where a noreorder start's `.set reorder` with nothing after it but the read's `.set
// noreorder` leaves the start and the read one scheduled block (the cfc2 ahead of the vcallms). Only the result reads
// are volatile: with no volatile asm in a function the loops get strength-reduced and rotated (pointer induction
// variables, a guard before the loop), which the game's aren't. Metrowerks reads a '.' after a register operand as a VU
// field suffix, so `.set reorder` can't follow an operand in one string and is an asm of its own. The directives are
// only ever written in asm, so this is the original's VU0 code as asm, not a stand-in for C

// A triangle's three vertices and its plane loaded as VU0's integer quadwords (each 16 bits sign-extended to 32: the
// vertices' w is the plane's x, unused) for its line-triangle microprogram. The vertices' addresses are worked out
// third first (121488), and the loop of the PS2's ProcessLineOfSight (121cd0) loads a triangle the same way.
// LOAD_COL_QUADS takes the vertex indices themselves, as ProcessColModels has them in its triangle lists (and A's
// triangles, 126408), and works out the plane's address first (124800). Its first vertex's asm comes before the
// noreorder block, so it joins the block of the addresses: where an earlier asm volatile (TransformPoint) has left the
// state's 0x80 set, that block takes it on and gets no CSE, so the spilled aTriangleIndicesB is reloaded for each index
// (1246f4) and A's indices keep their andi (126408); after a `.set reorder` the block keeps its CSE (124800). Which of
// the other three vertices' asm opens the noreorder block doesn't show in the code. Each asm writes its quadword
// straight into aQuads: one quadword local for the four is one value live across them all, where ProcessColModels
// gives the plane's quadword a register of its own (v0, 1247b4). LOAD_COL_QUADS declares pPlane after the vertices'
// pointers though it works out its address first, which numbers it above them (ProcessColModels' line loop has the
// plane's address in t3, pV3's in t4, 125ed4). Real names unknown
#define LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, triangle, plane)                                                     \
    {                                                                                                                  \
        const CollisionVector *pV1, *pV2, *pV3;                                                                        \
        pV3 = &aVectors[(triangle).m_nIndex3];                                                                         \
        pV2 = &aVectors[(triangle).m_nIndex2];                                                                         \
        pV1 = &aVectors[(triangle).m_nIndex1];                                                                         \
        asm(".set noreorder\n\t"                                                                                       \
            "lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"               \
            : "=r"((aQuads)[0]) : "r"(pV1) : "$8", "$9", "$10");                                                       \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"             \
            : "=r"((aQuads)[1]) : "r"(pV2) : "$8", "$9", "$10");                                                       \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"             \
            : "=r"((aQuads)[2]) : "r"(pV3) : "$8", "$9", "$10");                                                       \
        const CColTrianglePlane *pPlane = &(plane);                                                                    \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tlh $11, 6(%1)\n\t"               \
            "pextlw $11, $11, $9\n\tpextlw %0, $11, $10"                                                               \
            : "=r"((aQuads)[3]) : "r"(pPlane) : "$8", "$9", "$10", "$11");                                             \
        asm(".set reorder");                                                                                           \
    }
#define LOAD_COL_QUADS(aQuads, aVectors, index1, index2, index3, plane)                                                \
    {                                                                                                                  \
        const CollisionVector *pV1, *pV2, *pV3;                                                                        \
        const CColTrianglePlane *pPlane = &(plane);                                                                    \
        pV3 = &aVectors[index3];                                                                                       \
        pV2 = &aVectors[index2];                                                                                       \
        pV1 = &aVectors[index1];                                                                                       \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"             \
            : "=r"((aQuads)[0]) : "r"(pV1) : "$8", "$9", "$10");                                                       \
        asm(".set noreorder\n\t"                                                                                       \
            "lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"               \
            : "=r"((aQuads)[1]) : "r"(pV2) : "$8", "$9", "$10");                                                       \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tpextlw %0, $9, $10"             \
            : "=r"((aQuads)[2]) : "r"(pV3) : "$8", "$9", "$10");                                                       \
        asm("lh $8, 0(%1)\n\tlh $10, 4(%1)\n\tpextlw $10, $10, $8\n\tlh $9, 2(%1)\n\tlh $11, 6(%1)\n\t"               \
            "pextlw $11, $11, $9\n\tpextlw %0, $11, $10"                                                               \
            : "=r"((aQuads)[3]) : "r"(pPlane) : "$8", "$9", "$10", "$11");                                             \
        asm(".set reorder");                                                                                           \
    }

// LOAD_COL_TRIANGLE_QUADS as a call of its own, TestSphereTriangle's: Metrowerks' auto-inliner counts a function's
// statements before inlining (an inline call is one, a macro's block all of its own; over 15 and it isn't inlined), and
// the game inlines TestSphereTriangle into SphereCastVersusVsPoly (128d44, 1299dc). Real name unknown
inline void LoadColTriangleQuads(RwUInt128 *aQuads, const CollisionVector *aVectors, const CColTriangle &triangle,
                                 const CColTrianglePlane &plane)
{
    LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, triangle, plane);
}

// Starts VU0's line-triangle microprogram (at 0x20) on the line and a triangle's quadwords: vf12 and vf13 the line,
// vf14-vf17 the triangle. A noreorder block of its own like the loads, so the addresses its operands need are worked
// out in the block before it and a spilled operand's reload lands after them, unscheduled (ProcessColModels' line end
// and aQuads ahead of the line's reload, 125e58). Real name unknown
#define START_LINE_TRIANGLE_TEST(pStart, pEnd, pQuads)                                                                 \
    asm(".set noreorder\n\t"                                                                                           \
        "lqc2 $vf12, 0(%0)\n\tlqc2 $vf13, 0(%1)\n\tlqc2 $vf14, 0(%2)\n\tlqc2 $vf15, 16(%2)\n\t"                        \
        "lqc2 $vf16, 32(%2)\n\tlqc2 $vf17, 48(%2)\n\tvcallms 0x20"                                                     \
        : : "r"(pStart), "r"(pEnd), "r"(pQuads));                                                                      \
    asm(".set reorder")

inline void StartLineTriangleTest(const CColLine &line, const RwUInt128 *pQuads)
{
    const CVector *pStart = &line.m_vecStart;
    const CVector *pEnd = &line.m_vecEnd;
    START_LINE_TRIANGLE_TEST(pStart, pEnd, pQuads);
}

// Whether the line hit the last triangle started, once VU0 has finished with it (vi1). Real name unknown
inline int32 LineTriangleTestResult()
{
    int32 result;
    asm volatile(".set noreorder\n\tcfc2.i %0, $vi1" : "=r"(result));
    asm(".set reorder");
    return result;
}

// Starts VU0's sphere-triangle microprogram (at 0x3a0) on a sphere's quadword (the centre, the radius as w: vf12) and
// a triangle's quadwords (vf14-vf17), a noreorder block of its own as the line's (ProcessColModels' aQuads ahead of the
// sphere's reload, 1247bc, 125568, 125890). Real name unknown
#define SPHERE_TRIANGLE_TEST_START                                                                                     \
    "lqc2 $vf12, 0(%0)\n\tlqc2 $vf14, 0(%1)\n\tlqc2 $vf15, 16(%1)\n\tlqc2 $vf16, 32(%1)\n\t"                           \
    "lqc2 $vf17, 48(%1)\n\tvcallms 0x3a0"

inline void StartSphereTriangleTest(const CVuVector &sphere, const RwUInt128 *pQuads)
{
    const CVuVector *pSphere = &sphere;
    asm(".set noreorder\n\t" SPHERE_TRIANGLE_TEST_START : : "r"(pSphere), "r"(pQuads));
    asm(".set reorder");
}

// The PS2's triangle loop (121430), TestLineOfSight's from start up to end: each triangle is loaded while VU0 tests
// the one before. The first one found starts the second loop on itself, which starts it again. Real name unknown.
// The result tests leave each conditional branch's delay slot empty (1216c4, 121720).
bool CCollision::TestLineTriangles(const CColLine &line, CCollisionData *pColData, int32 start, int32 end,
                                   bool bSeeThroughStuff, bool bShootThroughStuff)
{
    CollisionVector *aVectors = pColData->m_pTriCompressedVectorArray;
    CColTrianglePlane *aPlanes = pColData->m_pTrianglePlaneArray;
    CColTriangle *aTriangles = pColData->m_pTriangleArray;
    CColTriangle *pLastTriangle = NULL;
    RwUInt128 aQuads[4];
    int32 i;

    for (i = start; i < end; i++)
    {
        CColTriangle *pTriangle = &aTriangles[i];
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pTriangle->m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pTriangle->m_nSurfaceType))
            continue;
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        StartLineTriangleTest(line, aQuads);
        pLastTriangle = pTriangle;
        break;
    }
    for (; i < end; i++)
    {
        CColTriangle *pTriangle = &aTriangles[i];
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pTriangle->m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pTriangle->m_nSurfaceType))
            continue;
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        if (LineTriangleTestResult())
            return true;
        StartLineTriangleTest(line, aQuads);
        pLastTriangle = pTriangle;
    }
    if (pLastTriangle)
    {
        if (LineTriangleTestResult())
            return true;
    }
    return false;
}

// The PS2's (121770): the line is transformed by VU0 and its triangles tested by TestLineTriangles, a section at a time
// where the model has them (each section's box tested first). The transformed line is two CVuVectors, passed on as a
// CColLine through a cast: with a CColLine local the inlined TestLineSphere generates its dot product's x product first
// and adds y to x (121968 `add.s f3, f5, f3`), through the cast it generates y's first, as the game and the standalone
// copy do (a reference to the cast loads the start through it instead)
bool CCollision::TestLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, bool bSeeThroughStuff,
                                 bool bShootThroughStuff)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    CMatrix matTransform;
    Invert(mat, matTransform);

    CVuVector aLineTransform[2];
    TransformPoints(aLineTransform, 2, matTransform, &line, sizeof(CVuVector));

    if (!TestLineBox(*(CColLine *)aLineTransform, colModel.GetBoundBox()))
        return false;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        if (TestLineSphere(*(CColLine *)aLineTransform, pColData->m_pSphereArray[i]))
            return true;
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        if (TestLineBox(*(CColLine *)aLineTransform, pColData->m_pBoxArray[i]))
            return true;
    }

    CalculateTrianglePlanes(pColData);

    if (pColData->m_nNoOfTriangles)
    {
        if (pColData->m_useColModelSections)
        {
            for (int32 i = 0; i < pColData->GetNoOfColModelSections(); i++)
            {
                const CColModelSection &section = pColData->GetColModelSection(i);
                if (TestLineBox(*(CColLine *)aLineTransform, section.bb) &&
                    TestLineTriangles(*(CColLine *)aLineTransform, pColData, section.startIndex, section.endIndex + 1,
                                      bSeeThroughStuff, bShootThroughStuff))
                    return true;
            }
        }
        else
            return TestLineTriangles(*(CColLine *)aLineTransform, pColData, 0, pColData->m_nNoOfTriangles,
                                     bSeeThroughStuff, bShootThroughStuff);
    }
    return false;
}


// Invented name. VU0 returns the hit position in vf1, normal in vf2 and ratio in vf3.x (0x00121F94).
inline bool StoreLineTriangleHit(const CColTriangle &triangle, CColPoint &colPoint, float &ratio)
{
    CVuVector point, normal;
    float hitRatio;
    int32 hit;
    CVuVector *pPoint = &point;
    CVuVector *pNormal = &normal;
    float *pRatio = &hitRatio;
    // asm in the original too: the game's noreorder block opens at these moves (see LOAD_COL_TRIANGLE_QUADS)
    asm volatile(".set noreorder\n\tcfc2.i %0, $vi1\n\tsqc2 $vf1, 0(%1)\n\tsqc2 $vf2, 0(%2)\n\tqmfc2.ni $12, $vf3\n\t"
                 "sw $12, 0(%3)"
                 : "=r"(hit) : "r"(pPoint), "r"(pNormal), "r"(pRatio) : "$12", "memory");
    asm(".set reorder");

    if (hit && hitRatio < ratio)
    {
        colPoint.SetPosition(CVector((RwV3d &)point));
        colPoint.SetNormal(CVector((RwV3d &)normal));
        ratio = hitRatio;
        colPoint.SetSurfaceTypeA(0);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetLightingB(triangle.m_nLighting);
        return true;
    }
    return false;
}

// Invented name. Processes a range of triangles for the line-of-sight test (0x00121CD0).
void ProcessLineTriangles(const CColLine &line, CCollisionData *pColData, int32 start, int32 end,
                          CColPoint &colPoint, float &ratio, bool bSeeThroughStuff, bool bShootThroughStuff)
{
    CollisionVector *aVectors = pColData->m_pTriCompressedVectorArray;
    CColTrianglePlane *aPlanes = pColData->m_pTrianglePlaneArray;
    CColTriangle *aTriangles = pColData->m_pTriangleArray;
    CColTriangle *pLastTriangle = NULL;
    RwUInt128 aQuads[4];
    int32 i;

    for (i = start; i < end; i++)
    {
        CColTriangle *pTriangle = &aTriangles[i];
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pTriangle->m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pTriangle->m_nSurfaceType))
            continue;
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        StartLineTriangleTest(line, aQuads);
        pLastTriangle = pTriangle;
        break;
    }

    for (; i < end; i++)
    {
        CColTriangle *pTriangle = &aTriangles[i];
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pTriangle->m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pTriangle->m_nSurfaceType))
            continue;
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        if (StoreLineTriangleHit(*pLastTriangle, colPoint, ratio))
            CCollision::ms_iProcessLineNumCrossings++;

        StartLineTriangleTest(line, aQuads);
        pLastTriangle = pTriangle;
    }

    if (pLastTriangle && StoreLineTriangleHit(*pLastTriangle, colPoint, ratio))
        CCollision::ms_iProcessLineNumCrossings++;
}

// The PS2's (1221d0), ProcessVerticalLine's shape: the crossings count is cleared, the line (two CVuVectors) transformed
// by VU0 and cut at the ratio so far, and the triangles processed by ProcessLineTriangles a section at a time where the
// model has them
bool CCollision::ProcessLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                    float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    ms_iProcessLineNumCrossings = 0;

    int32 i;

    CMatrix matTransform;
    Invert(mat, matTransform);

    CVuVector aLineTransform[2];
    TransformPoints(aLineTransform, 2, matTransform, &line, sizeof(CVuVector));
    if (fCollisionRatio < 1.0f)
    {
        aLineTransform[1] = aLineTransform[0] + (aLineTransform[1] - aLineTransform[0]) * fCollisionRatio;
    }

    if (!TestLineBox(*(CColLine *)aLineTransform, colModel.GetBoundBox()))
        return false;

    float fRatio = 1.0f;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(*(CColLine *)aLineTransform, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(*(CColLine *)aLineTransform, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(&colModel);

    if (pColData->m_nNoOfTriangles)
    {
        if (pColData->m_useColModelSections)
        {
            for (i = 0; i < pColData->GetNoOfColModelSections(); i++)
            {
                const CColModelSection &section = pColData->GetColModelSection(i);
                if (TestLineBox(*(CColLine *)aLineTransform, section.bb))
                    ProcessLineTriangles(*(CColLine *)aLineTransform, pColData, section.startIndex,
                                         section.endIndex + 1, colPoint, fRatio, bSeeThroughStuff, bShootThroughStuff);
            }
        }
        else
            ProcessLineTriangles(*(CColLine *)aLineTransform, pColData, 0, pColData->m_nNoOfTriangles, colPoint,
                                 fRatio, bSeeThroughStuff, bShootThroughStuff);
    }

    if (fRatio < 1.0f)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        fCollisionRatio *= fRatio;
        return true;
    }
    return false;
}

// The PS2's (1226f0): ProcessLineTriangles' loop with no surface checks, each hit also storing the triangle's vertices
// in the poly for IsStoredPolyStillValidVerticalLine. Real name unknown. The plane's address is worked out again
// (1227b4, 1228b4) in the loads' noreorder block, and the first start's block is scheduled (pLastTriangle's copy
// between the 1/128's lui and mtc1, 122800): see LOAD_COL_TRIANGLE_QUADS
void CCollision::ProcessVerticalLineTriangles(const CColLine &line, CCollisionData *pColData, int32 start, int32 end,
                                              CColPoint &colPoint, float &fCollisionRatio,
                                              CStoredCollPoly *pStoredPoly)
{
    CollisionVector *aVectors = pColData->m_pTriCompressedVectorArray;
    CColTrianglePlane *aPlanes = pColData->m_pTrianglePlaneArray;
    CColTriangle *aTriangles = pColData->m_pTriangleArray;
    RwUInt128 aQuads[4];
    CColTriangle *pLastTriangle;
    CColTriangle *pTriangle = &aTriangles[start];
    int32 i;

    LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[start]);
    StartLineTriangleTest(line, aQuads);
    pLastTriangle = pTriangle;

    for (i = start + 1; i < end; i++)
    {
        pTriangle = &aTriangles[i];
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        bool bHit = StoreLineTriangleHit(*pLastTriangle, colPoint, fCollisionRatio);
        StartLineTriangleTest(line, aQuads);
        if (bHit)
        {
            DecompressTranslationVector((CVector &)pStoredPoly->V1, aVectors[pLastTriangle->m_nIndex1]);
            DecompressTranslationVector((CVector &)pStoredPoly->V2, aVectors[pLastTriangle->m_nIndex2]);
            DecompressTranslationVector((CVector &)pStoredPoly->V3, aVectors[pLastTriangle->m_nIndex3]);
            pStoredPoly->lighting = pLastTriangle->m_nLighting;
            pStoredPoly->bValidPolyStored = true;
        }
        pLastTriangle = pTriangle;
    }

    if (StoreLineTriangleHit(*pLastTriangle, colPoint, fCollisionRatio))
    {
        DecompressTranslationVector((CVector &)pStoredPoly->V1, aVectors[pLastTriangle->m_nIndex1]);
        DecompressTranslationVector((CVector &)pStoredPoly->V2, aVectors[pLastTriangle->m_nIndex2]);
        DecompressTranslationVector((CVector &)pStoredPoly->V3, aVectors[pLastTriangle->m_nIndex3]);
        pStoredPoly->lighting = pLastTriangle->m_nLighting;
        pStoredPoly->bValidPolyStored = true;
    }
}

// Nothing calls it here. It matches with the parentheses DecompressTranslationVector puts round each quotient
bool CCollision::ProcessVerticalLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                             const CColTriangle &triangle, const CColTrianglePlane &plane,
                                             CColPoint &colPoint, float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector vec1, vec2, vec3;

    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    if (line.m_vecStart.x < vec1.x)
    {
        if (line.m_vecStart.x < vec2.x && line.m_vecStart.x < vec3.x)
            return false;
    }
    else
    {
        if (line.m_vecStart.x > vec2.x && line.m_vecStart.x > vec3.x)
            return false;
    }

    if (line.m_vecStart.y < vec1.y)
    {
        if (line.m_vecStart.y < vec2.y && line.m_vecStart.y < vec3.y)
            return false;
    }
    else
    {
        if (line.m_vecStart.y > vec2.y && line.m_vecStart.y > vec3.y)
            return false;
    }

    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(line.m_vecStart, normal) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(line.m_vecEnd, normal) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 <= 0.0f)
    {
        float ZDelta = line.m_vecEnd.z - line.m_vecStart.z;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / (c * ZDelta);

        CVector vecInter = line.m_vecStart;
        vecInter.z += ZDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex2A, fVertex2B, fVertex3A, fVertex3B;
        switch (GetPrincipalAxis(normal))
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex3A = vec2.y;
            fVertex3B = vec2.z;
            fVertex2A = vec3.y;
            fVertex2B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex2A = vec2.y;
            fVertex2B = vec2.z;
            fVertex3A = vec3.y;
            fVertex3B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex3A = vec2.z;
            fVertex3B = vec2.x;
            fVertex2A = vec3.z;
            fVertex2B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex2A = vec2.z;
            fVertex2B = vec2.x;
            fVertex3A = vec3.z;
            fVertex3B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex3A = vec2.x;
            fVertex3B = vec2.y;
            fVertex2A = vec3.x;
            fVertex2B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex2A = vec2.x;
            fVertex2B = vec2.y;
            fVertex3A = vec3.x;
            fVertex3B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex3A - fVertex2A) * (fInterB - fVertex2B) - (fVertex3B - fVertex2B) * (fInterA - fVertex2A)) < 0.0f)
            return false;

        if (t < fCollisionRatio)
        {
            colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
            colPoint.SetNormal(normal);
            colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
            colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
            colPoint.SetLightingB(triangle.m_nLighting);
            colPoint.SetSurfaceTypeA(0);
            colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

            if (pStoredPoly)
            {
                pStoredPoly->V1 = vec1;
                pStoredPoly->V2 = vec2;
                pStoredPoly->V3 = vec3;
                pStoredPoly->bValidPolyStored = true;
                pStoredPoly->lighting = triangle.m_nLighting;
            }

            fCollisionRatio = t;
            return true;
        }
    }
    return false;
}

// The PS2's (122d30): the line is transformed by VU0 and cut at the ratio so far, the spheres and boxes tested with no
// surface checks, and the triangles by ProcessVerticalLineTriangles a section at a time where the model has them.
// The line is two CVuVectors (TestLineOfSight's): the cut converts each into a CVector temporary for the operators,
// and the reference bindings' addresses, generated between each copy and the operator reading it, keep the back end's
// peephole from forwarding the copies' last stores (CONTRIBUTING.md, Forwarding a store to a load), so every
// component is read back from memory as in the game (122e08); a CColLine with `(RwV3d &)` casts forwards the end's and
// the second start copy's z
bool CCollision::ProcessVerticalLine(const CColLine &Line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                     float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff,
                                     CStoredCollPoly *pStoredPoly)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    float fRatio;
    CMatrix matTransform;
    CStoredCollPoly TempStoredPoly;
    CVuVector aTempLine[2];
    int32 i;

    Invert(mat, matTransform);
    TransformPoints(aTempLine, 2, matTransform, &Line, sizeof(CVuVector));
    if (fCollisionRatio < 1.0f)
    {
        aTempLine[1] = aTempLine[0] + (aTempLine[1] - aTempLine[0]) * fCollisionRatio;
    }

    if (!TestLineBox(*(CColLine *)aTempLine, colModel.GetBoundBox()))
        return false;

    fRatio = 1.0f;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        ProcessLineSphere(*(CColLine *)aTempLine, pColData->m_pSphereArray[i], colPoint, fRatio);

    for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        ProcessLineBox(*(CColLine *)aTempLine, pColData->m_pBoxArray[i], colPoint, fRatio);

    CalculateTrianglePlanes(pColData);
    TempStoredPoly.bValidPolyStored = false;

    if (pColData->m_nNoOfTriangles)
    {
        if (pColData->m_useColModelSections)
        {
            for (i = 0; i < pColData->GetNoOfColModelSections(); i++)
            {
                const CColModelSection &section = pColData->GetColModelSection(i);
                if (TestLineBox(*(CColLine *)aTempLine, section.bb))
                    ProcessVerticalLineTriangles(*(CColLine *)aTempLine, pColData, section.startIndex,
                                                 section.endIndex + 1, colPoint, fRatio, &TempStoredPoly);
            }
        }
        else
            ProcessVerticalLineTriangles(*(CColLine *)aTempLine, pColData, 0, pColData->m_nNoOfTriangles, colPoint,
                                         fRatio, &TempStoredPoly);
    }

    if (fRatio < 1.0f)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        if (TempStoredPoly.bValidPolyStored && pStoredPoly)
        {
            *pStoredPoly = TempStoredPoly;
            pStoredPoly->V1 = mat * pStoredPoly->V1;
            pStoredPoly->V2 = mat * pStoredPoly->V2;
            pStoredPoly->V3 = mat * pStoredPoly->V3;
        }
        fCollisionRatio *= fRatio;
        return true;
    }
    return false;
}

// The PS2's (123290): the poly's plane worked out as PC's is, its normal normalised and its offset put in the normal's
// w for VU0's line-triangle microprogram (at 0x68), which also gives the intersection. A miss leaves the poly stored.
// The result is read as the collision loops read theirs (see LOAD_COL_TRIANGLE_QUADS): its noreorder block leaves the
// hit test's delay slot empty (1234f0)
bool CCollision::IsStoredPolyStillValidVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint,
                                                    CStoredCollPoly *pStoredPoly)
{
    CVuVector vecLineEnd, vecLineStart;
    CVuVector normal;
    CVuVector vecInter;
    float fRatio;
    int32 bHit;

    if (!pStoredPoly->bValidPolyStored)
        return false;

    vecLineStart = CVuVector(vecStart);
    vecLineEnd = CVuVector(vecStart);
    vecLineEnd.z = zEnd;

    normal = CVuVector(CrossProduct(CVector(pStoredPoly->V3) - CVector(pStoredPoly->V1),
                                    CVector(pStoredPoly->V2) - CVector(pStoredPoly->V1)));
    {
        float fRecip = CMaths::RecipSqrt(1.0f, normal.MagnitudeSqr());
        CVuVector *pNormal = &normal;
        asm volatile
        {
            lqc2 vf1, 0(pNormal)
            mfc1 t0, fRecip
            qmtc2.ni t0, vf2
            vmulx.xyz vf1, vf1, vf2x
            sqc2 vf1, 0(pNormal)
        }
    }
    normal.w = normal.x * pStoredPoly->V1.x + normal.y * pStoredPoly->V1.y + normal.z * pStoredPoly->V1.z;

    // pStart before pNormal: Metrowerks numbers a register variable at its declaration and colours the later
    // numbers first, so pNormal ($a1) is coloured before pStart ($a2) at 123470
    const CVuVector *pStart = &vecLineStart;
    CVuVector *pNormal;
    {
        const CVuVector *pEnd = &vecLineEnd;
        const CVuVector *pV1 = &pStoredPoly->V1;
        const CVuVector *pV2 = &pStoredPoly->V2;
        pNormal = &normal;
        const CVuVector *pV3 = &pStoredPoly->V3;
        asm volatile
        {
            lqc2 vf12, 0(pStart)
            lqc2 vf13, 0(pEnd)
            lqc2 vf14, 0(pV1)
            lqc2 vf15, 0(pV2)
            lqc2 vf16, 0(pV3)
            lqc2 vf17, 0(pNormal)
            vcallms 0x68
        }
    }
    {
        CVuVector *pInter = &vecInter;
        float *pRatio = &fRatio;
        asm volatile(".set noreorder\n\tcfc2.i %0, $vi1\n\tsqc2 $vf1, 0(%1)\n\tsqc2 $vf2, 0(%2)\n\t"
                     "qmfc2.ni $12, $vf3\n\tsw $12, 0(%3)"
                     : "=r"(bHit) : "r"(pInter), "r"(pNormal), "r"(pRatio) : "$12", "memory");
        asm(".set reorder");
    }
    if (bHit)
    {
        colPoint.SetPosition(CVector(vecInter));
        return true;
    }
    return false;
}

// The PS2's (123550): the colpoint's position and normal transformed by VU0, the wheel offset worked out on the
// transformed position's own x and y
bool ProcessDiscCollision(CColPoint &tempTriCol, const CMatrix &matBA, const CColDisk &disk, CColPoint &colPoint,
                          bool &lineCollision, float &lineRatio, CColPoint &lineColPoint)
{
    CVuVector vecTempColPt, vecTempColNorm;
    bool bCollided = false;
    float fWheelOffsetCalc;

    // VU0 transforms of the colpoint's quadwords (123568)
    {
        CVuVector *pOut = &vecTempColPt;
        const CVector *pIn = &tempTriCol.GetPosition();
        const CMatrix *pM = &matBA;
        asm volatile
        {
            lqc2 vf1, 0(pIn)
            lqc2 vf2, 0(pM)
            lqc2 vf3, 0x10(pM)
            lqc2 vf4, 0x20(pM)
            lqc2 vf5, 0x30(pM)
            vmulax.xyz ACC, vf2, vf1x
            vmadday.xyz ACC, vf3, vf1y
            vmaddaz.xyz ACC, vf4, vf1z
            vmaddw.xyz vf6, vf5, vf0w
            sqc2 vf6, 0(pOut)
        }
    }
    {
        const CVector *pIn = &tempTriCol.GetNormal();
        CVuVector *pOut = &vecTempColNorm;
        const CMatrix *pM = &matBA;
        asm volatile
        {
            lqc2 vf1, 0(pIn)
            lqc2 vf2, 0(pM)
            lqc2 vf3, 0x10(pM)
            lqc2 vf4, 0x20(pM)
            vmulax.xyz ACC, vf2, vf1x
            vmadday.xyz ACC, vf3, vf1y
            vmaddz.xyz vf6, vf4, vf1z
            sqc2 vf6, 0(pOut)
        }
    }

    if (CMaths::Abs(DotProduct((CVector &)vecTempColNorm, disk.m_vecThickness)) < DISK_NORM_DOTPROD_LIM &&
        CMaths::Abs(DotProduct((CVector &)vecTempColPt - disk.m_vecCentre, disk.m_vecThickness)) < disk.m_fThickness)
    {
        vecTempColPt.y -= disk.m_vecCentre.y;
        vecTempColPt.x -= disk.m_vecCentre.x;
        fWheelOffsetCalc = disk.m_fRadius * disk.m_fRadius - vecTempColPt.y * vecTempColPt.y -
                           vecTempColPt.x * vecTempColPt.x;
        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

        if (fWheelOffsetCalc >= lineRatio)
        {
            lineCollision = true;
            lineRatio = fWheelOffsetCalc;
            lineColPoint = tempTriCol;
            lineColPoint.SetDepth(tempTriCol.GetDepth());
        }
    }
    else if (disk.m_data.m_nPieceType < COLPOINT_PIECETYPE_FRONTBIKEWHEEL &&
             tempTriCol.GetDepth() > colPoint.GetDepth())
    {
        colPoint = tempTriCol;
        colPoint.SetDepth(tempTriCol.GetDepth());
        bCollided = true;
        colPoint.SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);
    }
    return bCollided;
}

// The PS2's (123770), ProcessColModels' sphere-triangle loop: VU0's sphere-triangle microprogram (as in
// TestSphereTriangle) on the triangles from start up to end, each loaded while VU0 tests the one before; each hit
// writes the triangle's three vertex indices and its own index, up to max words. Returns the words written. Real name
// unknown. The first plane's address is worked out again from start (123814) in the loads' noreorder block (see
// LOAD_COL_TRIANGLE_QUADS), and n is cleared ahead of the loads (123798)
int32 TestSphereTriangles(int32 *pOut, const CVuVector &sphere, const CollisionVector *aVectors,
                          const CColTriangle *aTriangles, const CColTrianglePlane *aPlanes, int32 start, int32 end,
                          int32 max)
{
    RwUInt128 aQuads[4];
    const CColTriangle *pTriangle = &aTriangles[start];
    const CColTriangle *pLast;
    int32 n;
    int32 i;

    n = 0;
    LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[start]);
    StartSphereTriangleTest(sphere, aQuads);
    for (i = start + 1; i < end; i++)
    {
        pLast = pTriangle;
        pTriangle++;
        LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
        if (LineTriangleTestResult())
        {
            pOut[n + 0] = pLast->m_nIndex1;
            pOut[n + 1] = pLast->m_nIndex2;
            pOut[n + 2] = pLast->m_nIndex3;
            pOut[n + 3] = i - 1;
            n += 4;
        }
        StartSphereTriangleTest(sphere, aQuads);
        if (n >= max)
            return n;
    }
    if (LineTriangleTestResult())
    {
        pOut[n + 0] = pTriangle->m_nIndex1;
        pOut[n + 1] = pTriangle->m_nIndex2;
        pOut[n + 2] = pTriangle->m_nIndex3;
        pOut[n + 3] = end - 1;
        n += 4;
    }
    return n;
}

// ProcessColModels' working set in the scratchpad (0x70000000): the transformed spheres (centre and radius as one
// quadword each), the transformed lines, the index lists, the line hits and the two matrices. The triangle lists hold
// four words a hit: the triangle's three vertex indices and its own index (as TestSphereTriangles writes them). The
// box and triangle lists are B's, then A's. Real names unknown
struct CColModelsScratchpad
{
    CVuVector aSpheresA[MAX_COLMODEL_TEST_SPHERES];
    CVuVector aSpheresB[MAX_COLMODEL_TEST_SPHERES];
    CColLine aLinesA[MAX_COLMODEL_TEST_LINES];
    int32 aSphereIndicesA[MAX_COLMODEL_TEST_SPHERES];
    int32 aSphereIndicesB[MAX_COLMODEL_TEST_SPHERES];
    int32 aBoxIndices[MAX_COLMODEL_TEST_BOXES];
    int32 aTriangleIndices[MAX_COLMODEL_TEST_TRIANGLES * 4];
    bool aCollided[MAX_COLMODEL_TEST_LINES];
    CMatrix matAB;
    CMatrix matBA;
};
#define COLMODELS_SCRATCHPAD ((CColModelsScratchpad *)0x70000000)

// Reads VU0's sphere-triangle result (as StoreLineTriangleHit does the line test's): a hit deeper than the colpoint's
// so far gives it the hit's position and normal and the depth (the sphere's radius less VU0's distance). Real name
// unknown
inline bool StoreSphereTriangleHit(const CColSphere &sphere, CColPoint &colPoint)
{
    CVuVector point, normal;
    float fDepth;
    int32 hit;
    CVuVector *pPoint = &point;
    CVuVector *pNormal = &normal;
    float *pDepth = &fDepth;
    // asm in the original too: the game's noreorder block opens at these moves (see LOAD_COL_TRIANGLE_QUADS)
    asm volatile(".set noreorder\n\tcfc2.i %0, $vi1\n\tsqc2 $vf1, 0(%1)\n\tsqc2 $vf2, 0(%2)\n\tqmfc2.ni $12, $vf3\n\t"
                 "sw $12, 0(%3)"
                 : "=r"(hit) : "r"(pPoint), "r"(pNormal), "r"(pDepth) : "$12", "memory");
    asm(".set reorder");

    if (hit)
    {
        fDepth = sphere.m_fRadius - fDepth;
        if (fDepth > colPoint.GetDepth())
        {
            colPoint.SetPosition(CVector((RwV3d &)point));
            colPoint.SetNormal(CVector((RwV3d &)normal));
            colPoint.SetDepth(fDepth);
            return true;
        }
    }
    return false;
}

// StoreLineTriangleHit without the surfaces: ProcessColModels sets them itself. Real name unknown
inline bool StoreLineTriangleHitPoint(CColPoint &colPoint, float &ratio)
{
    CVuVector point, normal;
    float hitRatio;
    int32 hit;
    CVuVector *pPoint = &point;
    CVuVector *pNormal = &normal;
    float *pRatio = &hitRatio;
    // asm in the original too: the game's noreorder block opens at these moves (see LOAD_COL_TRIANGLE_QUADS)
    asm volatile(".set noreorder\n\tcfc2.i %0, $vi1\n\tsqc2 $vf1, 0(%1)\n\tsqc2 $vf2, 0(%2)\n\tqmfc2.ni $12, $vf3\n\t"
                 "sw $12, 0(%3)"
                 : "=r"(hit) : "r"(pPoint), "r"(pNormal), "r"(pRatio) : "$12", "memory");
    asm(".set reorder");

    if (hit && hitRatio < ratio)
    {
        colPoint.SetPosition(CVector((RwV3d &)point));
        colPoint.SetNormal(CVector((RwV3d &)normal));
        ratio = hitRatio;
        return true;
    }
    return false;
}

// VU0's transform of a quadword-aligned point (w = 1) and vector by a matrix, as ProcessDiscCollision's: VU0 macro code,
// which Metrowerks never emits from C (as TransformPoint in VuVector.h). Real names unknown
inline void TransformAlignedPoint(CVuVector &out, const CMatrix &mat, const CVector &in)
{
    CVuVector *pOut = &out;
    const CVector *pIn = &in;
    const CMatrix *pM = &mat;
    asm volatile
    {
        lqc2 vf1, 0(pIn)
        lqc2 vf2, 0(pM)
        lqc2 vf3, 0x10(pM)
        lqc2 vf4, 0x20(pM)
        lqc2 vf5, 0x30(pM)
        vmulax.xyz ACC, vf2, vf1x
        vmadday.xyz ACC, vf3, vf1y
        vmaddaz.xyz ACC, vf4, vf1z
        vmaddw.xyz vf6, vf5, vf0w
        sqc2 vf6, 0(pOut)
    }
}

inline void TransformAlignedVector(CVuVector &out, const CMatrix &mat, const CVector &in)
{
    const CVector *pIn = &in;
    CVuVector *pOut = &out;
    const CMatrix *pM = &mat;
    asm volatile
    {
        lqc2 vf1, 0(pIn)
        lqc2 vf2, 0(pM)
        lqc2 vf3, 0x10(pM)
        lqc2 vf4, 0x20(pM)
        vmulax.xyz ACC, vf2, vf1x
        vmadday.xyz ACC, vf3, vf1y
        vmaddz.xyz vf6, vf4, vf1z
        sqc2 vf6, 0(pOut)
    }
}

// The PS2's (1239e0): Android's tests, with the spheres and lines transformed by TransformPoints into the scratchpad
// and the triangles tested by VU0 (B's list made by TestSphereTriangles, A's by the same loop written out; each listed
// triangle tested while the next one loads), so no ProcessSphereTriangle or ProcessLineTriangle. The locals are
// declared in the order of the game's spill slots (pMatAB's at 0x220, then bCollided, the sphere pointer, pLine,
// aSpheresA, ...) and saved registers (pSphere's $s1 above j's $s2): see CONTRIBUTING's Metrowerks spilling. Each hit's
// triangle is read before the colpoint's A data is set (the triangle index's load comes first, 1249a8, 126188, 126a90),
// and a disk's pSphere set before pSphereVu (124e2c). Matched 2026-12-22 (from 505 differing instructions, through
// LOAD_COL_QUADS' quadwords, pPlane, the loops' quads pointers and the starts' noreorder blocks). The colourer was the
// last of it, found with mwcc-regalloc --game: in B's sphere loop the address hoisted out of the loop from aQuads
// (sp+0x3e0) took a3 where the game has t5 (1247bc), so the loop's pPlane, pV3 and pV2 took t3-t5 (the game's a3, t3,
// t4, 124824) and the two reloads of aVectorsB (sp+0x150) got different registers and both stayed, where the game gives
// them t0 and the local CSE after allocation keeps one (12483c). The IR optimiser's temporary was pushed in the second
// sweep with 84 neighbours, ahead of pPlane, and popped first as the higher number; a pointer local for the loop's
// starts (TODO below) is numbered below pPlane and gives the game's registers for the whole loop (256 -> 137). The line
// loop's line end (the game's v1, 125e50, behind the loads' temporaries as a hoisted temporary) and A's list loop's
// sphereBoundB and aQuads (the game's a0/v1, 1264c0) are the same story with pointers of their own (-> 8). The last
// eight were each first start's aQuads worked out after the sphere's or line's spill reload, which a noreorder block
// for the start puts back (see StartSphereTriangleTest). A hit's indices are read as aTriangleIndicesB[i + 0] to [i +
// 3], as TestSphereTriangles writes them: the IR optimiser's sum then has the index first (124808, 1255a0), which a
// pointer to the hit (`&aTriangleIndicesB[i]`, `aTriangleIndicesB + i`) doesn't give. `&aQuads[0]` at the starts
// changes nothing, and one pointer for all the starts, the first ones included, is far off (469), as is one ahead of
// the first triangle's loads (232); the disks' triangle loop with one is too (3504 instructions)
int32 CCollision::ProcessColModels(const CMatrix &matA, CColModel &colModelA, const CMatrix &matB, CColModel &colModelB,
                                   CColPoint *aColPoints, CColPoint *aLineColPoints, float *aLineRatios,
                                   bool bReturnAllCollisions)
{
    CMatrix *pMatAB = &COLMODELS_SCRATCHPAD->matAB;
    RwUInt128 aQuads[4];

    CCollisionData *pColDataA = colModelA.GetCollisionData();
    CCollisionData *pColDataB = colModelB.GetCollisionData();

    bool bCollided = false;
    // one variable for every loop's transformed sphere, A's and B's: the game spills them all to one slot (0x200), which
    // a pointer declared in each loop wouldn't share. Name unknown
    CVuVector *pSphereVu;
    CColLine *pLine;
    int32 i, j;
    CColSphere *pSphere;

    if (pColDataA == NULL || pColDataB == NULL)
        return 0;

    Invert(matB, *pMatAB);
    *pMatAB *= matA;

    CVuVector sphereBoundA;
    TransformPoint(sphereBoundA, *pMatAB, colModelA.GetBoundSphere().m_vecCentre);
    sphereBoundA.w = colModelA.GetBoundSphere().m_fRadius;

    if (!TestSphereBox((CSphere &)sphereBoundA, colModelB.GetBoundBox()))
        return 0;

    CVuVector *aSpheresA = COLMODELS_SCRATCHPAD->aSpheresA;
    int32 *aSphereIndicesA = COLMODELS_SCRATCHPAD->aSphereIndicesA;

    if (pColDataA->m_nNoOfSpheres)
    {
        TransformPoints(aSpheresA, pColDataA->m_nNoOfSpheres, *pMatAB, pColDataA->m_pSphereArray, sizeof(CColSphere));
        for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
            aSpheresA[i].w = pColDataA->m_pSphereArray[i].m_fRadius;
    }

    int32 nNoOfSphereIndicesA = 0;
    for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
    {
        if (TestSphereBox((CSphere &)aSpheresA[i], colModelB.GetBoundBox()))
        {
            aSphereIndicesA[nNoOfSphereIndicesA] = i;
            nNoOfSphereIndicesA++;
        }
    }

    CVuVector *aSpheresB = COLMODELS_SCRATCHPAD->aSpheresB;
    int32 *aSphereIndicesB = COLMODELS_SCRATCHPAD->aSphereIndicesB;
    int32 *aBoxIndicesB = COLMODELS_SCRATCHPAD->aBoxIndices;
    int32 *aTriangleIndicesB = COLMODELS_SCRATCHPAD->aTriangleIndices;
    CMatrix *pMatBA = &COLMODELS_SCRATCHPAD->matBA;

    Invert(matA, *pMatBA);
    *pMatBA *= matB;

    int32 nNoOfSphereIndicesB = 0;
    if (pColDataB->m_nNoOfSpheres)
    {
        TransformPoints(aSpheresB, pColDataB->m_nNoOfSpheres, *pMatBA, pColDataB->m_pSphereArray, sizeof(CColSphere));
        for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
            aSpheresB[i].w = pColDataB->m_pSphereArray[i].m_fRadius;

        for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
        {
            if (TestSphereBox((CSphere &)aSpheresB[i], colModelA.GetBoundBox()))
            {
                aSphereIndicesB[nNoOfSphereIndicesB] = i;
                nNoOfSphereIndicesB++;

                if (nNoOfSphereIndicesB >= MAX_COLMODEL_TEST_SPHERES)
                    break;
            }
        }
    }

    if (nNoOfSphereIndicesA == 0 && pColDataA->m_nNoOfLines == 0 && nNoOfSphereIndicesB == 0)
        return 0;

    int32 nNoOfDiskIndicesB = 0;
    if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks)
    {
        TransformPoints(&aSpheresB[pColDataB->m_nNoOfSpheres], pColDataB->m_nNoOfDisks, *pMatBA,
                        pColDataB->m_pDiskArray, sizeof(CColDisk));
        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
            aSpheresB[i + pColDataB->m_nNoOfSpheres].w = pColDataB->m_pDiskArray[i].m_fRadius;

        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
        {
            if (TestSphereBox((CSphere &)aSpheresB[i + pColDataB->m_nNoOfSpheres], colModelA.GetBoundBox()))
            {
                aSphereIndicesB[nNoOfSphereIndicesB] = i + pColDataB->m_nNoOfSpheres;
                nNoOfSphereIndicesB++;
                nNoOfDiskIndicesB++;

                if (nNoOfSphereIndicesB >= MAX_COLMODEL_TEST_SPHERES)
                    break;
            }
        }
    }

    int32 nNoOfBoxIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfBoxes; i++)
    {
        if (TestSphereBox((CSphere &)sphereBoundA, pColDataB->m_pBoxArray[i]))
        {
            aBoxIndicesB[nNoOfBoxIndicesB] = i;
            nNoOfBoxIndicesB++;

            if (nNoOfBoxIndicesB >= MAX_COLMODEL_TEST_BOXES)
                break;
        }
    }

    CalculateTrianglePlanes(pColDataB);
    CollisionVector *aVectorsB = pColDataB->m_pTriCompressedVectorArray;
    CColTrianglePlane *aPlanesB = pColDataB->m_pTrianglePlaneArray;
    CColTriangle *aTrianglesB = pColDataB->m_pTriangleArray;
    int32 nNoOfTriangleIndicesB = 0;

    if (pColDataB->m_nNoOfTriangles)
    {
        if (pColDataB->m_useColModelSections)
        {
            for (i = 0; i < pColDataB->GetNoOfColModelSections(); i++)
            {
                const CColModelSection &section = pColDataB->GetColModelSection(i);
                if (TestSphereBox((CSphere &)sphereBoundA, section.bb))
                {
                    nNoOfTriangleIndicesB += TestSphereTriangles(
                        &aTriangleIndicesB[nNoOfTriangleIndicesB], sphereBoundA, aVectorsB, aTrianglesB, aPlanesB,
                        section.startIndex, section.endIndex + 1,
                        MAX_COLMODEL_TEST_TRIANGLES * 4 - nNoOfTriangleIndicesB);

                    if (nNoOfTriangleIndicesB >= MAX_COLMODEL_TEST_TRIANGLES * 4)
                        break;
                }
            }
        }
        else
            nNoOfTriangleIndicesB = TestSphereTriangles(aTriangleIndicesB, sphereBoundA, aVectorsB, aTrianglesB,
                                                        aPlanesB, 0, pColDataB->m_nNoOfTriangles,
                                                        MAX_COLMODEL_TEST_TRIANGLES * 4);
    }

    if (nNoOfSphereIndicesB == 0 && nNoOfBoxIndicesB == 0 && nNoOfTriangleIndicesB == 0)
        return 0;

    int32 nNoOfCollisions = 0;
    aColPoints[0].SetDepth(-1.0f);

    for (j = 0; j < nNoOfSphereIndicesA; j++)
    {
        bCollided = false;
        pSphere = &pColDataA->m_pSphereArray[aSphereIndicesA[j]];
        pSphereVu = &aSpheresA[aSphereIndicesA[j]];
        float fDistanceSqr = 1.0e24f;

        for (i = 0; i < nNoOfSphereIndicesB; i++)
        {
            if (aSphereIndicesB[i] < pColDataB->m_nNoOfSpheres)
            {
                if (ProcessSphereSphere((CColSphere &)*pSphereVu, pColDataB->m_pSphereArray[aSphereIndicesB[i]],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                {
                    bCollided = true;
                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                }
            }
            else if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks)
            {
                if (ProcessSphereSphere((CColSphere &)*pSphereVu,
                                        pColDataB->m_pDiskArray[aSphereIndicesB[i] - pColDataB->m_nNoOfSpheres],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                {
                    bCollided = true;
                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                }
            }
        }

        for (i = 0; i < nNoOfBoxIndicesB; i++)
        {
            if (ProcessSphereBox((CColSphere &)*pSphereVu, pColDataB->m_pBoxArray[aBoxIndicesB[i]],
                                 aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 &&
                    nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        if (nNoOfTriangleIndicesB)
        {
            LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[0], aTriangleIndicesB[1], aTriangleIndicesB[2],
                           aPlanesB[aTriangleIndicesB[3]]);
            StartSphereTriangleTest(*pSphereVu, aQuads);

            // TODO(#1571): a pointer of our own for the loop's starts numbers the loop's quadword address with the named
            // locals, below the macros' pointers, so it is coloured after them (t5, as the game's 1247bc); the address
            // worked out from aQuads at the start is the IR optimiser's hoisted temporary, numbered above them, which
            // takes a3 first. What the original had there isn't known (the line loop's and A's list loop's below are
            // the same)
            const RwUInt128 *pQuads = aQuads;
            for (i = 4; i < nNoOfTriangleIndicesB; i += 4)
            {
                LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[i + 0], aTriangleIndicesB[i + 1],
                               aTriangleIndicesB[i + 2], aPlanesB[aTriangleIndicesB[i + 3]]);
                if (StoreSphereTriangleHit(*pSphere, aColPoints[nNoOfCollisions]))
                {
                    const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[i - 1]];
                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                    aColPoints[nNoOfCollisions].SetSurfaceTypeB(triangle.m_nSurfaceType);
                    aColPoints[nNoOfCollisions].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                    aColPoints[nNoOfCollisions].SetLightingB(triangle.m_nLighting);

                    if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 &&
                        nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        bCollided = false;
                        fDistanceSqr = 1.0e24f;
                        nNoOfCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                    else
                        bCollided = true;
                }
                StartSphereTriangleTest(*pSphereVu, pQuads);
            }

            if (StoreSphereTriangleHit(*pSphere, aColPoints[nNoOfCollisions]))
            {
                const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[i - 1]];
                aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                aColPoints[nNoOfCollisions].SetSurfaceTypeB(triangle.m_nSurfaceType);
                aColPoints[nNoOfCollisions].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                aColPoints[nNoOfCollisions].SetLightingB(triangle.m_nLighting);

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 &&
                    nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
                else
                    bCollided = true;
            }
        }

        if (bCollided)
        {
            if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                nNoOfCollisions++;
            else
                break;

            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
        }
    }

    if (pColDataA->m_useDisksNotLines)
    {
        bool *aCollided = COLMODELS_SCRATCHPAD->aCollided;
        CVuVector vecTempColPt, vecTempColNorm;
        float fWheelOffsetCalc;

        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
            pColDataA->m_pDiskArray[i].m_vecCentre.z = aLineRatios[i];

        if (pColDataA->m_nNoOfDisks)
        {
            TransformPoints(aSpheresA, pColDataA->m_nNoOfDisks, *pMatAB, pColDataA->m_pDiskArray, sizeof(CColDisk));
            for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
                aSpheresA[i].w = pColDataA->m_pDiskArray[i].m_fRadius;
        }

        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
        {
            aCollided[i] = false;
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            if (TestSphereBox((CSphere &)aSpheresA[i], colModelB.GetBoundBox()))
            {
                bCollided = false;
                pSphere = &pColDataA->m_pDiskArray[i];
                pSphereVu = &aSpheresA[i];
                // a variable: the game keeps it in f21 for the resets below (124e5c, 125060, 125374). Name unknown
                float fMaxDistanceSqr = 1.0e24f;
                float fDistanceSqr = fMaxDistanceSqr;
                float fCollisionDistSqr = fMaxDistanceSqr;

                for (j = 0; j < nNoOfSphereIndicesB; j++)
                {
                    if (ProcessSphereSphere((CColSphere &)*pSphereVu, pColDataB->m_pSphereArray[aSphereIndicesB[j]],
                                            aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        TransformAlignedPoint(vecTempColPt, *pMatBA, aColPoints[nNoOfCollisions].GetPosition());
                        TransformAlignedVector(vecTempColNorm, *pMatBA, aColPoints[nNoOfCollisions].GetNormal());

                        vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                        vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                        fWheelOffsetCalc = pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                           vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                        if (fWheelOffsetCalc >= aLineRatios[i])
                        {
                            aCollided[i] = true;
                            aLineRatios[i] = fWheelOffsetCalc;
                            aLineColPoints[i] = aColPoints[nNoOfCollisions];
                            aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                            aLineColPoints[i].SetDataA(pSphere->m_data);
                        }
                        fDistanceSqr = fMaxDistanceSqr;
                    }
                }

                for (j = 0; j < nNoOfBoxIndicesB; j++)
                {
                    if (ProcessSphereBox((CColSphere &)*pSphereVu, pColDataB->m_pBoxArray[aBoxIndicesB[j]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        TransformAlignedPoint(vecTempColPt, *pMatBA, aColPoints[nNoOfCollisions].GetPosition());
                        TransformAlignedVector(vecTempColNorm, *pMatBA, aColPoints[nNoOfCollisions].GetNormal());

                        if (vecTempColPt.z < pColDataA->m_pDiskArray[i].m_vecCentre.z && vecTempColNorm.z > 0.5f)
                        {
                            vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                            vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                            fWheelOffsetCalc =
                                pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                            fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                            if (fWheelOffsetCalc >= aLineRatios[i])
                            {
                                if (fWheelOffsetCalc - aLineRatios[i] >
                                    pColDataA->m_pDiskArray[i].m_fRadius * DISK_MOVEMENT_HIT)
                                {
                                    fCollisionDistSqr = fDistanceSqr;
                                    bCollided = true;
                                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                                }

                                aCollided[i] = true;
                                aLineRatios[i] = fWheelOffsetCalc;
                                aLineColPoints[i] = aColPoints[nNoOfCollisions];
                                aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                                aLineColPoints[i].SetDataA(pSphere->m_data);
                            }
                        }
                        else if (fDistanceSqr < fCollisionDistSqr)
                        {
                            fCollisionDistSqr = fDistanceSqr;
                            bCollided = true;
                            aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                        }
                    }
                    fDistanceSqr = fMaxDistanceSqr;
                }

                if (nNoOfTriangleIndicesB)
                {
                    CColPoint tempTriCol = aColPoints[nNoOfCollisions];
                    CVector vecTemp;

                    LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[0], aTriangleIndicesB[1],
                                   aTriangleIndicesB[2], aPlanesB[aTriangleIndicesB[3]]);
                    StartSphereTriangleTest(*pSphereVu, aQuads);

                    for (j = 4; j < nNoOfTriangleIndicesB; j += 4)
                    {
                        tempTriCol.SetDepth(-1.0f);
                        LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[j + 0], aTriangleIndicesB[j + 1],
                                       aTriangleIndicesB[j + 2], aPlanesB[aTriangleIndicesB[j + 3]]);
                        if (StoreSphereTriangleHit(*pSphere, tempTriCol))
                        {
                            const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[j - 1]];
                            tempTriCol.SetDataA(pSphere->m_data);
                            tempTriCol.SetSurfaceTypeB(triangle.m_nSurfaceType);
                            tempTriCol.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                            tempTriCol.SetLightingB(triangle.m_nLighting);

                            aPlanesB[aTriangleIndicesB[j - 1]].GetNormal(vecTemp);
                            if (vecTemp.z > 0.3f && matB.GetUp().z > 0.9f)
                                tempTriCol.SetNormal(vecTemp);

                            if (ProcessDiscCollision(tempTriCol, *pMatBA, pColDataA->m_pDiskArray[i],
                                                     aColPoints[nNoOfCollisions], aCollided[i], aLineRatios[i],
                                                     aLineColPoints[i]))
                                bCollided = true;
                        }
                        StartSphereTriangleTest(*pSphereVu, aQuads);
                    }

                    tempTriCol.SetDepth(-1.0f);
                    if (StoreSphereTriangleHit(*pSphere, tempTriCol))
                    {
                        const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[j - 1]];
                        tempTriCol.SetDataA(pSphere->m_data);
                        tempTriCol.SetSurfaceTypeB(triangle.m_nSurfaceType);
                        tempTriCol.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                        tempTriCol.SetLightingB(triangle.m_nLighting);

                        aPlanesB[aTriangleIndicesB[j - 1]].GetNormal(vecTemp);
                        if (vecTemp.z > 0.3f && matB.GetUp().z > 0.9f)
                            tempTriCol.SetNormal(vecTemp);

                        if (ProcessDiscCollision(tempTriCol, *pMatBA, pColDataA->m_pDiskArray[i],
                                                 aColPoints[nNoOfCollisions], aCollided[i], aLineRatios[i],
                                                 aLineColPoints[i]))
                            bCollided = true;
                    }
                }

                if (bCollided && nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                {
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }

                if (aCollided[i])
                {
                    TransformAlignedPoint((CVuVector &)aLineColPoints[i].GetPosition(), matB,
                                          aLineColPoints[i].GetPosition());
                    TransformAlignedVector((CVuVector &)aLineColPoints[i].GetNormal(), matB,
                                           aLineColPoints[i].GetNormal());
                }
                else
                    aLineRatios[i] = -1.0e8f;
            }
        }
    }
    else
    {
        bool *aCollided = COLMODELS_SCRATCHPAD->aCollided;
        CColLine *aLinesA = COLMODELS_SCRATCHPAD->aLinesA;

        if (pColDataA->m_nNoOfLines)
            TransformPoints((CVuVector *)aLinesA, pColDataA->m_nNoOfLines * 2, *pMatAB, pColDataA->m_pLineArray,
                            sizeof(CVuVector));

        for (j = 0; j < pColDataA->m_nNoOfLines; j++)
        {
            pLine = &aLinesA[j];
            aCollided[j] = false;

            for (i = 0; i < nNoOfSphereIndicesB; i++)
            {
                if (ProcessLineSphere(*pLine, pColDataB->m_pSphereArray[aSphereIndicesB[i]], aLineColPoints[j],
                                      aLineRatios[j]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfBoxIndicesB; i++)
            {
                if (ProcessLineBox(*pLine, pColDataB->m_pBoxArray[aBoxIndicesB[i]], aLineColPoints[j],
                                   aLineRatios[j]))
                    aCollided[j] = true;
            }

            if (nNoOfTriangleIndicesB)
            {
                LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[0], aTriangleIndicesB[1], aTriangleIndicesB[2],
                               aPlanesB[aTriangleIndicesB[3]]);
                StartLineTriangleTest(*pLine, aQuads);

                // TODO(#1571): as the sphere loop's pQuads, a pointer of our own for the loop's starts, and one for the
                // line's end ahead of it (both named locals, numbered below the macros' pointers and the loads'
                // temporaries, so the end takes v1 after pQuads' v0 as the game's 125e50); the end worked out from
                // *pLine is the IR optimiser's hoisted temporary, which the loads' temporaries take v1-a2 ahead of
                const CVector *pEnd = &pLine->m_vecEnd;
                const RwUInt128 *pQuads = aQuads;
                for (i = 4; i < nNoOfTriangleIndicesB; i += 4)
                {
                    LOAD_COL_QUADS(aQuads, aVectorsB, aTriangleIndicesB[i + 0], aTriangleIndicesB[i + 1],
                                   aTriangleIndicesB[i + 2], aPlanesB[aTriangleIndicesB[i + 3]]);
                    if (StoreLineTriangleHitPoint(aLineColPoints[j], aLineRatios[j]))
                    {
                        const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[i - 1]];
                        aLineColPoints[j].SetSurfaceTypeA(0);
                        aLineColPoints[j].SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
                        aLineColPoints[j].SetSurfaceTypeB(triangle.m_nSurfaceType);
                        aLineColPoints[j].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                        aLineColPoints[j].SetLightingB(triangle.m_nLighting);
                        aCollided[j] = true;
                    }
                    START_LINE_TRIANGLE_TEST(&pLine->m_vecStart, pEnd, pQuads);
                }

                if (StoreLineTriangleHitPoint(aLineColPoints[j], aLineRatios[j]))
                {
                    const CColTriangle &triangle = aTrianglesB[aTriangleIndicesB[i - 1]];
                    aLineColPoints[j].SetSurfaceTypeA(0);
                    aLineColPoints[j].SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
                    aLineColPoints[j].SetSurfaceTypeB(triangle.m_nSurfaceType);
                    aLineColPoints[j].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                    aLineColPoints[j].SetLightingB(triangle.m_nLighting);
                    aCollided[j] = true;
                }
            }

            if (aCollided[j])
            {
                TransformAlignedPoint((CVuVector &)aLineColPoints[j].GetPosition(), matB,
                                      aLineColPoints[j].GetPosition());
                TransformAlignedVector((CVuVector &)aLineColPoints[j].GetNormal(), matB,
                                       aLineColPoints[j].GetNormal());
            }
        }
    }

    for (i = 0; i < nNoOfCollisions; i++)
    {
        TransformAlignedPoint((CVuVector &)aColPoints[i].GetPosition(), matB, aColPoints[i].GetPosition());
        TransformAlignedVector((CVuVector &)aColPoints[i].GetNormal(), matB, aColPoints[i].GetNormal());
    }

    int32 nNoOfTriangleIndicesA = 0;
    int32 nNoOfBoxIndicesA = 0;
    int32 nExtraCollisions = 0;

    if (nNoOfSphereIndicesB > 0 && (pColDataA->m_nNoOfTriangles || pColDataA->m_nNoOfBoxes))
    {
        int32 *aTriangleIndicesA = COLMODELS_SCRATCHPAD->aTriangleIndices;
        int32 *aBoxIndicesA = COLMODELS_SCRATCHPAD->aBoxIndices;

        CVuVector sphereBoundB;
        TransformPoint(sphereBoundB, *pMatBA, colModelB.GetBoundSphere().m_vecCentre);
        sphereBoundB.w = colModelB.GetBoundSphere().m_fRadius;

        CollisionVector *aVectorsA = pColDataA->m_pTriCompressedVectorArray;
        CColTriangle *aTrianglesA = pColDataA->m_pTriangleArray;
        CColTrianglePlane *aPlanesA = NULL;
        if (pColDataA->m_nNoOfTriangles)
        {
            CalculateTrianglePlanes(&colModelA);
            aPlanesA = pColDataA->m_pTrianglePlaneArray;

            // TestSphereTriangles on all of A's triangles, but a full list ends the loop rather than the test. The
            // loop loads each triangle as TestSphereTriangles does, the plane's address last (126574); the first one's
            // plane address comes first (LOAD_COL_QUADS, 126408)
            CColTriangle *pTriangle = aTrianglesA;
            CColTriangle *pLast;
            LOAD_COL_QUADS(aQuads, aVectorsA, pTriangle->m_nIndex1, pTriangle->m_nIndex2, pTriangle->m_nIndex3,
                           aPlanesA[0]);
            StartSphereTriangleTest(sphereBoundB, aQuads);
            // TODO(#1571): the same for the loop's starts here, the bound sphere's pointer declared first: with the
            // IR optimiser's hoisted addresses the loop's pV3 and pPlane lose v0 to them (the game's aQuads in v1 and
            // the sphere in a0, 1264c0); pQuads alone, or declared first, isn't it
            const CVuVector *pBound = &sphereBoundB;
            const RwUInt128 *pQuads = aQuads;
            for (i = 1; i < pColDataA->m_nNoOfTriangles; i++)
            {
                pLast = pTriangle;
                pTriangle++;
                LOAD_COL_TRIANGLE_QUADS(aQuads, aVectorsA, *pTriangle, aPlanesA[i]);
                if (LineTriangleTestResult())
                {
                    aTriangleIndicesA[nNoOfTriangleIndicesA + 0] = pLast->m_nIndex1;
                    aTriangleIndicesA[nNoOfTriangleIndicesA + 1] = pLast->m_nIndex2;
                    aTriangleIndicesA[nNoOfTriangleIndicesA + 2] = pLast->m_nIndex3;
                    aTriangleIndicesA[nNoOfTriangleIndicesA + 3] = i - 1;
                    nNoOfTriangleIndicesA += 4;
                }
                StartSphereTriangleTest(*pBound, pQuads);
                if (nNoOfTriangleIndicesA > (MAX_COLMODEL_TEST_TRIANGLES - 2) * 4)
                    break;
            }
            if (LineTriangleTestResult())
            {
                aTriangleIndicesA[nNoOfTriangleIndicesA + 0] = pTriangle->m_nIndex1;
                aTriangleIndicesA[nNoOfTriangleIndicesA + 1] = pTriangle->m_nIndex2;
                aTriangleIndicesA[nNoOfTriangleIndicesA + 2] = pTriangle->m_nIndex3;
                aTriangleIndicesA[nNoOfTriangleIndicesA + 3] = pColDataA->m_nNoOfTriangles - 1;
                nNoOfTriangleIndicesA += 4;
            }
        }

        for (i = 0; i < pColDataA->m_nNoOfBoxes; i++)
        {
            if (TestSphereBox((CSphere &)sphereBoundB, pColDataA->m_pBoxArray[i]))
            {
                aBoxIndicesA[nNoOfBoxIndicesA] = i;
                nNoOfBoxIndicesA++;
            }
        }

        if (nNoOfTriangleIndicesA)
        {
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                bCollided = false;
                pSphere = &pColDataB->m_pSphereArray[aSphereIndicesB[j]];
                pSphereVu = &aSpheresB[aSphereIndicesB[j]];

                LOAD_COL_QUADS(aQuads, aVectorsA, aTriangleIndicesA[0], aTriangleIndicesA[1], aTriangleIndicesA[2],
                               aPlanesA[aTriangleIndicesA[3]]);
                StartSphereTriangleTest(*pSphereVu, aQuads);

                for (i = 4; i < nNoOfTriangleIndicesA; i += 4)
                {
                    LOAD_COL_QUADS(aQuads, aVectorsA, aTriangleIndicesA[i + 0], aTriangleIndicesA[i + 1],
                                   aTriangleIndicesA[i + 2], aPlanesA[aTriangleIndicesA[i + 3]]);
                    if (StoreSphereTriangleHit(*pSphere, aColPoints[nNoOfCollisions]))
                    {
                        const CColTriangle &triangle = aTrianglesA[aTriangleIndicesA[i - 1]];
                        aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                        bCollided = true;
                        aColPoints[nNoOfCollisions].SetSurfaceTypeB(triangle.m_nSurfaceType);
                        aColPoints[nNoOfCollisions].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                        aColPoints[nNoOfCollisions].SetLightingB(triangle.m_nLighting);
                    }
                    StartSphereTriangleTest(*pSphereVu, aQuads);
                }

                if (StoreSphereTriangleHit(*pSphere, aColPoints[nNoOfCollisions]))
                {
                    const CColTriangle &triangle = aTrianglesA[aTriangleIndicesA[i - 1]];
                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                    bCollided = true;
                    aColPoints[nNoOfCollisions].SetSurfaceTypeB(triangle.m_nSurfaceType);
                    aColPoints[nNoOfCollisions].SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
                    aColPoints[nNoOfCollisions].SetLightingB(triangle.m_nLighting);
                }

                if (bCollided)
                {
                    aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                    if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        nNoOfCollisions++;
                        nExtraCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                    else
                        break;
                }
            }
        }

        float fDistanceSqr = 1.0e24f;
        if (nNoOfBoxIndicesA)
        {
            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                pSphere = &pColDataB->m_pSphereArray[aSphereIndicesB[j]];
                pSphereVu = &aSpheresB[aSphereIndicesB[j]];

                for (i = 0; i < nNoOfBoxIndicesA; i++)
                {
                    if (ProcessSphereBox((CColSphere &)*pSphereVu, pColDataA->m_pBoxArray[aBoxIndicesA[i]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        aColPoints[nNoOfCollisions].SetDataA(pColDataA->m_pBoxArray[aBoxIndicesA[i]].m_data);
                        aColPoints[nNoOfCollisions].SetDataB(pSphere->m_data);
                        aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                        if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                        {
                            nNoOfCollisions++;
                            nExtraCollisions++;
                            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                        }
                        else
                            break;
                    }
                }
            }
        }
    }

    for (i = nNoOfCollisions - nExtraCollisions; i < nNoOfCollisions; i++)
    {
        TransformAlignedPoint((CVuVector &)aColPoints[i].GetPosition(), matA, aColPoints[i].GetPosition());
        TransformAlignedVector((CVuVector &)aColPoints[i].GetNormal(), matA, aColPoints[i].GetNormal());

        ColData tempData = aColPoints[i].GetDataA();
        aColPoints[i].SetDataA(aColPoints[i].GetDataB());
        aColPoints[i].SetDataB(tempData);
    }

    return nNoOfCollisions;
}

// The PS2's (127090): VU0's sphere-triangle microprogram on the sphere's quadword and the triangle's, loaded as for the
// line test. The centre's copies (VuVector.h's asm volatile) come before the loads' noreorder block, so this block
// has the first volatile asm's 0x80 and keeps the indices' andi (1270d0) and works out sp+0 twice (1270ac); the result
// read's `.set reorder` gives SphereCastVersusVsPoly, which inlines this, its CSE back after it. The start is the plain
// asm, not StartSphereTriangleTest's noreorder block: that one's `.set reorder` straight before the read leaves the two
// one scheduled block, the cfc2 ahead of the vcallms (46 instructions differ, 94 in SphereCastVersusVsPoly)
bool CCollision::TestSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                    const CColTriangle &triangle, const CColTrianglePlane &plane)
{
    RwUInt128 aQuads[4];
    CVuVector sphereQuad;

    sphereQuad = CVuVector(sphere.m_vecCentre);
    sphereQuad.w = sphere.m_fRadius;
    LoadColTriangleQuads(aQuads, aVectors, triangle, plane);
    const CVuVector *pSphere = &sphereQuad;
    const RwUInt128 *pQuads = aQuads;
    asm(SPHERE_TRIANGLE_TEST_START : : "r"(pSphere), "r"(pQuads));
    return LineTriangleTestResult() != 0;
}

// The PS2's (1271b0): TestLineOfSight's triangle test (TestLineTriangles) on only the triangles of one surface type,
// with no spheres, boxes or sections
bool CCollision::TestLineWithSpecificTris(const CColLine &line, const CMatrix &mat, CColModel &colModel,
                                          uint8 nSurfaceType)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    CMatrix matTransform;
    Invert(mat, matTransform);

    CColLine lineTransform;
    TransformPoints((CVuVector *)&lineTransform, 2, matTransform, &line, sizeof(CVuVector));

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    CalculateTrianglePlanes(&colModel);

    if (pColData->m_nNoOfTriangles)
    {
        int32 nLast = -1;
        int32 i;
        CollisionVector *aVectors = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *aPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *aTriangles = pColData->m_pTriangleArray;
        RwUInt128 aQuads[4];

        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            CColTriangle *pTriangle = &aTriangles[i];
            if (pTriangle->m_nSurfaceType != nSurfaceType)
                continue;
            LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
            StartLineTriangleTest(lineTransform, aQuads);
            nLast = i;
            break;
        }
        for (; i < pColData->m_nNoOfTriangles; i++)
        {
            CColTriangle *pTriangle = &aTriangles[i];
            if (pTriangle->m_nSurfaceType != nSurfaceType)
                continue;
            LOAD_COL_TRIANGLE_QUADS(aQuads, aVectors, *pTriangle, aPlanes[i]);
            if (LineTriangleTestResult())
                return true;
            StartLineTriangleTest(lineTransform, aQuads);
            nLast = i;
        }
        if (nLast != -1 && LineTriangleTestResult())
            return true;
    }
    return false;
}

void CCollision::GetBoundingBoxFromTwoSpheres(CColBox *pBox, CColSphere *pA, CColSphere *pB)
{
    CVector *pPosA = &pA->m_vecCentre;
    CVector *pPosB = &pB->m_vecCentre;
    float rad = pA->m_fRadius;

    if (pPosA->x < pPosB->x)
    {
        pBox->m_vecMin.x = pPosA->x - rad;
        pBox->m_vecMax.x = pPosB->x + rad;
    }
    else
    {
        pBox->m_vecMin.x = pPosB->x - rad;
        pBox->m_vecMax.x = pPosA->x + rad;
    }

    if (pPosA->y < pPosB->y)
    {
        pBox->m_vecMin.y = pPosA->y - rad;
        pBox->m_vecMax.y = pPosB->y + rad;
    }
    else
    {
        pBox->m_vecMin.y = pPosB->y - rad;
        pBox->m_vecMax.y = pPosA->y + rad;
    }

    if (pPosA->z < pPosB->z)
    {
        pBox->m_vecMin.z = pPosA->z - rad;
        pBox->m_vecMax.z = pPosB->z + rad;
    }
    else
    {
        pBox->m_vecMin.z = pPosB->z - rad;
        pBox->m_vecMax.z = pPosA->z + rad;
    }
}

bool CCollision::CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                               CColSphere *pB)
{
    CSector &Sector = CWorld::GetSector(X, Y);
    CPtrListSingleLink &List = Sector.GetOverlapBuildingPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    CVehicle *pVehicle = FindPlayerVehicle();
    bool bCheckFlyingStuff = pVehicle && pVehicle->m_nPhysicalFlags.bFlyer;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (bCheckFlyingStuff && pEntity->DoesNotCollideWithFlyers())
                continue;

            if (CWorld::pIgnoreEntity != pEntity)
            {
                sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                        pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                if (TestSphereSphere(*pSph, sph))
                {
                    if (SphereCastVsEntity(pA, pB, pEntity))
                        bCollided = true;
                }
            }
        }
    }
    return bCollided;
}

// Equivalent: every instruction is the original's but the bike loop's padding: cl aligns it with a 3-byte lea ecx, [ecx]
// (8d 49 00), and the original has the 2-byte 8d 09 and a stray 0x96 after the last ret. The cracked exe
// (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM and has the same 0x96, so the bytes were put
// back by hand and no source change fixes them
bool CCollision::IsThisVehicleSittingOnMe(CVehicle *pVehicleMe, CVehicle *pVehicleTest)
{
    if (pVehicleMe && pVehicleTest)
    {
        if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            CAutomobile *pAuto = (CAutomobile *)pVehicleTest;
            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                if (pAuto->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
        else if (pVehicleTest->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CBike *pBike = (CBike *)pVehicleTest;
            for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
            {
                if (pBike->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
        }
    }
    return false;
}

bool CCollision::CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                              CColSphere *pB, CVector *pMyVel)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapVehiclePtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    static CEntity *gpLastSittingOnEntity = NULL;
    static int32 gFramesSittingOnTimeOut = 0;
    static int32 gFramesToConsiderSittingOnStillTrue = 30;

    CEntity *pLastSittingOnEntity = gpLastSittingOnEntity;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (CWorld::pIgnoreEntity != pEntity)
            {
                bool bIsPossiblySittingOnMyVehicle =
                    IsThisVehicleSittingOnMe((CVehicle *)CWorld::pIgnoreEntity, (CVehicle *)pEntity);

                if (!bIsPossiblySittingOnMyVehicle)
                {
                    if (gpLastSittingOnEntity != pEntity)
                    {
                        if (pMyVel)
                        {
                            CVehicle *pVehicle = (CVehicle *)pEntity;
                            CVector relVel = *pMyVel - pVehicle->GetMoveSpeed();
                            if (relVel.MagnitudeSqr() < relVelCamCollisionVehiclesSqr)
                            {
                                sph.Set(
                                    CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                                    pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                                if (TestSphereSphere(*pSph, sph))
                                {
                                    if (SphereCastVsEntity(pA, pB, pEntity))
                                        bCollided = true;
                                }
                            }
                        }
                        else
                        {
                            sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                                    pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                            if (TestSphereSphere(*pSph, sph))
                            {
                                if (SphereCastVsEntity(pA, pB, pEntity))
                                    bCollided = true;
                            }
                        }
                    }
                    else
                    {
                        if (gFramesSittingOnTimeOut-- == 0)
                            gpLastSittingOnEntity = NULL;
                    }
                }
                else
                {
                    gpLastSittingOnEntity = pEntity;
                    gFramesSittingOnTimeOut = gFramesToConsiderSittingOnStillTrue;
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionObjects(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                             CColSphere *pB)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapObjectPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (!CWorld::CameraToIgnoreThisObject(pEntity))
            {
                if (CWorld::pIgnoreEntity != pEntity)
                {
                    sph.Set(CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel().GetBoundRadius(),
                            pEntity->GetBoundCentre(), 0, 0, COL_LIGHTING_FULL);
                    if (TestSphereSphere(*pSph, sph))
                    {
                        if (SphereCastVsEntity(pA, pB, pEntity))
                            bCollided = true;
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionPeds(int32 X, int32 Y, CVector *pPos, CVector *pNorm, float *pNearestDist)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapPedPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    bool bCollided = false;

    float pedHeight = 2.0f;
    float pedCylWidthSqr = CMaths::Sqr(gPedCylinderWidth);

    CVector norm = *pNorm;
    norm.z = 0.0f;
    norm.Normalise();
    CVector planePos = *pPos;
    float normalOffset = DotProduct(planePos, norm);
    // unused; libGTASA's DWARF has it as a function-local static (its DIE before the parameters, no location)
    static float nomul = 1.0f;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetIsVisible() && CWorld::pIgnoreEntity != pEntity)
            {
                CPed *pPed = (CPed *)pEntity;
                if (!pPed->IsPlayer())
                {
                    CVector d = *pPos - pPed->GetBoundCentre();

                    float delta = d.x * d.x + d.y * d.y;
                    if (delta < pedCylWidthSqr)
                    {
                        float distanceToPed = GetNearestDistanceOfPedSphereToCameraNearClip(pPed);
                        if (distanceToPed <= 0.0f)
                        {
                            gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pPed;
                            REGREF(pPed, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                            gNumEntitiesSetInvisible++;

                            CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
                            if (pTaskHold && pTaskHold->GetEntityBeingHeld())
                            {
                                CEntity *pHeld = pTaskHold->GetEntityBeingHeld();
                                if (pHeld->GetIsVisible())
                                {
                                    pHeld->SetIsVisible(false);
                                    gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pHeld;
                                    REGREF(pHeld, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                                    gNumEntitiesSetInvisible++;
                                }
                            }
                            pPed->SetIsVisible(false);
                            bCollided = true;
                        }
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::BuildCacheOfCameraCollision(CColSphere *pA, CColSphere *pB)
{
    CColBox bBox;

    GetBoundingBoxFromTwoSpheres(&bBox, pA, pB);

    CColSphere bSph;
    CVector d = bBox.m_vecMax - bBox.m_vecMin;
    CVector c = bBox.m_vecMin + d * 0.5f;
    float rad = d.Magnitude() * 0.5f;
    bSph.Set(rad, c, 0, 0, COL_LIGHTING_FULL);

    const int32 nLeft = (int32)SECTOR_FROM_COORD(bBox.m_vecMin.x) > 0
                            ? (int32)SECTOR_FROM_COORD(bBox.m_vecMin.x)
                            : 0;
    const int32 nBottom = (int32)SECTOR_FROM_COORD(bBox.m_vecMin.y) > 0
                              ? (int32)SECTOR_FROM_COORD(bBox.m_vecMin.y)
                              : 0;
    const int32 nRight = (int32)SECTOR_FROM_COORD(bBox.m_vecMax.x) < NUM_SECTORS_X - 1
                             ? (int32)SECTOR_FROM_COORD(bBox.m_vecMax.x)
                             : NUM_SECTORS_X - 1;
    const int32 nTop = (int32)SECTOR_FROM_COORD(bBox.m_vecMax.y) < NUM_SECTORS_Y - 1
                           ? (int32)SECTOR_FROM_COORD(bBox.m_vecMax.y)
                           : NUM_SECTORS_Y - 1;

    gnLeft = nLeft;
    gnBottom = nBottom;
    gnRight = nRight;
    gnTop = nTop;

    CWorld::AdvanceCurrentScanCode();

    gNumColCacheEntries = 0;
    bool bCollided = false;
    bool bCollideBuildings = bCamCollideWithBuildings;
    bool bCollideVehicles = bCamCollideWithVehicles;
    bool bCollideObjects = bCamCollideWithObjects;

    CEntity *pOldIgnore = CWorld::pIgnoreEntity;

    if (pOldIgnore == NULL)
    {
        CPed *pPlayer = FindPlayerPed(0);

        CTask *pTask =
            pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        if (pTask == NULL)
            pTask =
                pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
        {
            CTaskComplexEnterCar *pCarEnterTask = (CTaskComplexEnterCar *)pTask;
            CWorld::pIgnoreEntity = pCarEnterTask->GetCameraAvoidVehicle();
        }
    }

    bool bUseRelVel = false;
    CVector playerVel;
    CVector *pPlayerVel = NULL;
    if (FindPlayerVehicle(0))
    {
        playerVel = FindPlayerSpeed(0);
        pPlayerVel = &playerVel;
        bUseRelVel = true;
    }

    for (int32 Y = nBottom; Y <= nTop; Y++)
    {
        for (int32 X = nLeft; X <= nRight; X++)
        {
            if (bCollideBuildings)
            {
                gbTryDoubleSidedCollision = true;
                if (CheckCameraCollisionBuildings(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
                gbTryDoubleSidedCollision = false;
            }

            if (bCollideVehicles)
            {
                if (CheckCameraCollisionVehicles(X, Y, &bBox, &bSph, pA, pB, pPlayerVel))
                    bCollided = true;
            }

            if (bCollideObjects)
            {
                if (CheckCameraCollisionObjects(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
            }
        }
    }

    CWorld::pIgnoreEntity = pOldIgnore;
    return bCollided;
}

// Equivalent: every instruction is the original's but the loop padding: cl's 7-byte lea esp, [esp] (8d a4 24 00 00 00 00)
// against the original's 3-byte 8d 24 24, which moves what follows by 4. The cracked exe (deps/game/gta_sa.exe) starts
// this function with a jmp into .HOODLUM, so the bytes were put back by hand and no source change fixes them
bool CCollision::CheckPeds(CVector *pSource, CVector *pNorm, float *pNearest)
{
    if (!bCamCollideWithPeds)
        return false;

    bool bCollided = false;

    const int32 nLeft = gnLeft;
    const int32 nBottom = gnBottom;
    const int32 nRight = gnRight;
    const int32 nTop = gnTop;

    for (int32 Y = nBottom; Y <= nTop; Y++)
        for (int32 X = nLeft; X <= nRight; X++)
            if (CheckCameraCollisionPeds(X, Y, pSource, pNorm, pNearest))
                bCollided = true;

    return bCollided;
}

void ResetMadeInvisibleObjects()
{
    for (int32 i = 0; i < gNumEntitiesSetInvisible; i++)
    {
        if (gpMadeInvisibleEntities[i])
        {
            gpMadeInvisibleEntities[i]->SetIsVisible(true);
            TIDYREF(gpMadeInvisibleEntities[i], (CEntity **)&gpMadeInvisibleEntities[i]);
            gpMadeInvisibleEntities[i] = NULL;
        }
    }
    gNumEntitiesSetInvisible = 0;
}

bool CCollision::CameraConeCastVsWorldCollision(CColSphere *pA, CColSphere *pB, float *pDist, float minDist)
{
    CColCacheEntry colCache[NUM_COL_CACHE_ENTRIES];
    CColCacheEntry colCache2[NUM_COL_CACHE_ENTRIES];

    gpColCache = colCache;
    gpColCache2 = colCache2;

    bool bCollided = BuildCacheOfCameraCollision(pA, pB);

    if (bCollided)
    {
        CVector toCamera = pB->m_vecCentre - pA->m_vecCentre;
        float ratio;
        float lowest = minDist;
        float highest = 1.0f;

        CColCacheEntry *pTest = gpColCache;
        CColCacheEntry *pWrite = gpColCache2;

        float delta = highest - lowest;
        float lim = gLimitPrecisionOfBinarySearch;
        float rad = pA->m_fRadius;
        int32 numTest = gNumColCacheEntries;
        CColSphere predSph;
        predSph.m_vecCentre = pA->m_vecCentre;

        do
        {
            ratio = lowest + delta * 0.5f;
            predSph.m_fRadius = rad * ratio;
            CVector player2Camera2 = toCamera * ratio;
            int32 numWrite = 0;

            if (SphereCastVsCaches(&predSph, &player2Camera2, numTest, pTest, &numWrite, pWrite))
            {
                CColCacheEntry *pTemp = pWrite;
                pWrite = pTest;
                pTest = pTemp;
                numTest = numWrite;
                highest = ratio;
            }
            else
            {
                lowest = ratio;
            }
        } while ((delta = highest - lowest) > lim);

        *pDist = ratio;
        gLastRadiusUsedInCollisionPreventionOfCamera = predSph.m_fRadius;
    }
    return bCollided;
}

bool CCollision::SphereCastVsBBox(CColSphere *pA, CColSphere *pB, CColBox *pBox)
{
    CColBox bigBox = *pBox;
    float rad = pA->m_fRadius;

    bigBox.m_vecMin.x -= rad;
    bigBox.m_vecMin.y -= rad;
    bigBox.m_vecMin.z -= rad;

    bigBox.m_vecMax.x += rad;
    bigBox.m_vecMax.y += rad;
    bigBox.m_vecMax.z += rad;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    if (TestLineBox(line, bigBox))
        return true;
    return false;
}

bool CCollision::SphereCastVsSphere(CColSphere *pA, CColSphere *pB, CColSphere *pS)
{
    if (TestSphereSphere(*pA, *pS))
        return true;

    if (TestSphereSphere(*pB, *pS))
        return true;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    CColSphere sph = *pS;
    sph.m_fRadius += pA->m_fRadius;

    if (TestLineSphere(line, sph))
        return true;
    return false;
}

int32 CCollision::RayPolyPOP(CVector *pRS, CVector *pRD, CColTriangle *pP, CVector *pNormal, CVector *pVert)
{
    CVector d = *pVert - *pRS;
    float t = DotProduct(d, *pNormal);

    if (t > 0.0f)
        return false;

    float s = DotProduct(*pRD, *pNormal);
    if (t <= s)
        return false;

    t = t / s;
    *pRS += *pRD * t;

    return true;
}

int32 CCollision::GetPrincipleAxis(CVector *pNormal)
{
    CVector a(CMaths::Abs(pNormal->x), CMaths::Abs(pNormal->y), CMaths::Abs(pNormal->z));
    if (a.x > a.y && a.x > a.z)
        return COLTRIANGLE_AXIS_POSX;
    if (a.y > a.z)
        return COLTRIANGLE_AXIS_POSY;
    return COLTRIANGLE_AXIS_POSZ;
}

// Android has three bools, b1, b0 and b2; the original keeps them in three adjacent bytes in index order (read
// uninitialised when no case is taken), which an array gives. The game calls it out of line from SphereCastVersusVsPoly
// (12910c, 129b70), so it's over the auto-inliner's 15 statements, which the axis local and the empty default make it
// (same code). TODO(#1517): the original's exact statements aren't known; these two only give its size
bool CCollision::PointInPoly(CVector *pP, CColTriangle *pPoly, CVector *pNormal, CVector *pV)
{
    bool b[3];
    int32 axis = GetPrincipleAxis(pNormal);
    switch (axis)
    {
    case COLTRIANGLE_AXIS_POSY:
        b[0] = (pP->x - pV[0].x) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].x - pV[0].x) <= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].x - pV[1].x) <= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].x - pV[2].x) <= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSX:
        b[0] = (pP->y - pV[0].y) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].y - pV[0].y) >= 0.0f;
        b[1] = (pP->y - pV[1].y) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].y - pV[1].y) >= 0.0f;
        b[2] = (pP->y - pV[2].y) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].y - pV[2].y) >= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSZ:
        b[0] = (pP->x - pV[0].x) * (pV[1].y - pV[0].y) - (pP->y - pV[0].y) * (pV[1].x - pV[0].x) >= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].y - pV[1].y) - (pP->y - pV[1].y) * (pV[2].x - pV[1].x) >= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].y - pV[2].y) - (pP->y - pV[2].y) * (pV[0].x - pV[2].x) >= 0.0f;
        break;
    default:
        break;
    }
    return b[0] == b[1] && b[0] == b[2];
}

void CCollision::ClosestPointOnLine(CVector *pP, CVector *pS, CVector *pE, CVector *pClosest)
{
    CVector c = *pP - *pS;
    CVector d = *pE - *pS;
    float l = d.Magnitude();
    d /= l;

    float t = DotProduct(d, c);
    if (t < 0.0f)
        *pClosest = *pS;
    else if (t > l)
        *pClosest = *pE;
    else
        *pClosest = *pS + d * t;
}

void CCollision::ClosestPointsOnPoly(CColTriangle *pP, CVector *pV, CVector *pClosest, CVector *pVec)
{
    ClosestPointOnLine(pClosest, &pV[1], &pV[0], &pVec[0]);
    ClosestPointOnLine(pClosest, &pV[2], &pV[1], &pVec[1]);
    ClosestPointOnLine(pClosest, &pV[0], &pV[2], &pVec[2]);
}

void CCollision::Closest3(CVector *pP, CVector *pClosest)
{
    float len0 = (*pClosest - pP[0]).MagnitudeSqr();
    float len1 = (*pClosest - pP[1]).MagnitudeSqr();
    float len2 = (*pClosest - pP[2]).MagnitudeSqr();

    if (len0 < len1)
    {
        if (len0 < len2)
            *pClosest = pP[0];
        else
            *pClosest = pP[2];
    }
    else
    {
        if (len1 < len2)
            *pClosest = pP[1];
        else
            *pClosest = pP[2];
    }
}

void CCollision::ClosestPointOnPoly(CColTriangle *pP, CVector *pVerts, CVector *pClosest)
{
    CVector cpol[3];
    ClosestPointsOnPoly(pP, pVerts, pClosest, cpol);
    Closest3(cpol, pClosest);
}

// Moves a point along a vector onto the plane through a point with the given normal, when the vector takes it there from
// in front of the plane. Inlined twice into the PS2's SphereCastVersusVsPoly (128d3c and 129a40): an int, its TRUE an
// addiu (128f80; a bool's true is a daddiu), and the quotient in t's register (div.s $f8, $f8, $f1 at 129b14). Real name
// unknown
inline int32 MovePointOntoPlane(CVector &point, const CVector &onPlane, const CVector &n, const CVector &v)
{
    CVector d = onPlane - point;
    float t = DotProduct(d, n);
    if (t > 0.0f)
        return FALSE;
    float s = DotProduct(v, n);
    if (t <= s)
        return FALSE;
    t /= s;
    point += v * t;
    return TRUE;
}

// The PS2's: the triangle is skipped when see-through, and both spheres are tested against it on VU0 before the cast.
// The sweep's start is then moved onto the plane, and when that misses the triangle the line from its closest point
// back along the cast is tested against the start sphere. The camera's top cast also casts the start's bottom to the
// end's top. The game inlines TestSphereTriangle here (both vcallms 0x3a0) but calls PointInPoly (12910c, 129b70) and,
// in the inlined ClosestPointOnLine, operator*(float, const CVector &) (129240) out of line. The rest of the cast is
// the first PointInPoly's miss arm: the return true after it is the function's last block (129b90). Both inlined
// TestSphereTriangle's result branches leave their delay slots empty and put the `return true` in the jump's (128d4c,
// 1299e4), and the code after each has its CSE back: the result read's `.set reorder` (see LOAD_COL_TRIANGLE_QUADS)
bool CCollision::SphereCastVersusVsPoly(CColSphere *pA, CColSphere *pB, CColTriangle *pP, CColTrianglePlane *pPlane,
                                        CollisionVector *pVerts)
{
    if (g_surfaceInfos.IsSeeThrough(pP->m_nSurfaceType))
        return false;
    if (TestSphereTriangle(*pA, pVerts, *pP, *pPlane))
        return true;

    CVector V[3], pip, n;

    pPlane->GetNormal(n);
    float pdtp = DotProduct(pA->m_vecCentre, n) - pPlane->GetNormalOffset();
    float r = pA->m_fRadius;
    DecompressTranslationVector(V[0], pVerts[pP->m_nIndex1]);
    CVector vel = pB->m_vecCentre - pA->m_vecCentre;
    if (CMaths::Abs(pdtp) > r)
    {
        pip = pA->m_vecCentre - n * r;
        if (!MovePointOntoPlane(pip, V[0], n, vel))
            return false;
    }
    else
    {
        pip = pA->m_vecCentre - n * pdtp;
    }
    DecompressTranslationVector(V[1], pVerts[pP->m_nIndex2]);
    DecompressTranslationVector(V[2], pVerts[pP->m_nIndex3]);

    if (!PointInPoly(&pip, pP, &n, V))
    {
        ClosestPointOnPoly(pP, V, &pip);
        CVector end = pip - vel;
        CColLine line(pip, end);
        if (TestLineSphere(line, *pA))
            return true;
        if (TestSphereTriangle(*pB, pVerts, *pP, *pPlane))
            return true;

        if (gTopSphereCastTest)
        {
            CVector a = pA->m_vecCentre;
            CVector b = pB->m_vecCentre;
            a.z -= r;
            b.z += r;
            CVector v = b - a;
            if (MovePointOntoPlane(a, V[0], n, v) && PointInPoly(&a, pP, &n, V))
                return true;
        }
        return false;
    }
    return true;
}

bool CCollision::SphereCastVsEntity(CColSphere *pA, CColSphere *pB, CEntity *pEntity)
{
    bool bCollided = false;

    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
        CColLine line(pA->m_vecCentre, pB->m_vecCentre);
        CColLine lineTransform;
        TransformPoints((CVuVector *)&lineTransform, 2, matTransform, &line, sizeof(CVuVector));
        CVector v = CVector((RwV3d &)lineTransform.m_vecStart);
        sphA.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
        v = CVector((RwV3d &)lineTransform.m_vecEnd);
        sphB.Set(pA->m_fRadius, v, 0, 0, COL_LIGHTING_FULL);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    {
        const CBox &box = colModel.GetBoundBox();
        CColBox colBox;
        colBox.Set(box.m_vecMin, box.m_vecMax, 0, 0, COL_LIGHTING_FULL);
        if (!SphereCastVsBBox(&sphA, &sphB, &colBox))
            return false;
    }

    CColCacheEntry *pCache = gpColCache;
    int32 *pNumCacheEntries = &gNumColCacheEntries;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewSph(i);
        }
    }

    {
        bool bTryDoubleSided = gbTryDoubleSidedCollision;
        float zTolDoubleSided = 0.05f;
        CalculateTrianglePlanes(&colModel);
        CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles)
        {
            if (pColData->m_useColModelSections)
            {
                CColBox box;
                for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
                {
                    const CColModelSection &section = pColData->GetColModelSection(j);
                    box.Set(section.bb.m_vecMin, section.bb.m_vecMax, 0, 0, COL_LIGHTING_FULL);
                    if (SphereCastVsBBox(&sphA, &sphB, &box))
                    {
                        for (int32 i = section.startIndex; i <= section.endIndex; i++)
                        {
                            CColTriangle *pTriangle = &pTriangles[i];
                            CColTrianglePlane *pPlane = &pPlanes[i];
                            bool bCollides = SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices);
                            if (bCollides)
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(i);
                            }
                            if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                                SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                                    return true;
                                if (!bCollided)
                                {
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                    bCollided = true;
                                }
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                            }
                        }
                    }
                }
            }
            else
            {
                for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
                {
                    CColTriangle *pTriangle = &pTriangles[i];
                    CColTrianglePlane *pPlane = &pPlanes[i];
                    if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(i);
                    }
                    if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                        SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                            return true;
                        if (!bCollided)
                        {
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                            bCollided = true;
                        }
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        pCache[(*pNumCacheEntries)++].AddNewTri(COL_CACHE_TRI_BACK - i);
                    }
                }
            }
        }
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (SphereCastVsBBox(&sphA, &sphB, pBox))
        {
            if (*pNumCacheEntries >= NUM_COL_CACHE_ENTRIES - 1)
                return true;
            if (!bCollided)
            {
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                bCollided = true;
            }
            else
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            pCache[(*pNumCacheEntries)++].AddNewBox(i);
        }
    }

    return bCollided;
}

// The original never sets sphA or sphB (no transformed sphere is built), so the tests read an uninitialised
// sphere; this keeps that.
bool CCollision::SphereVsEntity(CColSphere *pA, CEntity *pEntity)
{
    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (TestSphereSphere(sphA, colSphere))
            return true;
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (TestSphereBox(sphA, *pBox))
            return true;
    }

    CalculateTrianglePlanes(&colModel);

    // libGTASA's DWARF has the triangle locals in one block (8070-8096) that no test row opens
    {
        CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles == 0)
            return false;

        if (pColData->m_useColModelSections)
        {
            for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
            {
                const CColModelSection &section = pColData->GetColModelSection(j);
                if (TestSphereBox(sphA, section.bb))
                {
                    for (int32 i = section.startIndex; i <= section.endIndex; i++)
                    {
                        CColTriangle *pTriangle = &pTriangles[i];
                        CColTrianglePlane *pPlane = &pPlanes[i];
                        if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                            return true;
                    }
                }
            }
        }
        else
        {
            for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
            {
                CColTriangle *pTriangle = &pTriangles[i];
                CColTrianglePlane *pPlane = &pPlanes[i];
                if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                    return true;
            }
        }
        return false;
    }
}

// The original has no NULL initialisers for the locals and works the reversed triangle's index out once, as this
// does. Testing pT->pEnt before copying it (rather than Android's copy, then test) makes cl's loop pointer
// &pTest[i].pEnt, as the original's is. The PS2's (12a910) reads pT->pEnt again after the sphere copies and
// transforms the line by VU0 (TransformPoints), its ends copied out as RwV3ds
bool CCollision::SphereCastVsCaches(CColSphere *pA, CVector *pVel, int32 numTest, CColCacheEntry *pTest,
                                    int32 *pNumWrite, CColCacheEntry *pWrite)
{
    CColSphere sphA = *pA;
    CColSphere sphB;
    sphB.m_vecCentre = pA->m_vecCentre + *pVel;
    sphB.m_fRadius = pA->m_fRadius;
    CColSphere sphOrigA = sphA;
    CColSphere sphOrigB = sphB;

    CollisionVector *pVertices;
    CColTrianglePlane *pPlanes;
    CColTriangle *pTriangles;
    CColModel *pColModel;
    CCollisionData *pColData;
    CMatrix *pMat;
    CEntity *pNewEntity;

    for (int32 i = 0; i < numTest; i++)
    {
        CColCacheEntry *pT = &pTest[i];

        if (pT->pEnt)
        {
            sphA = sphOrigA;
            sphB = sphOrigB;
            pNewEntity = pT->pEnt;
            pMat = &pNewEntity->GetMatrix();
            pColModel = &pNewEntity->GetColModel();
            pColData = pColModel->GetCollisionData();
            if (pColData == NULL)
                continue;

            pVertices = pColData->m_pTriCompressedVectorArray;
            pPlanes = pColData->m_pTrianglePlaneArray;
            pTriangles = pColData->m_pTriangleArray;

            CMatrix matTransform;
            Invert(*pMat, matTransform);
            CColLine line(sphA.m_vecCentre, sphB.m_vecCentre);
            CColLine lineTransform;
            TransformPoints((CVuVector *)&lineTransform, 2, matTransform, &line, sizeof(CVuVector));
            sphA.m_vecCentre = CVector((RwV3d &)lineTransform.m_vecStart);
            sphB.m_vecCentre = CVector((RwV3d &)lineTransform.m_vecEnd);

            pWrite[*pNumWrite].AddNewEnt(pNewEntity);
        }

        switch (pT->type)
        {
        case COL_CACHE_TYPE_TRI:
        {
            uint16 triId = pT->triId;

            // a triangle hit from behind (SphereCastVsEntity's double-sided test) is stored as 0xffff - its index,
            // and tested from behind again
            if (triId < COL_CACHE_TRI_FRONT_END)
            {
                CColTriangle *pTriangle = &pTriangles[triId];
                CColTrianglePlane *pPlane = &pPlanes[triId];
                if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            else
            {
                triId = COL_CACHE_TRI_BACK - triId;
                CColTriangle *pTriangle = &pTriangles[triId];
                CColTrianglePlane *pPlane = &pPlanes[triId];
                if (SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(COL_CACHE_TRI_BACK - triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            break;
        }
        case COL_CACHE_TYPE_SPHERE:
        {
            uint16 sphId = pT->sphId;
            CColSphere &colSphere = pColData->GetSphere(sphId);
            if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
            {
                pWrite[(*pNumWrite)++].AddNewSph(sphId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        case COL_CACHE_TYPE_BOX:
        {
            uint16 boxId = pT->boxId;
            CColBox *pBox = &pColData->m_pBoxArray[boxId];
            if (SphereCastVsBBox(&sphA, &sphB, pBox))
            {
                pWrite[(*pNumWrite)++].AddNewBox(boxId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        }
    }

    return *pNumWrite > 0;
}

// instantiated here, at the end: the PS2's copies of CLink's Insert and Remove come before CLinkList's (0x12B220),
// whose Init, Insert and Remove have them inlined (0x12B330); CalculateTrianglePlanes calls them
template class CLink<CCollisionData *>;
