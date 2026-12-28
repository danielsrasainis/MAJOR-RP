/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CMajorRpFileMemo.h
 *  PURPOSE:     Remembers the checksums of the downloaded files between two starts of the game
 *
 *  Joining compares about 4100 files with the server's checksums. Opening them took 17.5 of 27.4 seconds (Danex's PC,
 *  2026-12-28), and they are the same files every time. A file is only opened again if its size or its last write time has
 *  changed. Scripts are still checked from their contents when they are loaded.
 *
 *  Only needs the standard library and Windows, so it can be tested on its own.
 *
 *****************************************************************************/
#pragma once

#include <windows.h>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

class CMajorRpFileMemo
{
public:
    struct SStamp
    {
        uint64_t ullSize = 0;
        uint64_t ullWriteTime = 0;  // in 100 ns
        bool     operator==(const SStamp&) const = default;
    };

    struct SEntry
    {
        SStamp        stamp;
        uint32_t      uiCRC = 0;
        unsigned char md5[16] = {};
        bool          bScrambled = false;
    };

    static bool GetStamp(const std::wstring& strPath, SStamp& stamp)
    {
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (!GetFileAttributesExW(strPath.c_str(), GetFileExInfoStandard, &data) || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            return false;
        stamp.ullSize = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        stamp.ullWriteTime = (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
        return true;
    }

    // Was the file written long enough ago to notice another write by its time?
    static bool IsSettled(const SStamp& stamp)
    {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        const uint64_t ullNow = (static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
        return ullNow >= stamp.ullWriteTime + 20000000;
    }

    bool Find(const std::wstring& strPath, SEntry& entry)
    {
        SStamp stamp;
        if (!GetStamp(strPath, stamp))
            return false;
        std::lock_guard lock(m_mutex);
        const auto      it = m_entries.find(strPath);
        if (it == m_entries.end() || !(it->second.entry.stamp == stamp))
            return false;
        it->second.bUsed = true;
        entry = it->second.entry;
        return true;
    }

    void Set(const std::wstring& strPath, const SEntry& entry)
    {
        std::lock_guard lock(m_mutex);
        m_entries[strPath] = {entry, true};
        m_bChanged = true;
    }

    // Unreadable data (another PC, damaged file) is ignored: the files are just checked again
    bool Deserialize(const std::string& strData)
    {
        std::lock_guard lock(m_mutex);
        size_t          uiPos = 0;
        const auto      Read = [&](void* pOut, size_t uiSize)
        {
            if (strData.size() - uiPos < uiSize)
                return false;
            memcpy(pOut, strData.data() + uiPos, uiSize);
            uiPos += uiSize;
            return true;
        };

        uint64_t ullHash = 0;
        if (!Read(&ullHash, sizeof(ullHash)) || ullHash != Hash(strData, uiPos))
            return false;
        while (uiPos < strData.size())
        {
            uint16_t usLength;
            SItem    item;
            if (!Read(&usLength, sizeof(usLength)) || (strData.size() - uiPos) / sizeof(wchar_t) < usLength)
                return false;
            std::wstring  strPath(usLength, 0);
            unsigned char ucScrambled;
            if (!Read(strPath.data(), usLength * sizeof(wchar_t)) || !Read(&item.entry.stamp.ullSize, 8) || !Read(&item.entry.stamp.ullWriteTime, 8) ||
                !Read(&item.entry.uiCRC, 4) || !Read(item.entry.md5, 16) || !Read(&ucScrambled, 1))
                return false;
            item.entry.bScrambled = ucScrambled != 0;
            m_entries.emplace(std::move(strPath), item);
        }
        return true;
    }

    // Returns an empty string if there is nothing new. Files that weren't used since the start are forgotten.
    std::string Serialize()
    {
        std::lock_guard lock(m_mutex);
        if (!m_bChanged)
            return {};
        m_bChanged = false;

        std::string strData(sizeof(uint64_t), 0);
        const auto  Write = [&](const void* pIn, size_t uiSize) { strData.append(static_cast<const char*>(pIn), uiSize); };
        for (const auto& [strPath, item] : m_entries)
        {
            if (!item.bUsed || strPath.size() > 0xFFFF)
                continue;
            const uint16_t      usLength = static_cast<uint16_t>(strPath.size());
            const unsigned char ucScrambled = item.entry.bScrambled;
            Write(&usLength, sizeof(usLength));
            Write(strPath.data(), usLength * sizeof(wchar_t));
            Write(&item.entry.stamp.ullSize, 8);
            Write(&item.entry.stamp.ullWriteTime, 8);
            Write(&item.entry.uiCRC, 4);
            Write(item.entry.md5, 16);
            Write(&ucScrambled, 1);
        }
        const uint64_t ullHash = Hash(strData, sizeof(uint64_t));
        memcpy(strData.data(), &ullHash, sizeof(ullHash));
        return strData;
    }

private:
    struct SItem
    {
        SEntry entry;
        bool   bUsed = false;
    };

    static uint64_t Hash(const std::string& strData, size_t uiFrom)  // FNV-1a
    {
        uint64_t ullHash = 14695981039346656037ull;
        for (size_t i = uiFrom; i < strData.size(); i++)
            ullHash = (ullHash ^ static_cast<unsigned char>(strData[i])) * 1099511628211ull;
        return ullHash;
    }

    std::mutex                              m_mutex;
    std::unordered_map<std::wstring, SItem> m_entries;
    bool                                    m_bChanged = false;
};
