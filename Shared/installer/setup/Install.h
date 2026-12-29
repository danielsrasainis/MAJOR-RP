/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Install.h
 *  PURPOSE:     What the installer and the uninstaller do (no window here)
 *
 *****************************************************************************/
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include "Payload.h"

namespace Install
{
    struct SChoice
    {
        std::wstring strFolder;
        std::wstring strGta;
        bool         bDesktop = true;
        bool         bStartMenu = true;
    };
    // Written by the working thread, read by the window
    struct SProgress
    {
        std::atomic<int>            iPermille{0};
        std::atomic<const wchar_t*> szStep{L""};
        std::atomic<bool>           bCancel{false};
    };

    std::wstring FindInstallFolder();
    std::wstring FindGta();
    // If it is a Portland game folder: the GTA San Andreas it was made from
    std::wstring GetRealGta(const std::wstring& strFolder);

    bool IsWorkFolder(const std::wstring& strFolder);  // Danex's own folder with the newest map. Never touch it
    bool HasGta(const std::wstring& strFolder);

    // Where the map comes from. The public installer has only the client: on Danex's computer it takes the newest map from
    // his work folder; where a map is installed already, that one stays
    enum class EMap
    {
        INSIDE,
        WORK_FOLDER,
        INSTALLED,
        MISSING,
    };
    EMap         GetMap(const Payload::CReader& payload, const std::wstring& strFolder);
    std::wstring FindWorkFolder();

    // Bytes the installation needs on the disk, and how many are free there
    uint64_t GetNeededSpace(const Payload::CReader& payload, const SChoice& choice);
    uint64_t GetFreeDiskSpace(const std::wstring& strFolder);

    // Return an error, "-" if it was cancelled, or ""
    std::wstring Run(Payload::CReader& payload, const SChoice& choice, SProgress& progress);
    std::wstring Remove(const std::wstring& strFolder, SProgress& progress);

    // Removes the uninstaller itself a moment after it has closed
    void RemoveSelf(const std::wstring& strFolder);
}  // namespace Install
