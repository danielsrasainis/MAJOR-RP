/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Payload.h
 *  PURPOSE:     The files inside the installer
 *
 *  installer.exe = Setup.exe + packed blocks + index + footer. All files one after another make one long stream, cut into
 *  blocks of 16 MB. Every block is packed on its own (LZMA), so they can be packed and unpacked on all processor cores.
 *
 *****************************************************************************/
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Payload
{
    constexpr uint32_t BLOCK_SIZE = 16 * 1024 * 1024;
    constexpr size_t   PROPS_SIZE = 5;  // LZMA settings in front of every block

#pragma pack(push, 1)
    struct SFooter  // the last bytes of the .exe
    {
        uint64_t ullStart;  // = size of Setup.exe without files
        uint64_t ullIndex;  // offset
        uint32_t uiIndexSize;
        uint32_t uiIndexCRC;
        char     magic[8];
    };
    struct SBlock
    {
        uint64_t ullOffset;
        uint32_t uiPackedSize;  // equal to uiSize: not packed
        uint32_t uiSize;
        uint32_t uiCRC;  // of the unpacked data
    };
#pragma pack(pop)
    constexpr char MAGIC[8] = {'P', 'R', 'P', 'S', 'E', 'T', 'U', '1'};

    struct SFile
    {
        std::wstring strPath;  // below the install folder
        uint64_t     ullSize = 0;
    };

    uint32_t CRC32(const void* pData, size_t uiSize, uint32_t uiPrevious = 0);

    class CReader
    {
    public:
        // False if the .exe has no files inside (the uninstaller) or the end of it is missing
        bool Open(const std::wstring& strExe);
        bool IsDamaged() const { return m_bDamaged; }

        const std::vector<SFile>& GetFiles() const { return m_files; }
        uint64_t                  GetTotalSize() const { return m_ullTotal; }
        uint64_t                  GetStart() const { return m_ullStart; }

        // Unpacks everything. onProgress gets the finished bytes and the current file, false stops. Returns an error or "".
        std::wstring Extract(const std::wstring& strTarget, const std::function<bool(uint64_t, const std::wstring&)>& onProgress);

    private:
        std::wstring        m_strExe;
        std::vector<SFile>  m_files;
        std::vector<SBlock> m_blocks;
        uint64_t            m_ullTotal = 0;
        uint64_t            m_ullStart = 0;
        bool                m_bDamaged = false;
    };

    struct SInput
    {
        std::wstring strSource;
        std::wstring strPath;
    };
    // Makes the installer. Returns an error or "".
    std::wstring Write(const std::wstring& strStub, const std::wstring& strOutput, const std::vector<SInput>& files,
                       const std::function<void(uint64_t, uint64_t, uint64_t)>& onProgress);
}  // namespace Payload
