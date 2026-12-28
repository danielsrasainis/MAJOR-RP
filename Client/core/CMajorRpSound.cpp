/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpSound.cpp
 *  PURPOSE:     Sounds of the menu and the windows
 *
 *  GTA's own sound system can only play GTA's sounds, so these go straight to Windows. PlaySound has no volume, so the
 *  samples are scaled first.
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpSound.h"
#include <algorithm>
#include <mmsystem.h>

namespace
{
    // The playing sound; Windows reads from it while it plays
    std::vector<char> ms_playing;

    // SAVE and CANCEL close the settings, and QUIT and SETTINGS are right below them. Their hover sound cut off the click.
    constexpr DWORD HOVER_PAUSE_MS = 400;
    DWORD           ms_dwLastClickTick = 0;
}

void MajorRpStopSound()
{
    PlaySoundW(nullptr, nullptr, 0);
    ms_playing.clear();
}

void MajorRpPlaySound(EMajorRpSound sound)
{
    const DWORD dwNow = GetTickCount32();
    if (sound != EMajorRpSound::HOVER)
        ms_dwLastClickTick = dwNow;
    else if (ms_dwLastClickTick != 0 && dwNow - ms_dwLastClickTick < HOVER_PAUSE_MS)
        return;

    static const char* const FILES[] = {"hover.wav", "click.wav", "error.wav"};
    std::vector<char>        data;
    if (!FileLoad(CalcMTASAPath(PathJoin("MTA", "sounds", "menu", FILES[static_cast<int>(sound)])), data))
        return;

    constexpr size_t HEADER_SIZE = 44;  // our files: 16-bit PCM with the plain 44 byte header
    if (data.size() <= HEADER_SIZE || memcmp(data.data(), "RIFF", 4) != 0 || memcmp(&data[36], "data", 4) != 0)
        return;

    const float fVolume = std::clamp(CVARS_GET_VALUE<float>("mastervolume") * CVARS_GET_VALUE<float>("mtavolume"), 0.0f, 1.0f);
    MajorRpStopSound();  // before the memory of the last one goes away
    if (fVolume <= 0)
        return;
    for (size_t i = HEADER_SIZE; i + 1 < data.size(); i += 2)
    {
        short sSample;
        memcpy(&sSample, &data[i], 2);
        sSample = static_cast<short>(sSample * fVolume);
        memcpy(&data[i], &sSample, 2);
    }
    ms_playing = std::move(data);
    PlaySoundW(reinterpret_cast<LPCWSTR>(ms_playing.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
