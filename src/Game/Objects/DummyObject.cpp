#include "DummyObject.h"
#include "Object.h"
#include "../Buildings/IplStore.h"
#include "../Control/script.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84faa0-84fb40, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

CDummyObject::CDummyObject()
{
}

CDummyObject::CDummyObject(CObject *pObject)
{
    SetModelIndexNoCreate(pObject->GetModelIndex());

    if (pObject->m_pRwObject)
        AttachToRwObject(pObject->GetRwObject(), true);
    pObject->DetachFromRwObject();

    SetIplIndex(pObject->GetIplIndex());
    SetAreaCode(pObject->GetAreaCode());

    CIplStore::IncludeEntity(GetIplIndex(), this);
}

CDummyObject::~CDummyObject()
{
}

CObject *CDummyObject::CreateObject()
{
    CObject *pObject = CObject::Create(this);  // no bImBeingRendered around it on the PS2 (0x1B08D0)

    if (pObject == NULL)
        return NULL;

    // brain type 1: an object's script brain
    CTheScripts::ScriptsForBrains.CheckIfNewEntityNeedsScript(pObject, 1, NULL);

    m_nFlags.bIsVisible = false;
    m_nFlags.bUsesCollision = false;

    pObject->SetLod(GetLod());
    SetLod(NULL);

    return pObject;
}

void CDummyObject::UpdateFromObject(CObject *pObject)
{
    m_nFlags.bIsVisible = true;
    m_nFlags.bUsesCollision = true;

    AttachToRwObject(pObject->GetRwObject(), false);  // no bImBeingRendered around it on the PS2 (0x1B09B4)

    UpdateRwMatrix();

    pObject->DetachFromRwObject();

    if (pObject->GetIplIndex() > 0 && CIplStore::IsIgnored(pObject->GetIplIndex()))
    {
        m_nFlags.bRenderDamaged = pObject->m_nFlags.bRenderDamaged;
        m_nFlags.bIsVisible = pObject->m_nFlags.bIsVisible;
        m_nFlags.bUsesCollision = pObject->m_nFlags.bUsesCollision;
    }

    SetLod(pObject->GetLod());
    pObject->SetLod(NULL);
}
