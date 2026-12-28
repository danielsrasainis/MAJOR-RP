/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CMajorRpLoadReport.cpp
 *  PURPOSE:     Measures what takes the time while joining the server
 *
 *  About 130 resources start at every join. Without numbers nobody can tell which one is slow, so the client measures
 *  each of them and prints a few lines to the F8 console (also in console.log).
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpLoadReport.h"
#include <algorithm>

namespace
{
    using Clock = std::chrono::steady_clock;

    constexpr double QUIET_SECONDS = 3.0;  // nothing started for this long = the join is over
    constexpr size_t SLOWEST_COUNT = 10;

    struct SReport
    {
        bool                                    bActive = false;
        Clock::time_point                       start;
        Clock::time_point                       lastResource;
        Clock::time_point                       downloadStart;
        double                                  fCheckSeconds = 0;
        double                                  fDownloadSeconds = 0;
        double                                  fResourceSeconds = 0;
        uint                                    uiFiles = 0;
        uint                                    uiDownloads = 0;
        uint64_t                                ullFileBytes = 0;
        uint64_t                                ullDownloadBytes = 0;
        bool                                    bDownloading = false;
        std::vector<std::pair<double, SString>> resources;
    } ms_report;

    double GetSeconds(Clock::time_point from, Clock::time_point to)
    {
        return std::chrono::duration<double>(to - from).count();
    }

    double GetMegabytes(uint64_t ullBytes)
    {
        return ullBytes / 1048576.0;
    }
}  // namespace

CMajorRpLoadTimer::~CMajorRpLoadTimer()
{
    if (!ms_report.bActive)
        return;
    const auto   now = Clock::now();
    const double fSeconds = GetSeconds(m_start, now);
    if (m_strResource.empty())
    {
        ms_report.fCheckSeconds += fSeconds;
        ms_report.uiFiles++;
        ms_report.ullFileBytes += m_uiFileSize;
        return;
    }
    ms_report.fResourceSeconds += fSeconds;
    ms_report.lastResource = now;
    ms_report.resources.emplace_back(fSeconds, m_strResource);
}

void MajorRpLoadReportStart()
{
    ms_report = SReport();
    ms_report.bActive = true;
    ms_report.start = Clock::now();
}

void MajorRpLoadReportDownload(uint uiBytes)
{
    if (!ms_report.bActive)
        return;
    if (!ms_report.bDownloading)
        ms_report.downloadStart = Clock::now();
    ms_report.bDownloading = true;
    ms_report.uiDownloads++;
    ms_report.ullDownloadBytes += uiBytes;
}

void MajorRpLoadReportDownloadFinished()
{
    if (!ms_report.bActive || !ms_report.bDownloading)
        return;
    ms_report.bDownloading = false;
    ms_report.fDownloadSeconds += GetSeconds(ms_report.downloadStart, Clock::now());
}

void MajorRpLoadReportPulse()
{
    if (!ms_report.bActive || ms_report.bDownloading || ms_report.resources.empty() || GetSeconds(ms_report.lastResource, Clock::now()) < QUIET_SECONDS)
        return;
    ms_report.bActive = false;
    MajorRpCacheSaveMemo();

    CConsoleInterface* pConsole = g_pCore->GetConsole();
    pConsole->Print(
        SString("[Portland RP] Joined in %.1f s: checking files %.1f s (%u files, %.0f MB), download %.1f s (%u files, %.1f MB), scripts %.1f s (%u)",
                GetSeconds(ms_report.start, ms_report.lastResource), ms_report.fCheckSeconds, ms_report.uiFiles, GetMegabytes(ms_report.ullFileBytes),
                ms_report.fDownloadSeconds, ms_report.uiDownloads, GetMegabytes(ms_report.ullDownloadBytes), ms_report.fResourceSeconds,
                static_cast<uint>(ms_report.resources.size())));

    auto& resources = ms_report.resources;
    std::sort(resources.begin(), resources.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    SString strSlowest;
    for (size_t i = 0; i < std::min(resources.size(), SLOWEST_COUNT); i++)
        strSlowest += SString("%s%s %.2f s", i ? ", " : "", resources[i].second.c_str(), resources[i].first);
    pConsole->Print(SString("[Portland RP] Slowest: %s", strSlowest.c_str()));
    resources.clear();
}
