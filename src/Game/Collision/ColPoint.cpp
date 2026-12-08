#include "ColPoint.h"

CColPoint &CColPoint::operator=(const CColPoint &p)
{
    m_vecPosition = p.m_vecPosition;
    m_vecNormal = p.m_vecNormal;

    m_dataA = p.m_dataA;
    m_dataB = p.m_dataB;

    // no m_fDepth on the PS2's (12c450 ends with the second ColData)

    return *this;
}
