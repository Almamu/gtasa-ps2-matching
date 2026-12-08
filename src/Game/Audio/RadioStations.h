#pragma once

enum eRadioStations
{
    RS_POLICE_BAND,
    RS_CLASSIC_HIP_HOP,
    RS_COUNTRY,
    RS_CLASSIC_ROCK,
    RS_DISCO_FUNK_SOUL,
    RS_HOUSE_CLASSICS,
    RS_MODERN_HIP_HOP,
    RS_MODERN_ROCK,
    RS_NEW_JACK_SWING,
    RS_REGGAE,
    RS_RARE_GROOVE,
    RS_TALK,
    // the PS2 has no user track player: RS_OFF is 12 (CStats::FindMostFavoriteRadioStation's loop at 0x2D33F0,
    // PopulateFavoriteRadioStationList's 13 stations)
    RS_OFF,
    NUM_RADIO_STATIONS,
    RS_MP3 = NUM_RADIO_STATIONS,  // PC's user tracks, past the PS2's stations: kept for the PC code that names it
};
