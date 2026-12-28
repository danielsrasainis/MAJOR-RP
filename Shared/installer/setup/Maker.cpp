/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Maker.cpp
 *  PURPOSE:     Puts the files into the installer: Maker.exe <Setup.exe> <output.exe> <list.txt>
 *
 *  list.txt is UTF-16 with a mark, one file per line: source|path in the install folder
 *
 *****************************************************************************/

#include "Payload.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <io.h>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 4)
        return 2;
    FILE* pList = _wfopen(argv[3], L"rb");
    if (!pList)
        return 2;
    std::wstring strList;
    wchar_t      c;
    while (fread(&c, sizeof(c), 1, pList) == 1)
        if (c != 0xFEFF && c != L'\r')
            strList += c;
    fclose(pList);

    std::vector<Payload::SInput> files;
    for (size_t uiPos = 0; uiPos < strList.size();)
    {
        const size_t       uiEnd = std::min(strList.find(L'\n', uiPos), strList.size());
        const std::wstring strLine = strList.substr(uiPos, uiEnd - uiPos);
        const size_t       uiBar = strLine.find(L'|');
        if (uiBar != std::wstring::npos)
            files.push_back({strLine.substr(0, uiBar), strLine.substr(uiBar + 1)});
        uiPos = uiEnd + 1;
    }

    const DWORD        dwStart = GetTickCount();
    const std::wstring strError = Payload::Write(argv[1], argv[2], files,
                                                 [&](uint64_t ullDone, uint64_t ullTotal, uint64_t ullSize)
                                                 {
                                                     const double fSeconds = (GetTickCount() - dwStart) / 1000.0;
                                                     printf("\r  %3d %%   %.0f of %.0f MB packed, installer %.0f MB, %.0f s left    ",
                                                            static_cast<int>(ullDone * 100 / ullTotal), ullDone / 1048576.0, ullTotal / 1048576.0,
                                                            ullSize / 1048576.0, fSeconds * (ullTotal - ullDone) / ullDone);
                                                     fflush(stdout);
                                                 });
    printf("\n");
    if (strError.empty())
    {
        // Is the end of the file fine? Every block is checked by the installer while it unpacks
        Payload::CReader reader;
        if (reader.Open(argv[2]) && reader.GetFiles().size() == files.size())
            return 0;
        printf("ERROR: the finished file can't be read\n");
        return 1;
    }
    _setmode(_fileno(stdout), _O_U8TEXT);
    wprintf(L"ERROR: %ls\n", strError.c_str());
    DeleteFileW(argv[2]);
    return 1;
}
