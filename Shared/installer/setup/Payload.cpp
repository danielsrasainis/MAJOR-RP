/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Payload.cpp
 *  PURPOSE:     The files inside the installer
 *
 *****************************************************************************/

#include "Payload.h"
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

extern "C"
{
#include "Alloc.h"
#include "LzmaDec.h"
#include "LzmaEnc.h"
}

namespace
{
    class CFile
    {
    public:
        ~CFile() { Close(); }
        bool Open(const std::wstring& strPath, bool bWrite)
        {
            Close();
            m_hFile = CreateFileW(strPath.c_str(), bWrite ? GENERIC_WRITE : GENERIC_READ, bWrite ? 0 : FILE_SHARE_READ, nullptr,
                                  bWrite ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            return m_hFile != INVALID_HANDLE_VALUE;
        }
        void Close()
        {
            if (m_hFile != INVALID_HANDLE_VALUE)
                CloseHandle(m_hFile);
            m_hFile = INVALID_HANDLE_VALUE;
        }
        bool Read(void* pData, size_t uiSize)
        {
            DWORD dwDone = 0;
            return ReadFile(m_hFile, pData, static_cast<DWORD>(uiSize), &dwDone, nullptr) && dwDone == uiSize;
        }
        bool Write(const void* pData, size_t uiSize)
        {
            DWORD dwDone = 0;
            return WriteFile(m_hFile, pData, static_cast<DWORD>(uiSize), &dwDone, nullptr) && dwDone == uiSize;
        }
        bool Seek(uint64_t ullOffset)
        {
            LARGE_INTEGER offset;
            offset.QuadPart = static_cast<LONGLONG>(ullOffset);
            return SetFilePointerEx(m_hFile, offset, nullptr, FILE_BEGIN) != FALSE;
        }
        uint64_t GetSize() const
        {
            LARGE_INTEGER size{};
            GetFileSizeEx(m_hFile, &size);
            return static_cast<uint64_t>(size.QuadPart);
        }

    private:
        HANDLE m_hFile = INVALID_HANDLE_VALUE;
    };

    void MakeFolders(const std::wstring& strFile)
    {
        for (size_t i = strFile.find(L'\\', 3); i != std::wstring::npos; i = strFile.find(L'\\', i + 1))
            CreateDirectoryW(strFile.substr(0, i).c_str(), nullptr);
    }

    // Works on numbered jobs with several threads and hands the results over in order. fnWork runs on the threads,
    // fnTake on the caller's. Not more than two results per thread wait in memory.
    template <class T>
    bool RunInOrder(size_t uiJobs, size_t uiThreads, const std::function<bool(size_t, T&)>& fnWork, const std::function<bool(size_t, T&)>& fnTake)
    {
        std::mutex               mutex;
        std::condition_variable  changed;
        std::map<size_t, T>      results;
        size_t                   uiNext = 0;
        size_t                   uiTaken = 0;
        bool                     bFailed = false;
        std::vector<std::thread> threads;
        for (size_t i = 0; i < uiThreads; i++)
        {
            threads.emplace_back(
                [&]
                {
                    for (;;)
                    {
                        size_t uiJob;
                        {
                            std::unique_lock lock(mutex);
                            changed.wait(lock, [&] { return bFailed || uiNext >= uiJobs || uiNext < uiTaken + uiThreads * 2; });
                            if (bFailed || uiNext >= uiJobs)
                                return;
                            uiJob = uiNext++;
                        }
                        T    result;
                        bool bOk = false;
                        try
                        {
                            bOk = fnWork(uiJob, result);
                        }
                        catch (const std::bad_alloc&)
                        {
                        }
                        {
                            std::lock_guard lock(mutex);
                            if (bOk)
                                results.emplace(uiJob, std::move(result));
                            else
                                bFailed = true;
                        }
                        changed.notify_all();
                    }
                });
        }
        for (; uiTaken < uiJobs;)
        {
            T result;
            {
                std::unique_lock lock(mutex);
                changed.wait(lock, [&] { return bFailed || results.count(uiTaken); });
                if (bFailed)
                    break;
                auto it = results.find(uiTaken);
                result = std::move(it->second);
                results.erase(it);
            }
            const bool bOk = fnTake(uiTaken, result);
            {
                std::lock_guard lock(mutex);
                uiTaken++;
                if (!bOk)
                    bFailed = true;
            }
            changed.notify_all();
        }
        for (std::thread& thread : threads)
            thread.join();
        return !bFailed;
    }

    size_t GetThreadCount(size_t uiMax)
    {
        return std::clamp<size_t>(std::thread::hardware_concurrency(), 1, uiMax);
    }

    template <class T>
    void Append(std::vector<char>& data, const T& value)
    {
        const char* p = reinterpret_cast<const char*>(&value);
        data.insert(data.end(), p, p + sizeof(value));
    }
}  // namespace

uint32_t Payload::CRC32(const void* pData, size_t uiSize, uint32_t uiPrevious)
{
    static const auto table = []
    {
        std::vector<uint32_t> t(256);
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t             c = ~uiPrevious;
    const unsigned char* p = static_cast<const unsigned char*>(pData);
    for (size_t i = 0; i < uiSize; i++)
        c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

bool Payload::CReader::Open(const std::wstring& strExe)
{
    m_strExe = strExe;
    CFile   file;
    SFooter footer;
    if (!file.Open(strExe, false))
        return false;
    const uint64_t ullSize = file.GetSize();
    if (ullSize < sizeof(footer) || !file.Seek(ullSize - sizeof(footer)) || !file.Read(&footer, sizeof(footer)))
        return false;
    if (memcmp(footer.magic, MAGIC, sizeof(MAGIC)) != 0)
        return false;

    m_bDamaged = true;
    if (footer.uiIndexSize > 64 * 1024 * 1024 || footer.ullIndex + footer.uiIndexSize + sizeof(footer) != ullSize)
        return false;
    std::vector<char> index(footer.uiIndexSize);
    if (!file.Seek(footer.ullIndex) || !file.Read(index.data(), index.size()) || CRC32(index.data(), index.size()) != footer.uiIndexCRC)
        return false;

    size_t     uiPos = 0;
    const auto read = [&](void* pOut, size_t uiBytes)
    {
        if (index.size() - uiPos < uiBytes)
            return false;
        memcpy(pOut, index.data() + uiPos, uiBytes);
        uiPos += uiBytes;
        return true;
    };
    uint32_t uiFiles, uiBlocks;
    if (!read(&uiFiles, 4) || !read(&uiBlocks, 4))
        return false;
    for (uint32_t i = 0; i < uiFiles; i++)
    {
        SFile    entry;
        uint16_t usLength;
        if (!read(&entry.ullSize, 8) || !read(&usLength, 2))
            return false;
        entry.strPath.resize(usLength);
        if (!read(entry.strPath.data(), usLength * sizeof(wchar_t)))
            return false;
        // Never outside the install folder
        if (entry.strPath.empty() || entry.strPath.find(L':') != std::wstring::npos || entry.strPath.find(L"..") != std::wstring::npos ||
            entry.strPath[0] == L'\\')
            return false;
        m_ullTotal += entry.ullSize;
        m_files.push_back(std::move(entry));
    }
    uint64_t ullUnpacked = 0;
    for (uint32_t i = 0; i < uiBlocks; i++)
    {
        SBlock block;
        if (!read(&block, sizeof(block)) || block.uiSize > BLOCK_SIZE || block.uiPackedSize > BLOCK_SIZE ||
            block.ullOffset + block.uiPackedSize > footer.ullIndex)
            return false;
        ullUnpacked += block.uiSize;
        m_blocks.push_back(block);
    }
    if (ullUnpacked != m_ullTotal)
        return false;
    m_ullStart = footer.ullStart;
    m_bDamaged = false;
    return true;
}

std::wstring Payload::CReader::Extract(const std::wstring& strTarget, const std::function<bool(uint64_t, const std::wstring&)>& onProgress)
{
    CFile      source;
    std::mutex sourceMutex;
    if (!source.Open(m_strExe, false))
        return L"The installer file can't be opened.";

    std::wstring strError;
    std::mutex   errorMutex;
    const auto   fail = [&](const std::wstring& strText)
    {
        std::lock_guard lock(errorMutex);
        if (strError.empty())
            strError = strText;
        return false;
    };

    const auto unpack = [&](size_t uiBlock, std::vector<unsigned char>& data)
    {
        const SBlock&              block = m_blocks[uiBlock];
        std::vector<unsigned char> packed(block.uiPackedSize);
        {
            std::lock_guard lock(sourceMutex);
            if (!source.Seek(block.ullOffset) || !source.Read(packed.data(), packed.size()))
                return fail(L"The installer file can't be read.");
        }
        if (block.uiPackedSize == block.uiSize)
            data = std::move(packed);
        else
        {
            data.resize(block.uiSize);
            SizeT       uiOut = data.size();
            SizeT       uiIn = packed.size() - PROPS_SIZE;
            ELzmaStatus status;
            if (LzmaDecode(data.data(), &uiOut, packed.data() + PROPS_SIZE, &uiIn, packed.data(), PROPS_SIZE, LZMA_FINISH_ANY, &status, &g_Alloc) != SZ_OK ||
                uiOut != data.size())
                return fail(L"The installer file is damaged. Please download it again.");
        }
        if (CRC32(data.data(), data.size()) != block.uiCRC)
            return fail(L"The installer file is damaged. Please download it again.");
        return true;
    };

    size_t   uiFile = 0;
    uint64_t ullLeft = 0;
    uint64_t ullDone = 0;
    CFile    target;
    // Opens the next file; empty ones are finished right away
    const auto next = [&]
    {
        while (uiFile < m_files.size())
        {
            const std::wstring strPath = strTarget + L"\\" + m_files[uiFile].strPath;
            MakeFolders(strPath);
            SetFileAttributesW(strPath.c_str(), FILE_ATTRIBUTE_NORMAL);  // an old read-only file would refuse to be replaced
            if (!target.Open(strPath, true))
                return fail(L"This file can't be written:\n" + strPath + L"\n\nClose the game if it is running and try again.");
            ullLeft = m_files[uiFile].ullSize;
            if (ullLeft)
                return true;
            target.Close();
            uiFile++;
        }
        return true;
    };
    if (!next())
        return strError;

    const auto write = [&](size_t, std::vector<unsigned char>& data)
    {
        for (size_t uiPos = 0; uiPos < data.size();)
        {
            const size_t uiPart = static_cast<size_t>(std::min<uint64_t>(ullLeft, data.size() - uiPos));
            if (!target.Write(data.data() + uiPos, uiPart))
                return fail(GetLastError() == ERROR_DISK_FULL ? L"There is not enough free space on the disk."
                                                              : L"This file can't be written:\n" + strTarget + L"\\" + m_files[uiFile].strPath);
            uiPos += uiPart;
            ullDone += uiPart;
            ullLeft -= uiPart;
            if (!onProgress(ullDone, m_files[uiFile].strPath))
                return fail(L"-");
            if (!ullLeft)
            {
                target.Close();
                uiFile++;
                if (!next())
                    return false;
            }
        }
        return true;
    };
    if (!RunInOrder<std::vector<unsigned char>>(m_blocks.size(), GetThreadCount(6), unpack, write) && strError.empty())
        strError = L"There is not enough free memory.";
    return strError;
}

std::wstring Payload::Write(const std::wstring& strStub, const std::wstring& strOutput, const std::vector<SInput>& files,
                            const std::function<void(uint64_t, uint64_t, uint64_t)>& onProgress)
{
    CFile output, input;
    if (!input.Open(strStub, false))
        return L"Can't open " + strStub;
    std::vector<char> stub(static_cast<size_t>(input.GetSize()));
    if (!input.Read(stub.data(), stub.size()))
        return L"Can't read " + strStub;
    if (!output.Open(strOutput, true) || !output.Write(stub.data(), stub.size()))
        return L"Can't write " + strOutput;

    std::vector<uint64_t> starts;  // where each file begins in the long stream
    uint64_t              ullTotal = 0;
    for (const SInput& file : files)
    {
        if (!input.Open(file.strSource, false))
            return L"Can't open " + file.strSource;
        starts.push_back(ullTotal);
        ullTotal += input.GetSize();
    }
    starts.push_back(ullTotal);

    struct SPacked
    {
        std::vector<unsigned char> data;
        SBlock                     block{};
    };
    std::wstring strError;
    std::mutex   errorMutex;
    const auto   pack = [&](size_t uiBlock, SPacked& packed)
    {
        const uint64_t             ullFrom = static_cast<uint64_t>(uiBlock) * BLOCK_SIZE;
        const uint32_t             uiSize = static_cast<uint32_t>(std::min<uint64_t>(BLOCK_SIZE, ullTotal - ullFrom));
        std::vector<unsigned char> data(uiSize);
        size_t                     uiFile = std::upper_bound(starts.begin(), starts.end(), ullFrom) - starts.begin() - 1;
        for (uint32_t uiPos = 0; uiPos < uiSize; uiFile++)
        {
            const uint64_t ullInFile = ullFrom + uiPos - starts[uiFile];
            const uint32_t uiPart = static_cast<uint32_t>(std::min<uint64_t>(uiSize - uiPos, starts[uiFile + 1] - starts[uiFile] - ullInFile));
            CFile          file;
            if (uiPart && (!file.Open(files[uiFile].strSource, false) || !file.Seek(ullInFile) || !file.Read(data.data() + uiPos, uiPart)))
            {
                std::lock_guard lock(errorMutex);
                strError = L"Can't read " + files[uiFile].strSource;
                return false;
            }
            uiPos += uiPart;
        }

        CLzmaEncProps props;
        LzmaEncProps_Init(&props);
        props.level = 7;
        props.dictSize = BLOCK_SIZE;
        props.numThreads = 1;
        SizeT uiPropsSize = PROPS_SIZE;
        SizeT uiPacked = uiSize;  // more than this isn't worth it
        packed.data.resize(PROPS_SIZE + uiSize);
        const SRes result = LzmaEncode(packed.data.data() + PROPS_SIZE, &uiPacked, data.data(), uiSize, &props, packed.data.data(), &uiPropsSize, 0, nullptr,
                                       &g_Alloc, &g_Alloc);
        packed.block.uiSize = uiSize;
        packed.block.uiCRC = CRC32(data.data(), uiSize);
        if (result == SZ_OK && uiPacked + PROPS_SIZE < uiSize)
            packed.data.resize(PROPS_SIZE + uiPacked);
        else
            packed.data = std::move(data);
        packed.block.uiPackedSize = static_cast<uint32_t>(packed.data.size());
        return true;
    };

    std::vector<SBlock> blocks;
    uint64_t            ullOffset = stub.size();
    uint64_t            ullDone = 0;
    const auto          store = [&](size_t, SPacked& packed)
    {
        packed.block.ullOffset = ullOffset;
        blocks.push_back(packed.block);
        if (!output.Write(packed.data.data(), packed.data.size()))
        {
            strError = L"Can't write " + strOutput + L" (is the disk full?)";
            return false;
        }
        ullOffset += packed.data.size();
        ullDone += packed.block.uiSize;
        onProgress(ullDone, ullTotal, ullOffset);
        return true;
    };
    const size_t uiBlocks = static_cast<size_t>((ullTotal + BLOCK_SIZE - 1) / BLOCK_SIZE);
    if (!RunInOrder<SPacked>(uiBlocks, GetThreadCount(8), pack, store))
        return strError.empty() ? L"Not enough free memory" : strError;

    std::vector<char> index;
    Append(index, static_cast<uint32_t>(files.size()));
    Append(index, static_cast<uint32_t>(blocks.size()));
    for (size_t i = 0; i < files.size(); i++)
    {
        Append(index, static_cast<uint64_t>(starts[i + 1] - starts[i]));
        Append(index, static_cast<uint16_t>(files[i].strPath.size()));
        for (wchar_t c : files[i].strPath)
            Append(index, c);
    }
    for (const SBlock& block : blocks)
        Append(index, block);
    SFooter footer{stub.size(), ullOffset, static_cast<uint32_t>(index.size()), CRC32(index.data(), index.size()), {}};
    memcpy(footer.magic, MAGIC, sizeof(MAGIC));
    if (!output.Write(index.data(), index.size()) || !output.Write(&footer, sizeof(footer)))
        return L"Can't write " + strOutput;
    return {};
}
