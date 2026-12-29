/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Install.cpp
 *  PURPOSE:     What the installer and the uninstaller do (no window here)
 *
 *****************************************************************************/

#include "Install.h"
#include "GameFolder.h"
#include "Version.h"
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <algorithm>
#include <cwctype>
#include <vector>

namespace
{
    // Same keys as the client: Shared/sdk/majorrp_config.h MAJORRP_REGISTRY_PATH, MTA version 1.7
    constexpr const wchar_t* KEY_COMMON = L"Software\\MAJOR RP All\\Common";
    constexpr const wchar_t* KEY_VERSION = L"Software\\MAJOR RP All\\1.7";
    constexpr const wchar_t* KEY_UNINSTALL = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MAJOR RP";
    constexpr const wchar_t* VALUE_LOCATION = L"Last Install Location";
    constexpr const wchar_t* VALUE_GTA = L"GTA:SA Path";
    constexpr const wchar_t* VALUE_SOURCE_GTA = L"Portland Source GTA Path";
    // Danex's work folder was used before this installation: the uninstaller gives it back
    constexpr const wchar_t* VALUE_WORK_FOLDER = L"Portland Work Folder";

    constexpr const wchar_t* CLIENT_EXE = L"Launcher.exe";

    bool Exists(const std::wstring& strPath)
    {
        return GetFileAttributesW(strPath.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    std::wstring ReadRegistry(HKEY hRoot, const wchar_t* szKey, const wchar_t* szValue)
    {
        wchar_t szData[1024]{};
        DWORD   dwSize = sizeof(szData) - sizeof(wchar_t);
        if (RegGetValueW(hRoot, szKey, szValue, RRF_RT_REG_SZ, nullptr, szData, &dwSize) != ERROR_SUCCESS)
            return {};
        std::wstring str = szData;
        std::replace(str.begin(), str.end(), L'/', L'\\');  // Steam writes them
        while (str.size() > 3 && str.back() == L'\\')
            str.pop_back();
        return str;
    }

    bool WriteRegistry(const wchar_t* szKey, const wchar_t* szValue, const std::wstring& strData)
    {
        return RegSetKeyValueW(HKEY_LOCAL_MACHINE, szKey, szValue, REG_SZ, strData.c_str(), static_cast<DWORD>((strData.size() + 1) * sizeof(wchar_t))) ==
               ERROR_SUCCESS;
    }

    void WriteRegistry(const wchar_t* szKey, const wchar_t* szValue, DWORD dwData)
    {
        RegSetKeyValueW(HKEY_LOCAL_MACHINE, szKey, szValue, REG_DWORD, &dwData, sizeof(dwData));
    }

    std::wstring GetShellFolder(int iFolder)
    {
        wchar_t szPath[MAX_PATH]{};
        return SHGetFolderPathW(nullptr, iFolder, nullptr, SHGFP_TYPE_CURRENT, szPath) == S_OK ? szPath : L"";
    }

    std::string LoadText(const std::wstring& strPath)
    {
        std::string str;
        HANDLE      hFile = CreateFileW(strPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return str;
        str.resize(std::min<DWORD>(GetFileSize(hFile, nullptr), 1024 * 1024));
        DWORD dwRead = 0;
        ReadFile(hFile, str.data(), static_cast<DWORD>(str.size()), &dwRead, nullptr);
        str.resize(dwRead);
        CloseHandle(hFile);
        return str;
    }

    std::wstring ToWide(const std::string& str, UINT uiCodePage)
    {
        std::wstring strWide(MultiByteToWideChar(uiCodePage, 0, str.data(), static_cast<int>(str.size()), nullptr, 0), 0);
        MultiByteToWideChar(uiCodePage, 0, str.data(), static_cast<int>(str.size()), strWide.data(), static_cast<int>(strWide.size()));
        return strWide;
    }

    template <class T>
    void ForEach(const std::wstring& strPattern, const T& fn)
    {
        WIN32_FIND_DATAW data;
        HANDLE           hFind = FindFirstFileW(strPattern.c_str(), &data);
        if (hFind == INVALID_HANDLE_VALUE)
            return;
        std::vector<WIN32_FIND_DATAW> all;
        do
            if (wcscmp(data.cFileName, L".") != 0 && wcscmp(data.cFileName, L"..") != 0)
                all.push_back(data);
        while (FindNextFileW(hFind, &data));
        FindClose(hFind);
        for (const WIN32_FIND_DATAW& item : all)
            fn(item);
    }

    bool DeleteOne(const std::wstring& strFile)
    {
        SetFileAttributesW(strFile.c_str(), FILE_ATTRIBUTE_NORMAL);
        return DeleteFileW(strFile.c_str()) || !Exists(strFile);
    }

    // Links (to the player's GTA San Andreas) are only unlinked, nothing behind them is touched
    bool DeleteFolder(const std::wstring& strFolder)
    {
        const DWORD dwAttributes = GetFileAttributesW(strFolder.c_str());
        if (dwAttributes == INVALID_FILE_ATTRIBUTES)
            return true;
        if (dwAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            return RemoveDirectoryW(strFolder.c_str()) != FALSE;
        bool bOk = true;
        ForEach(strFolder + L"\\*",
                [&](const WIN32_FIND_DATAW& item)
                {
                    const std::wstring strPath = strFolder + L"\\" + item.cFileName;
                    if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? DeleteFolder(strPath) : DeleteOne(strPath)))
                        bOk = false;
                });
        return RemoveDirectoryW(strFolder.c_str()) && bOk;
    }

    bool MakeFolder(const std::wstring& strFolder)
    {
        for (size_t i = strFolder.find(L'\\', 3); i != std::wstring::npos; i = strFolder.find(L'\\', i + 1))
            CreateDirectoryW(strFolder.substr(0, i).c_str(), nullptr);
        CreateDirectoryW(strFolder.c_str(), nullptr);
        return Exists(strFolder);
    }

    void RunHidden(std::wstring strCommand)
    {
        STARTUPINFOW        startup{};
        PROCESS_INFORMATION process{};
        startup.cb = sizeof(startup);
        if (!CreateProcessW(nullptr, strCommand.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
            return;
        WaitForSingleObject(process.hProcess, 120000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    void MakeShortcut(const std::wstring& strLink, const std::wstring& strExe)
    {
        IShellLinkW* pLink = nullptr;
        if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&pLink))))
            return;
        pLink->SetPath(strExe.c_str());
        pLink->SetIconLocation(strExe.c_str(), 0);
        pLink->SetWorkingDirectory(strExe.substr(0, strExe.rfind(L'\\')).c_str());
        IPersistFile* pFile = nullptr;
        if (SUCCEEDED(pLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pFile))))
        {
            pFile->Save(strLink.c_str(), TRUE);
            pFile->Release();
        }
        pLink->Release();
    }

    std::wstring Lower(std::wstring str)
    {
        for (wchar_t& c : str)
            c = static_cast<wchar_t>(towlower(c));
        return str;
    }

    // Files of the running game can't be written
    bool IsInUse(const std::wstring& strFile)
    {
        HANDLE hFile = CreateFileW(strFile.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_SHARING_VIOLATION;
        CloseHandle(hFile);
        return false;
    }

    constexpr const wchar_t* GAME_FILES[] = {L"Launcher.exe", L"MTA\\core.dll", L"MTA\\netc.dll", L"game\\models\\gta3.img", L"game\\models\\portland\\lc.img"};

    // What older versions left behind. Copied from the first installer (majorrp.nsi)
    constexpr const wchar_t* OLD_FILES[] = {
        L"Uninstall MAJOR RP.exe",
        L"MAJOR RP.exe",
        L"MTA\\netc_d.dll",
        L"MTA\\bootstrap.exe",
        L"MTA\\bootstrapc.exe",
        L"MTA\\d3dcompiler_47.maetro.dll",
        L"MTA\\cgui\\images\\serverbrowser\\shield.png",
        L"MTA\\cgui\\images\\chat.png",
        L"MTA\\cgui\\images\\chatinput.png",
        L"MTA\\cgui\\images\\background.jpg",
        L"MTA\\cgui\\images\\background.png",
        L"MTA\\cgui\\images\\background_logo.png",
        L"MTA\\cgui\\images\\map_1024.png",
        L"MTA\\cgui\\images\\map_2048.png",
        L"MTA\\cgui\\images\\the_language_icon.png",
        L"MTA\\cgui\\images\\version.png",
        L"MTA\\cgui\\images\\UI\\menu_vignette.png",
        L"MTA\\cgui\\images\\UI\\tb3_header.png",
        L"MTA\\sounds\\menu\\play.wav",
        L"MTA\\sounds\\menu\\settings.wav",
        L"MTA\\sounds\\menu\\quit.wav",
        L"MTA\\locale\\en_US\\latest_news.png",
        L"MTA\\cgui\\fonts\\Roboto-Regular.ttf",
        L"MTA\\cgui\\fonts\\Roboto-Medium.ttf",
        L"MTA\\cgui\\fonts\\Roboto-Bold.ttf",
        L"MTA\\cgui\\unifont.ttf",
        L"MTA\\cgui\\sans.ttf",
        L"MTA\\cgui\\saheader.ttf",
        L"MTA\\cgui\\sagothic.ttf",
        L"MTA\\cgui\\sabankgothic.ttf",
        L"MTA\\cgui\\pricedown.ttf",
        L"MTA\\cgui\\anton.ttf",
        L"MTA\\cgui\\majorrp-title.ttf",
        L"MTA\\cgui\\majorrp-body.otf",
        L"MTA\\cgui\\majorrp-body-bold.otf",
        L"MTA\\cgui\\majorrp-body-LICENSE.txt",
        L"map\\lc.img",
        L"map\\lc.ipl",
        L"map\\lc_patch.bin",
        L"map\\PortlandGame.ps1",
    };
    constexpr const wchar_t* OLD_FOLDERS[] = {
        L"MTA\\cgui\\images\\transferset", L"MTA\\cgui\\images\\UI\\ring", L"MTA\\cgui\\images\\majorrp",
        L"MTA\\cgui\\images\\radarset",    L"skins\\MAJOR RP",
    };

    void RemoveOldFiles(const std::wstring& strFolder, const Payload::CReader& payload)
    {
        // Something that is part of the new version stays, whatever the list says
        const auto isNew = [&](const std::wstring& strPath)
        {
            const std::wstring strLower = Lower(strPath);
            return std::any_of(payload.GetFiles().begin(), payload.GetFiles().end(),
                               [&](const Payload::SFile& file) { return Lower(file.strPath).compare(0, strLower.size(), strLower) == 0; });
        };
        for (const wchar_t* szFile : OLD_FILES)
            if (!isNew(szFile))
                DeleteOne(strFolder + L"\\" + szFile);
        for (const wchar_t* szFolder : OLD_FOLDERS)
            if (!isNew(szFolder))
                DeleteFolder(strFolder + L"\\" + szFolder);
        const std::wstring strLocale = L"MTA\\locale\\en_US\\";
        ForEach(strFolder + L"\\" + strLocale + L"menu_*.png",
                [&](const WIN32_FIND_DATAW& item)
                {
                    if (!isNew(strLocale + item.cFileName))
                        DeleteOne(strFolder + L"\\" + strLocale + item.cFileName);
                });
    }

    // The uninstaller is this program without the files in it
    bool WriteUninstaller(const std::wstring& strTarget, uint64_t ullSize)
    {
        wchar_t szExe[MAX_PATH * 4]{};
        GetModuleFileNameW(nullptr, szExe, ARRAYSIZE(szExe) - 1);
        HANDLE hIn = CreateFileW(szExe, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hIn == INVALID_HANDLE_VALUE)
            return false;
        std::vector<char> data(static_cast<size_t>(ullSize));
        DWORD             dwDone = 0;
        bool              bOk = ReadFile(hIn, data.data(), static_cast<DWORD>(data.size()), &dwDone, nullptr) && dwDone == data.size();
        CloseHandle(hIn);
        HANDLE hOut = bOk ? CreateFileW(strTarget.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
        if (hOut == INVALID_HANDLE_VALUE)
            return false;
        bOk = WriteFile(hOut, data.data(), static_cast<DWORD>(data.size()), &dwDone, nullptr) && dwDone == data.size();
        CloseHandle(hOut);
        return bOk;
    }

    void RemoveShortcuts()
    {
        for (int iFolder : {CSIDL_DESKTOPDIRECTORY, CSIDL_COMMON_DESKTOPDIRECTORY})
            for (const wchar_t* szName : {L"\\MAJOR RP.lnk", L"\\Portland RP.lnk"})
                if (const std::wstring strFolder = GetShellFolder(iFolder); !strFolder.empty())
                    DeleteFileW((strFolder + szName).c_str());
        for (int iFolder : {CSIDL_PROGRAMS, CSIDL_COMMON_PROGRAMS})
            for (const wchar_t* szName : {L"\\MAJOR RP", L"\\Portland RP"})
                if (const std::wstring strFolder = GetShellFolder(iFolder); !strFolder.empty())
                    DeleteFolder(strFolder + szName);
    }

    std::wstring GetProgramFiles()
    {
        // This program is 32-bit, the usual folder of the game is the 64-bit one
        wchar_t szPath[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"ProgramW6432", szPath, MAX_PATH) && szPath[0])
            return szPath;
        return GetShellFolder(CSIDL_PROGRAM_FILES);
    }
}  // namespace

bool Install::IsWorkFolder(const std::wstring& strFolder)
{
    return Exists(strFolder + L"\\portland_dev.txt") || Exists(strFolder + L"\\game\\models\\gta3_cars.txt") || Exists(strFolder + L"\\models\\gta3_cars.txt");
}

bool Install::HasGta(const std::wstring& strFolder)
{
    return !strFolder.empty() && Exists(strFolder + L"\\gta_sa.exe") && Exists(strFolder + L"\\models\\gta3.img") && !Exists(strFolder + L"\\portland_game.txt");
}

std::wstring Install::FindWorkFolder()
{
    const std::wstring strGame = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_GTA);
    for (const std::wstring& strPlace : {ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_WORK_FOLDER), ReadRegistry(HKEY_LOCAL_MACHINE, KEY_VERSION, VALUE_LOCATION),
                                         strGame.substr(0, std::min(strGame.rfind(L'\\'), strGame.size())), std::wstring(L"D:\\Games\\Portland RP")})
        if (!strPlace.empty() && IsWorkFolder(strPlace) && GameFolder::GetMapSize(strPlace))
            return strPlace;
    return {};
}

Install::EMap Install::GetMap(const Payload::CReader& payload, const std::wstring& strFolder)
{
    for (const Payload::SFile& file : payload.GetFiles())
        if (file.strPath == L"game\\models\\portland\\lc.img")
            return EMap::INSIDE;
    if (!FindWorkFolder().empty())
        return EMap::WORK_FOLDER;
    return Exists(strFolder + L"\\game\\models\\portland\\lc.img") && Exists(strFolder + L"\\game\\portland_game.txt") ? EMap::INSTALLED : EMap::MISSING;
}

std::wstring Install::FindInstallFolder()
{
    const std::wstring strDefault = GetProgramFiles() + L"\\Portland RP";
    const std::wstring strLast = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_VERSION, VALUE_LOCATION);
    if (strLast.size() < 4 || IsWorkFolder(strLast) || Lower(strLast.substr(strLast.rfind(L'\\') + 1)) == L"major rp")
        return strDefault;
    return strLast;
}

std::wstring Install::GetRealGta(const std::wstring& strFolder)
{
    const std::string strText = LoadText(strFolder + L"\\portland_game.txt");
    const std::string strPrefix = GameFolder::BUILT_PREFIX;
    if (strText.compare(0, strPrefix.size(), strPrefix) == 0)
    {
        const size_t       uiEnd = strText.find_first_of("\r\n", strPrefix.size());
        const std::wstring strReal = ToWide(strText.substr(strPrefix.size(), uiEnd == std::string::npos ? uiEnd : uiEnd - strPrefix.size()), CP_ACP);
        if (HasGta(strReal))
            return strReal;
    }
    return strFolder;
}

std::wstring Install::FindGta()
{
    std::vector<std::wstring> places = {
        ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_SOURCE_GTA),
        ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_GTA),
        ReadRegistry(HKEY_LOCAL_MACHINE, L"Software\\Multi Theft Auto: San Andreas All\\Common", VALUE_GTA),
        ReadRegistry(HKEY_LOCAL_MACHINE, L"Software\\Rockstar Games\\GTA San Andreas\\Installation", L"InstallFolder"),
    };
    const std::wstring strGame = L"\\steamapps\\common\\Grand Theft Auto San Andreas";
    const std::wstring strSteam = ReadRegistry(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (!strSteam.empty())
    {
        places.push_back(strSteam + strGame);
        // Games on other disks: "path"   "D:\\SteamLibrary"
        const std::string strList = LoadText(strSteam + L"\\steamapps\\libraryfolders.vdf");
        for (size_t uiPos = strList.find("\"path\""); uiPos != std::string::npos; uiPos = strList.find("\"path\"", uiPos + 1))
        {
            const size_t uiFrom = strList.find('"', uiPos + 6);
            const size_t uiTo = uiFrom == std::string::npos ? uiFrom : strList.find('"', uiFrom + 1);
            if (uiTo == std::string::npos)
                break;
            std::string strPath = strList.substr(uiFrom + 1, uiTo - uiFrom - 1);
            for (size_t i = strPath.find("\\\\"); i != std::string::npos; i = strPath.find("\\\\", i + 1))
                strPath.erase(i, 1);
            places.push_back(ToWide(strPath, CP_UTF8) + strGame);
        }
    }
    places.push_back(GetShellFolder(CSIDL_PROGRAM_FILES) + L"\\Rockstar Games\\GTA San Andreas");
    for (const std::wstring& strPlace : places)
        if (!strPlace.empty() && HasGta(GetRealGta(strPlace)))
            return GetRealGta(strPlace);
    return {};
}

uint64_t Install::GetFreeDiskSpace(const std::wstring& strFolder)
{
    ULARGE_INTEGER free{};
    std::wstring   strPlace = strFolder;
    while (strPlace.size() > 3 && !Exists(strPlace))
    {
        const size_t uiSlash = strPlace.rfind(L'\\');
        if (uiSlash == std::wstring::npos)
            break;
        strPlace.resize(uiSlash > 2 ? uiSlash : 3);
    }
    GetDiskFreeSpaceExW(strPlace.c_str(), &free, nullptr, nullptr);
    return free.QuadPart;
}

uint64_t Install::GetNeededSpace(const Payload::CReader& payload, const SChoice& choice)
{
    // An update replaces the files that are there already
    if (Exists(choice.strFolder + L"\\game\\models\\portland\\lc.img"))
        return 1024ull * 1024 * 1024;
    const uint64_t ullMap = GetMap(payload, choice.strFolder) == EMap::WORK_FOLDER ? GameFolder::GetMapSize(FindWorkFolder()) : 0;
    return payload.GetTotalSize() + ullMap + (HasGta(choice.strGta) ? GameFolder::GetCopySize(choice.strGta) : 0) + 200ull * 1024 * 1024;
}

std::wstring Install::Run(Payload::CReader& payload, const SChoice& choice, SProgress& progress)
{
    const std::wstring& strFolder = choice.strFolder;
    if (IsWorkFolder(strFolder))
        return L"This is the work folder with the newest map. Please choose another folder.";
    if (!HasGta(choice.strGta))
        return L"GTA San Andreas was not found.";

    const EMap         map = GetMap(payload, strFolder);
    const std::wstring strWork = map == EMap::WORK_FOLDER ? FindWorkFolder() : L"";
    if (map == EMap::MISSING)
        return L"This installer is only for the client, there is no map in it.";

    progress.szStep = L"Getting ready";
    for (const wchar_t* szFile : GAME_FILES)
        if (IsInUse(strFolder + L"\\" + szFile))
            return L"Portland RP is running. Please close the game and try again.";
    // If something goes wrong: take away what was unpacked, but only from a folder that wasn't there before
    const bool bNewFolder = !Exists(strFolder);
    const auto undo = [&](const std::wstring& strText)
    {
        if (bNewFolder)
        {
            GameFolder::RemoveLinks(strFolder + L"\\game");
            DeleteFolder(strFolder);
        }
        return strText;
    };
    if (!MakeFolder(strFolder))
        return L"This folder can't be created:\n" + strFolder;
    if (map != EMap::INSTALLED)
        GameFolder::RemoveLinks(strFolder + L"\\game");
    DeleteFolder(strFolder + L"\\MTA\\cef\\locales");
    // The game writes settings, logs and downloaded files into its own folder, so every user must be allowed to.
    // New files get this from the folder.
    RunHidden(L"icacls.exe \"" + strFolder + L"\" /grant *S-1-5-32-545:(OI)(CI)M /C /Q");

    // 1. Everything in this .exe
    const uint64_t ullUnpack = payload.GetTotalSize();
    const uint64_t ullMap = strWork.empty() ? 0 : GameFolder::GetMapSize(strWork);
    const uint64_t ullAll = ullUnpack + ullMap + (map == EMap::INSTALLED ? 0 : GameFolder::GetCopySize(choice.strGta));
    const auto     show = [&](uint64_t ullDone) { progress.iPermille = static_cast<int>(ullDone * 990 / std::max<uint64_t>(ullAll, 1)); };
    std::wstring   strError = payload.Extract(strFolder,
                                              [&](uint64_t ullDone, const std::wstring& strFile)
                                              {
                                                progress.szStep = strFile.compare(0, 5, L"game\\") == 0 ? L"Unpacking Liberty City" : L"Unpacking the game";
                                                show(ullDone);
                                                return !progress.bCancel;
                                              });
    if (!strError.empty())
        return undo(strError);

    // 2. The Liberty City game folder
    progress.szStep = L"Getting ready to copy";
    const auto copied = [&](uint64_t ullBefore)
    {
        return [&, ullBefore](uint64_t ullDone, const wchar_t* szStep)
        {
            if (szStep)
                progress.szStep = szStep;
            show(ullBefore + ullDone);
            return !progress.bCancel;
        };
    };
    if (!strWork.empty())
        strError = GameFolder::CopyMap(strWork, strFolder, copied(ullUnpack));
    if (strError.empty() && map != EMap::INSTALLED)
        strError = GameFolder::Build(choice.strGta, strFolder + L"\\game", strFolder + L"\\map", copied(ullUnpack + ullMap));
    if (!strError.empty())
        return undo(strError);
    DeleteOne(strFolder + L"\\map\\cars.bin");

    // 3. The rest
    progress.szStep = L"Finishing";
    std::wstring       strLast = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_VERSION, VALUE_LOCATION);
    const std::wstring strLastGame = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_GTA);
    if (IsWorkFolder(strLastGame))
        strLast = strLastGame.substr(0, strLastGame.rfind(L'\\'));
    if (!strLast.empty() && Lower(strLast) != Lower(strFolder))
    {
        if (IsWorkFolder(strLast))
            WriteRegistry(KEY_COMMON, VALUE_WORK_FOLDER, strLast);
        else
        {
            // From the time when the folder was called MAJOR RP: take the settings along
            const std::wstring strConfig = L"\\MTA\\config\\coreconfig.xml";
            MakeFolder(strFolder + L"\\MTA\\config");
            CopyFileW((strLast + strConfig).c_str(), (strFolder + strConfig).c_str(), TRUE);
        }
    }
    const std::wstring strGame = strFolder + L"\\game";
    const std::wstring strExe = strFolder + L"\\" + CLIENT_EXE;
    const std::wstring strUninstaller = strFolder + L"\\Uninstall.exe";
    if (!WriteRegistry(KEY_COMMON, VALUE_SOURCE_GTA, choice.strGta) || !WriteRegistry(KEY_COMMON, VALUE_GTA, strGame) ||
        !WriteRegistry(KEY_VERSION, VALUE_LOCATION, strFolder))
        return L"The Windows registry can't be written.";
    RemoveOldFiles(strFolder, payload);
    if (!WriteUninstaller(strUninstaller, payload.GetStart()))
        return L"This file can't be written:\n" + strUninstaller;
    WriteRegistry(KEY_UNINSTALL, L"DisplayName", std::wstring(L"Portland RP"));
    WriteRegistry(KEY_UNINSTALL, L"DisplayIcon", strExe);
    WriteRegistry(KEY_UNINSTALL, L"DisplayVersion", std::wstring(SETUP_VERSION));
    WriteRegistry(KEY_UNINSTALL, L"Publisher", std::wstring(L"Portland RP"));
    WriteRegistry(KEY_UNINSTALL, L"InstallLocation", strFolder);
    WriteRegistry(KEY_UNINSTALL, L"UninstallString", L"\"" + strUninstaller + L"\"");
    WriteRegistry(KEY_UNINSTALL, L"NoModify", 1);
    WriteRegistry(KEY_UNINSTALL, L"NoRepair", 1);
    WriteRegistry(KEY_UNINSTALL, L"EstimatedSize", static_cast<DWORD>(ullAll / 1024));

    if (choice.bDesktop)
    {
        // The user's own desktop (also when it is in OneDrive): the one for all users didn't show it on some PCs
        const std::wstring strDesktop = GetShellFolder(CSIDL_DESKTOPDIRECTORY);
        DeleteFileW((strDesktop + L"\\MAJOR RP.lnk").c_str());
        MakeShortcut(strDesktop + L"\\Portland RP.lnk", strExe);
    }
    if (choice.bStartMenu)
    {
        const std::wstring strPrograms = GetShellFolder(CSIDL_COMMON_PROGRAMS);
        DeleteFolder(strPrograms + L"\\MAJOR RP");
        MakeFolder(strPrograms + L"\\Portland RP");
        MakeShortcut(strPrograms + L"\\Portland RP\\Portland RP.lnk", strExe);
        MakeShortcut(strPrograms + L"\\Portland RP\\Uninstall.lnk", strUninstaller);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    progress.iPermille = 1000;
    return {};
}

std::wstring Install::Remove(const std::wstring& strFolder, SProgress& progress)
{
    if (IsWorkFolder(strFolder) || !Exists(strFolder + L"\\MTA"))
        return L"There is no installed Portland RP in\n" + strFolder;
    for (const wchar_t* szFile : GAME_FILES)
        if (IsInUse(strFolder + L"\\" + szFile))
            return L"Portland RP is running. Please close the game and try again.";

    // First the links to GTA San Andreas (never the files behind them). If one stays, stop
    GameFolder::RemoveLinks(strFolder + L"\\game");
    RemoveShortcuts();
    progress.iPermille = 100;

    // Only what the installer put there
    bool bOk = true;
    int  iDone = 0;
    for (const wchar_t* szName : {L"game", L"map", L"MTA", L"mods", L"skins", L"redist", L"tests"})
    {
        bOk = DeleteFolder(strFolder + L"\\" + szName) && bOk;
        progress.iPermille = 100 + ++iDone * 120;
    }
    for (const wchar_t* szPattern : {L"\\*.exe", L"\\*.dll"})
        ForEach(strFolder + szPattern,
                [&](const WIN32_FIND_DATAW& item)
                {
                    if (_wcsicmp(item.cFileName, L"Uninstall.exe") != 0)
                        bOk = DeleteOne(strFolder + L"\\" + item.cFileName) && bOk;
                });

    RegDeleteTreeW(HKEY_LOCAL_MACHINE, KEY_UNINSTALL);
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, KEY_UNINSTALL);
    const std::wstring strWork = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_WORK_FOLDER);
    RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_WORK_FOLDER);
    if (!strWork.empty() && Exists(strWork + L"\\" + CLIENT_EXE))
    {
        WriteRegistry(KEY_COMMON, VALUE_GTA, strWork + L"\\game");
        WriteRegistry(KEY_VERSION, VALUE_LOCATION, strWork);
        MakeShortcut(GetShellFolder(CSIDL_DESKTOPDIRECTORY) + L"\\Portland RP.lnk", strWork + L"\\" + CLIENT_EXE);
    }
    else
    {
        const std::wstring strGta = ReadRegistry(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_SOURCE_GTA);
        if (!strGta.empty())
            WriteRegistry(KEY_COMMON, VALUE_GTA, strGta);
        RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, KEY_COMMON, VALUE_SOURCE_GTA);
        RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, KEY_VERSION, VALUE_LOCATION);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    progress.iPermille = 1000;
    return bOk ? L"" : L"Some files are in use and could not be removed. You can delete this folder yourself:\n" + strFolder;
}

void Install::RemoveSelf(const std::wstring& strFolder)
{
    // A running program can't delete itself, so cmd does it two seconds later. The folder goes only if it is empty
    wchar_t szSystem[MAX_PATH]{};
    GetSystemDirectoryW(szSystem, MAX_PATH);
    std::wstring strCommand = std::wstring(szSystem) + L"\\cmd.exe /d /c \"ping -n 3 127.0.0.1 >nul & del \"" + strFolder + L"\\Uninstall.exe\" & rmdir \"" +
                              strFolder + L"\"\"";
    STARTUPINFOW        startup{};
    PROCESS_INFORMATION process{};
    startup.cb = sizeof(startup);
    if (CreateProcessW(nullptr, strCommand.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, szSystem, &startup, &process))
    {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}
