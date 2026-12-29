/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/GameFolder.h
 *  PURPOSE:     Builds the Liberty City game folder from the player's own GTA San Andreas
 *
 *****************************************************************************/
#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace GameFolder
{
    constexpr const char* BUILT_PREFIX = "Portland RP game folder. Built from: ";  // first line of portland_game.txt

    // Bytes that will be copied from the player's game
    uint64_t GetCopySize(const std::wstring& strGta);

    // strGta is only read. strOut\models\portland\lc.img has to be there already, strMap holds the other map files.
    // onProgress gets the copied bytes, false stops. Returns an error or "".
    std::wstring Build(const std::wstring& strGta, const std::wstring& strOut, const std::wstring& strMap,
                       const std::function<bool(uint64_t, const wchar_t*)>& onProgress);

    // Takes the newest map and cars from Danex's work folder (only read) into a new installation, for installers without a map.
    // strFolder is the install folder; afterwards everything is where Build expects it.
    uint64_t     GetMapSize(const std::wstring& strWork);
    std::wstring CopyMap(const std::wstring& strWork, const std::wstring& strFolder, const std::function<bool(uint64_t, const wchar_t*)>& onProgress);

    // Removes only the links to the player's game, never the files behind them
    void RemoveLinks(const std::wstring& strOut);
}  // namespace GameFolder
