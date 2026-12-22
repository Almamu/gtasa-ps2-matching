#pragma auto_inline on
#pragma inline_depth(2)

#include "MemoryCard.h"
#include "GenericGameStorage.h"

CMemoryCardInfo::CMemoryCardInfo()
{
    bReadyAtStartUp = false;
    bHasValidSave = false;
    type = 0;
    free = 0;
    format = 0;
}

CMemoryCard::CMemoryCard()
{
    CurrentCard = 0;
    Cards[0].port = 0;
    Cards[1].port = 1;

    JustLoadedDontFadeInYet = false;
    TimeToStayFadedBeforeFadeOut = 1750;
    StillToFadeOut = false;
    TimeStartedCountingForFade = 0;
}

CMemoryCard TheMemoryCard;
