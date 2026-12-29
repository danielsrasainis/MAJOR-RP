/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/GameFolder.cpp
 *  PURPOSE:     Builds the Liberty City game folder from the player's own GTA San Andreas
 *
 *  Same steps as majorrp/PortlandGame.ps1 (tested by Danex since 2026-12-01). Differences: the map is the finished one,
 *  so lc_1.ipl ... are only copied and no patch is applied, and his cars are added to gta3.img (cars.bin).
 *
 *****************************************************************************/

#include "GameFolder.h"
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <set>
#include <stdexcept>
#include <vector>

namespace
{
    constexpr uint32_t SECTOR = 2048;

    struct SError : std::runtime_error
    {
        explicit SError(std::wstring strText) : std::runtime_error("setup"), strMessage(std::move(strText)) {}
        std::wstring strMessage;
    };

    bool Exists(const std::wstring& strPath)
    {
        return GetFileAttributesW(strPath.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    std::string Lower(std::string str)
    {
        for (char& c : str)
            if (c >= 'A' && c <= 'Z')
                c += 'a' - 'A';
        return str;
    }

    std::string Trim(const std::string& str)
    {
        const size_t uiFrom = str.find_first_not_of(" \t\r\n\v\f");
        return uiFrom == std::string::npos ? "" : str.substr(uiFrom, str.find_last_not_of(" \t\r\n\v\f") - uiFrom + 1);
    }

    std::string LoadFile(const std::wstring& strPath)
    {
        HANDLE hFile = CreateFileW(strPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            throw SError(L"This file is missing or can't be read:\n" + strPath);
        std::string strData(GetFileSize(hFile, nullptr), 0);
        DWORD       dwRead = 0;
        const bool  bOk = ReadFile(hFile, strData.data(), static_cast<DWORD>(strData.size()), &dwRead, nullptr) && dwRead == strData.size();
        CloseHandle(hFile);
        if (!bOk)
            throw SError(L"This file can't be read:\n" + strPath);
        return strData;
    }

    void SaveFile(const std::wstring& strPath, const std::string& strData)
    {
        HANDLE     hFile = CreateFileW(strPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD      dwWritten = 0;
        const bool bOk = hFile != INVALID_HANDLE_VALUE && WriteFile(hFile, strData.data(), static_cast<DWORD>(strData.size()), &dwWritten, nullptr) &&
                         dwWritten == strData.size();
        if (hFile != INVALID_HANDLE_VALUE)
            CloseHandle(hFile);
        if (!bOk)
            throw SError(L"This file can't be written:\n" + strPath);
    }

    std::vector<std::string> LoadLines(const std::wstring& strPath)
    {
        const std::string        strData = LoadFile(strPath);
        std::vector<std::string> lines;
        size_t                   uiPos = 0;
        while (uiPos < strData.size())
        {
            const size_t uiEnd = std::min(strData.find_first_of("\r\n", uiPos), strData.size());
            lines.push_back(strData.substr(uiPos, uiEnd - uiPos));
            uiPos = uiEnd + (strData.compare(uiEnd, 2, "\r\n") == 0 ? 2 : 1);
        }
        return lines;
    }

    void SaveLines(const std::wstring& strPath, const std::vector<std::string>& lines)
    {
        std::string strData;
        for (const std::string& strLine : lines)
            strData += strLine + "\r\n";
        SaveFile(strPath, strData);
    }

    template <class T>
    void ForEach(const std::wstring& strFolder, const T& fn)  // fn(name, bFolder, size)
    {
        WIN32_FIND_DATAW data;
        HANDLE           hFind = FindFirstFileW((strFolder + L"\\*").c_str(), &data);
        if (hFind == INVALID_HANDLE_VALUE)
            return;
        std::vector<WIN32_FIND_DATAW> all;
        do
            if (wcscmp(data.cFileName, L".") != 0 && wcscmp(data.cFileName, L"..") != 0)
                all.push_back(data);
        while (FindNextFileW(hFind, &data));
        FindClose(hFind);
        for (const WIN32_FIND_DATAW& item : all)
            fn(std::wstring(item.cFileName), (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0,
               (static_cast<uint64_t>(item.nFileSizeHigh) << 32) | item.nFileSizeLow);
    }

    uint64_t GetFolderSize(const std::wstring& strFolder)
    {
        uint64_t ullSize = 0;
        ForEach(strFolder, [&](const std::wstring& strName, bool bFolder, uint64_t ullFile) { ullSize += bFolder ? GetFolderSize(strFolder + L"\\" + strName) : ullFile; });
        return ullSize;
    }

    // Copies files and tells how far it is
    class CCopier
    {
    public:
        explicit CCopier(const std::function<bool(uint64_t, const wchar_t*)>& onProgress) : m_onProgress(onProgress) {}

        void File(const std::wstring& strFrom, const std::wstring& strTo)
        {
            SetFileAttributesW(strTo.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (!CopyFileExW(strFrom.c_str(), strTo.c_str(), Callback, this, nullptr, 0))
            {
                const DWORD dwError = GetLastError();
                if (dwError == ERROR_REQUEST_ABORTED)
                    throw SError(L"-");
                throw SError(dwError == ERROR_DISK_FULL ? L"There is not enough free space on the disk."
                                                        : L"This file can't be copied:\n" + strFrom + L"\n\nClose the game if it is running and try again.");
            }
            SetFileAttributesW(strTo.c_str(), FILE_ATTRIBUTE_NORMAL);  // files from an old disc are read-only
            WIN32_FILE_ATTRIBUTE_DATA data{};
            GetFileAttributesExW(strTo.c_str(), GetFileExInfoStandard, &data);
            m_ullDone += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        }

        void Folder(const std::wstring& strFrom, const std::wstring& strTo)
        {
            CreateDirectoryW(strTo.c_str(), nullptr);
            ForEach(strFrom,
                    [&](const std::wstring& strName, bool bFolder, uint64_t)
                    { bFolder ? Folder(strFrom + L"\\" + strName, strTo + L"\\" + strName) : File(strFrom + L"\\" + strName, strTo + L"\\" + strName); });
        }

    private:
        static DWORD CALLBACK Callback(LARGE_INTEGER, LARGE_INTEGER done, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID pThis)
        {
            CCopier* pCopier = static_cast<CCopier*>(pThis);
            return pCopier->m_onProgress(pCopier->m_ullDone + static_cast<uint64_t>(done.QuadPart), nullptr) ? PROGRESS_CONTINUE : PROGRESS_CANCEL;
        }

        const std::function<bool(uint64_t, const wchar_t*)>& m_onProgress;
        uint64_t                                             m_ullDone = 0;
    };

    // The list of files at the start of a GTA archive (.img)
    class CArchive
    {
    public:
        explicit CArchive(std::wstring strPath) : m_strPath(std::move(strPath))
        {
            m_hFile = CreateFileW(m_strPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            char     magic[4];
            uint32_t uiCount = 0;
            if (m_hFile == INVALID_HANDLE_VALUE || !Transfer(0, magic, 4, false) || memcmp(magic, "VER2", 4) != 0 || !Transfer(4, &uiCount, 4, false) ||
                uiCount > 100000)
                throw SError(L"This GTA San Andreas file is not the original one:\n" + m_strPath);
            m_entries.resize(uiCount);
            Check(Transfer(8, m_entries.data(), uiCount * sizeof(SEntry), false));
        }
        ~CArchive()
        {
            if (m_hFile != INVALID_HANDLE_VALUE)
                CloseHandle(m_hFile);
        }

#pragma pack(push, 1)
        struct SEntry
        {
            uint32_t uiSector;
            uint16_t usSectors;
            uint16_t usUnused;
            char     name[24];
            std::string GetName() const { return std::string(name, strnlen(name, sizeof(name))); }
        };
#pragma pack(pop)
        std::vector<SEntry>& GetEntries() { return m_entries; }

        // The old data stays, the new goes to the end
        void Replace(SEntry& entry, const char* pData, uint32_t uiSize)
        {
            LARGE_INTEGER size;
            Check(GetFileSizeEx(m_hFile, &size));
            const uint32_t uiSector = static_cast<uint32_t>((size.QuadPart + SECTOR - 1) / SECTOR);
            std::string    padded(pData, uiSize);
            padded.resize((uiSize + SECTOR - 1) / SECTOR * SECTOR);
            Check(Transfer(static_cast<uint64_t>(uiSector) * SECTOR, padded.data(), padded.size(), true));
            entry.uiSector = uiSector;
            entry.usSectors = static_cast<uint16_t>(padded.size() / SECTOR);
            entry.usUnused = 0;
        }

        void SaveList() { Check(Transfer(8, m_entries.data(), m_entries.size() * sizeof(SEntry), true)); }

    private:
        void Check(bool bOk)
        {
            if (!bOk)
                throw SError(L"This file can't be changed:\n" + m_strPath);
        }
        bool Transfer(uint64_t ullOffset, void* pData, size_t uiSize, bool bWrite)
        {
            LARGE_INTEGER offset;
            offset.QuadPart = static_cast<LONGLONG>(ullOffset);
            DWORD dwDone = 0;
            if (!SetFilePointerEx(m_hFile, offset, nullptr, FILE_BEGIN))
                return false;
            const DWORD dwSize = static_cast<DWORD>(uiSize);
            return (bWrite ? WriteFile(m_hFile, pData, dwSize, &dwDone, nullptr) : ReadFile(m_hFile, pData, dwSize, &dwDone, nullptr)) && dwDone == dwSize;
        }

        std::wstring        m_strPath;
        HANDLE              m_hFile = INVALID_HANDLE_VALUE;
        std::vector<SEntry> m_entries;
    };

    bool EndsWith(const std::string& str, const char* szEnd)
    {
        const size_t uiLength = strlen(szEnd);
        return str.size() >= uiLength && str.compare(str.size() - uiLength, uiLength, szEnd) == 0;
    }

    // "123, name, ..." -> number and name
    bool ParseModel(const std::string& strLine, int& iId, std::string& strName)
    {
        size_t       uiPos = 0;
        const size_t uiDigits = strLine.find_first_not_of("0123456789");
        if (uiDigits == 0 || uiDigits == std::string::npos || uiDigits > 9)
            return false;
        uiPos = strLine.find_first_not_of(" \t", uiDigits);
        if (uiPos == std::string::npos || strLine[uiPos] != ',')
            return false;
        iId = atoi(strLine.substr(0, uiDigits).c_str());
        const size_t uiEnd = strLine.find(',', uiPos + 1);
        strName = Lower(Trim(strLine.substr(uiPos + 1, uiEnd == std::string::npos ? uiEnd : uiEnd - uiPos - 1)));
        return true;
    }

    // "IDE DATA\MAPS\..." -> the path
    bool ParseLoad(const std::string& strLine, const char* szKind, std::string& strPath)
    {
        const std::string str = Trim(strLine);
        const size_t      uiKind = strlen(szKind);
        if (str.size() <= uiKind || Lower(str.substr(0, uiKind)) != szKind || (str[uiKind] != ' ' && str[uiKind] != '\t'))
            return false;
        strPath = Trim(str.substr(uiKind));
        return true;
    }

    std::wstring ToWide(const std::string& str)
    {
        std::wstring strWide(MultiByteToWideChar(CP_ACP, 0, str.data(), static_cast<int>(str.size()), nullptr, 0), 0);
        MultiByteToWideChar(CP_ACP, 0, str.data(), static_cast<int>(str.size()), strWide.data(), static_cast<int>(strWide.size()));
        return strWide;
    }

    // Links a folder to the player's game. If the disk can't do links, it is copied
    void Link(const std::wstring& strLink, const std::wstring& strTarget, CCopier& copier)
    {
        std::wstring        strCommand = L"cmd.exe /d /c mklink /J \"" + strLink + L"\" \"" + strTarget + L"\"";
        STARTUPINFOW        startup{};
        PROCESS_INFORMATION process{};
        startup.cb = sizeof(startup);
        if (CreateProcessW(nullptr, strCommand.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
        {
            WaitForSingleObject(process.hProcess, 30000);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        if (!Exists(strLink))
            copier.Folder(strTarget, strLink);
    }

    constexpr const wchar_t* LINKS[] = {L"audio", L"anim", L"movies", L"text"};

    // cars.bin: the files named in gta3_cars.txt, from the work folder's gta3.img
    void SaveCars(const std::wstring& strModels, const std::wstring& strTarget)
    {
        std::set<std::string> names;
        for (const std::string& strLine : LoadLines(strModels + L"\\gta3_cars.txt"))
            if (std::count(strLine.begin(), strLine.end(), '|') == 2)
                names.insert(Lower(Trim(strLine.substr(0, strLine.find('|')))));

        const std::wstring strArchive = strModels + L"\\gta3.img";
        HANDLE hFile = CreateFileW(strArchive.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            throw SError(L"This file can't be read:\n" + strArchive);
        const auto read = [&](uint64_t ullOffset, void* pData, uint32_t uiSize)
        {
            LARGE_INTEGER offset;
            offset.QuadPart = static_cast<LONGLONG>(ullOffset);
            DWORD dwDone = 0;
            return SetFilePointerEx(hFile, offset, nullptr, FILE_BEGIN) && ReadFile(hFile, pData, uiSize, &dwDone, nullptr) && dwDone == uiSize;
        };
        char                          magic[4];
        uint32_t                      uiCount = 0;
        std::vector<CArchive::SEntry> entries;
        bool bOk = read(0, magic, 4) && memcmp(magic, "VER2", 4) == 0 && read(4, &uiCount, 4) && uiCount <= 100000;
        if (bOk)
        {
            entries.resize(uiCount);
            bOk = read(8, entries.data(), static_cast<uint32_t>(uiCount * sizeof(CArchive::SEntry)));
        }
        std::string strCars;
        for (size_t i = 0; bOk && i < entries.size(); i++)
        {
            const CArchive::SEntry& entry = entries[i];
            if (!names.erase(Lower(entry.GetName())))
                continue;
            const uint32_t uiSize = entry.usSectors * SECTOR;
            const size_t   uiPos = strCars.size();
            strCars.resize(uiPos + 28 + uiSize);
            memcpy(&strCars[uiPos], entry.name, 24);
            memcpy(&strCars[uiPos + 24], &uiSize, 4);
            bOk = read(static_cast<uint64_t>(entry.uiSector) * SECTOR, &strCars[uiPos + 28], uiSize);
        }
        CloseHandle(hFile);
        if (!bOk || !names.empty())
            throw SError(L"The cars can't be read from\n" + strArchive);
        SaveFile(strTarget, strCars);
    }

    struct SMapFile
    {
        const wchar_t* szFrom;  // in the work folder
        const wchar_t* szTo;    // in the new installation
    };
    constexpr SMapFile MAP_FILES[] = {
        {L"\\game\\models\\portland\\lc.img", L"\\game\\models\\portland\\lc.img"},
        {L"\\game\\data\\maps\\portland\\lc.ide", L"\\map\\lc.ide"},
        {L"\\game\\data\\water.dat", L"\\map\\water.dat"},
        {L"\\game\\data\\Paths\\tracks.dat", L"\\map\\tracks.dat"},
        {L"\\map\\sa_ids_replaced.txt", L"\\map\\sa_ids_replaced.txt"},
        {L"\\MTA\\cgui\\images\\liberty.png", L"\\MTA\\cgui\\images\\liberty.png"},
    };

    void CopyMapFiles(const std::wstring& strWork, const std::wstring& strFolder, const std::function<bool(uint64_t, const wchar_t*)>& onProgress)
    {
        for (const wchar_t* szFolder : {L"\\game", L"\\game\\models", L"\\game\\models\\portland", L"\\map", L"\\MTA", L"\\MTA\\cgui", L"\\MTA\\cgui\\images"})
            CreateDirectoryW((strFolder + szFolder).c_str(), nullptr);
        onProgress(0, L"Copying the newest map");
        CCopier copier(onProgress);
        for (const SMapFile& file : MAP_FILES)
            copier.File(strWork + file.szFrom, strFolder + file.szTo);
        const auto part = [](int i) { return L"\\lc_" + std::to_wstring(i) + L".ipl"; };
        int        i = 1;
        for (; Exists(strWork + L"\\game\\data\\maps\\portland" + part(i)); i++)
            copier.File(strWork + L"\\game\\data\\maps\\portland" + part(i), strFolder + L"\\map" + part(i));
        for (; DeleteFileW((strFolder + L"\\map" + part(i)).c_str()); i++)
            ;  // from an older map with more parts
        SaveCars(strWork + L"\\game\\models", strFolder + L"\\map\\cars.bin");
    }

    void BuildFolder(const std::wstring& strGta, const std::wstring& strOut, const std::wstring& strMap,
                     const std::function<bool(uint64_t, const wchar_t*)>& onProgress)
    {
        if (!Exists(strGta + L"\\models\\gta3.img"))
            throw SError(L"GTA San Andreas was not found in\n" + strGta);
        if (!Exists(strOut + L"\\models\\portland\\lc.img"))
            throw SError(L"The Liberty City map is missing.");

        // 1. Big folders that nobody changes: links to the player's game
        CCopier copier(onProgress);
        for (const wchar_t* szFolder : LINKS)
            if (Exists(strGta + L"\\" + szFolder) && !Exists(strOut + L"\\" + szFolder))
                Link(strOut + L"\\" + szFolder, strGta + L"\\" + szFolder, copier);

        // 2. Everything else is copied
        onProgress(0, L"Copying your GTA San Andreas");
        ForEach(strGta,
                [&](const std::wstring& strName, bool bFolder, uint64_t)
                {
                    if (!bFolder)
                        copier.File(strGta + L"\\" + strName, strOut + L"\\" + strName);
                });
        copier.Folder(strGta + L"\\data", strOut + L"\\data");
        copier.Folder(strGta + L"\\models", strOut + L"\\models");

        // 3. Free the model numbers Liberty City uses: remove their lines (2dfx too, or the game crashes while loading)
        std::set<int> ids;
        int           iId;
        std::string   strName, strPath;
        for (const std::string& strLine : LoadLines(strMap + L"\\sa_ids_replaced.txt"))
            if (!Trim(strLine).empty())
                ids.insert(atoi(Trim(strLine).c_str()));
        const std::vector<std::string> cityLines = LoadLines(strMap + L"\\lc.ide");
        for (const std::string& strLine : cityLines)
            if (ParseModel(Trim(strLine), iId, strName))
                ids.insert(iId);

        const std::vector<std::string> gtaLines = LoadLines(strOut + L"\\data\\gta.dat");
        std::set<std::string>          hide, keep, keepIpl;
        for (const std::string& strLine : gtaLines)
        {
            if (ParseLoad(strLine, "ipl", strPath))
            {
                const std::string strLower = Lower(strPath);
                if (strLower.rfind("data\\maps\\interior\\", 0) == 0 && EndsWith(strLower, ".ipl"))
                    keepIpl.insert(strLower.substr(19, strLower.size() - 23));
            }
            if (!ParseLoad(strLine, "ide", strPath) || !Exists(strOut + L"\\" + ToWide(strPath)))
                continue;
            static const std::set<std::string> SECTIONS = {"objs", "tobj", "anim", "cars", "peds", "weap", "hier", "txdp", "path", "2dfx", "tanm"};
            std::vector<std::string>           lines;
            std::string                        strSection;
            for (const std::string& strModel : LoadLines(strOut + L"\\" + ToWide(strPath)))
            {
                const std::string strText = Trim(strModel.substr(0, strModel.find('#')));
                const std::string strLower = Lower(strText);
                if (SECTIONS.count(strLower))
                    strSection = strLower;
                else if (strLower == "end")
                    strSection.clear();
                else if ((strSection == "objs" || strSection == "tobj" || strSection == "anim" || strSection == "2dfx") && ParseModel(strText, iId, strName))
                {
                    const bool bFree = ids.count(iId) != 0;
                    if (strSection != "2dfx")
                        (bFree ? hide : keep).insert(strName);
                    if (bFree)
                        continue;
                }
                lines.push_back(strModel);
            }
            SaveLines(strOut + L"\\" + ToWide(strPath), lines);
        }
        for (const std::string& str : keep)
            hide.erase(str);
        for (const std::string& strLine : cityLines)
            if (ParseModel(Trim(strLine), iId, strName))
                hide.erase(strName);

        // 4. Stop San Andreas' own streets from loading: rename their lists inside the copied archives. Also hide the
        //    models freed above: GTA's list for models nobody knows holds only 550 and overflows (crash at the spawn)
        for (const wchar_t* szArchive : {L"gta3.img", L"gta_int.img"})
        {
            CArchive archive(strOut + L"\\models\\" + szArchive);
            for (CArchive::SEntry& entry : archive.GetEntries())
            {
                const std::string strFile = Lower(entry.GetName());
                if (strFile.size() < 5)
                    continue;
                const std::string strBase = strFile.substr(0, strFile.size() - 4);
                if (EndsWith(strFile, ".ipl"))
                {
                    // Interiors stay: <name>_stream0.ipl
                    const size_t uiStream = strBase.rfind("_stream");
                    const bool   bKeep = uiStream != std::string::npos && uiStream > 0 && uiStream + 7 < strBase.size() &&
                                       strBase.find_first_not_of("0123456789", uiStream + 7) == std::string::npos && keepIpl.count(strBase.substr(0, uiStream));
                    if (!bKeep)
                        memcpy(entry.name + strBase.size(), ".ipx", 4);
                }
                else if (EndsWith(strFile, ".dff") && hide.count(strBase))
                    memcpy(entry.name + strBase.size(), ".dfx", 4);
            }

            // Danex's cars: name (24 bytes), size (4 bytes), data
            if (wcscmp(szArchive, L"gta3.img") == 0 && Exists(strMap + L"\\cars.bin"))
            {
                const std::string strCars = LoadFile(strMap + L"\\cars.bin");
                for (size_t uiPos = 0; uiPos + 28 <= strCars.size();)
                {
                    const std::string strCar = Lower(std::string(strCars.data() + uiPos, strnlen(strCars.data() + uiPos, 24)));
                    uint32_t          uiSize;
                    memcpy(&uiSize, strCars.data() + uiPos + 24, 4);
                    uiPos += 28;
                    if (uiSize > strCars.size() - uiPos)
                        throw SError(L"The installer file is damaged (cars).");
                    for (CArchive::SEntry& entry : archive.GetEntries())
                        if (Lower(entry.GetName()) == strCar)
                        {
                            archive.Replace(entry, strCars.data() + uiPos, uiSize);
                            break;
                        }
                    uiPos += uiSize;
                }
            }
            archive.SaveList();
        }

        // 5. Liberty City's own files
        const std::wstring strCity = strOut + L"\\data\\maps\\portland";
        CreateDirectoryW(strCity.c_str(), nullptr);
        ForEach(strCity, [&](const std::wstring& strFile, bool, uint64_t) { DeleteFileW((strCity + L"\\" + strFile).c_str()); });
        SaveFile(strCity + L"\\lc.ide", LoadFile(strMap + L"\\lc.ide"));
        SaveFile(strOut + L"\\data\\water.dat", LoadFile(strMap + L"\\water.dat"));
        if (Exists(strMap + L"\\tracks.dat"))
            SaveFile(strOut + L"\\data\\Paths\\tracks.dat", LoadFile(strMap + L"\\tracks.dat"));
        int iParts = 0;
        while (Exists(strMap + L"\\lc_" + std::to_wstring(iParts + 1) + L".ipl"))
        {
            iParts++;
            const std::wstring strPart = L"\\lc_" + std::to_wstring(iParts) + L".ipl";
            SaveFile(strCity + strPart, LoadFile(strMap + strPart));
        }
        if (!iParts)
            throw SError(L"The Liberty City map is missing.");

        // 6. New gta.dat: San Andreas' models stay, its streets go, Liberty City comes in
        std::vector<std::string> lines;
        size_t                   uiAfterIde = 0;
        bool                     bArchive = false;
        for (const std::string& strLine : gtaLines)
        {
            const std::string strLower = Lower(Trim(strLine));
            if (strLower.rfind("ipl ", 0) == 0 && !EndsWith(strLower, "map.zon") && !EndsWith(strLower, "info.zon") &&
                strLower.rfind("ipl data\\maps\\interior\\", 0) != 0 && !EndsWith(strLower, "occluint.ipl"))
                continue;
            lines.push_back(strLine);
            if (strLower.rfind("img ", 0) == 0 && !bArchive)
            {
                lines.push_back("IMG MODELS\\PORTLAND\\LC.IMG");
                bArchive = true;
            }
            if (strLower.rfind("ide ", 0) == 0)
                uiAfterIde = lines.size();
        }
        if (!bArchive)
        {
            lines.insert(lines.begin(), "IMG MODELS\\PORTLAND\\LC.IMG");
            uiAfterIde++;
        }
        lines.insert(lines.begin() + uiAfterIde, "IDE DATA\\MAPS\\PORTLAND\\LC.IDE");
        for (int i = 1; i <= iParts; i++)
            lines.push_back("IPL DATA\\MAPS\\PORTLAND\\LC_" + std::to_string(i) + ".IPL");
        SaveLines(strOut + L"\\data\\gta.dat", lines);

        std::string strFrom(WideCharToMultiByte(CP_ACP, 0, strGta.data(), static_cast<int>(strGta.size()), nullptr, 0, nullptr, nullptr), 0);
        WideCharToMultiByte(CP_ACP, 0, strGta.data(), static_cast<int>(strGta.size()), strFrom.data(), static_cast<int>(strFrom.size()), nullptr, nullptr);
        SaveFile(strOut + L"\\portland_game.txt", GameFolder::BUILT_PREFIX + strFrom + "\r\n");
    }
}  // namespace

uint64_t GameFolder::GetCopySize(const std::wstring& strGta)
{
    uint64_t ullSize = GetFolderSize(strGta + L"\\data") + GetFolderSize(strGta + L"\\models");
    ForEach(strGta, [&](const std::wstring&, bool bFolder, uint64_t ullFile) { ullSize += bFolder ? 0 : ullFile; });
    return ullSize;
}

std::wstring GameFolder::Build(const std::wstring& strGta, const std::wstring& strOut, const std::wstring& strMap,
                               const std::function<bool(uint64_t, const wchar_t*)>& onProgress)
{
    try
    {
        BuildFolder(strGta, strOut, strMap, onProgress);
    }
    catch (const SError& error)
    {
        return error.strMessage;
    }
    catch (const std::exception&)
    {
        return L"There is not enough free memory.";
    }
    return {};
}

uint64_t GameFolder::GetMapSize(const std::wstring& strWork)
{
    uint64_t ullSize = 0;
    for (const SMapFile& file : MAP_FILES)
    {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExW((strWork + file.szFrom).c_str(), GetFileExInfoStandard, &data))
            return 0;  // not a complete work folder
        ullSize += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    }
    return ullSize;
}

std::wstring GameFolder::CopyMap(const std::wstring& strWork, const std::wstring& strFolder,
                                 const std::function<bool(uint64_t, const wchar_t*)>& onProgress)
{
    try
    {
        CopyMapFiles(strWork, strFolder, onProgress);
    }
    catch (const SError& error)
    {
        return error.strMessage;
    }
    catch (const std::exception&)
    {
        return L"There is not enough free memory.";
    }
    return {};
}

void GameFolder::RemoveLinks(const std::wstring& strOut)
{
    // RemoveDirectory takes away the link itself; a real folder with files in it stays
    for (const wchar_t* szFolder : LINKS)
        RemoveDirectoryW((strOut + L"\\" + szFolder).c_str());
}
