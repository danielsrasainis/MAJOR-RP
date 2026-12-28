/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CMajorRpLoadReport.h
 *  PURPOSE:     Measures what takes the time while joining the server
 *
 *****************************************************************************/
#pragma once

#include <chrono>

// Adds its lifetime to one part of the report
class CMajorRpLoadTimer
{
public:
    // A file compared with the server's version
    explicit CMajorRpLoadTimer(uint uiFileSize) : m_uiFileSize(uiFileSize) {}
    // Scripts and models of one resource
    explicit CMajorRpLoadTimer(const SString& strResource) : m_strResource(strResource) {}
    ~CMajorRpLoadTimer();

    CMajorRpLoadTimer(const CMajorRpLoadTimer&) = delete;
    CMajorRpLoadTimer& operator=(const CMajorRpLoadTimer&) = delete;

private:
    const std::chrono::steady_clock::time_point m_start = std::chrono::steady_clock::now();
    const SString                               m_strResource;
    const uint                                  m_uiFileSize = 0;
};

void MajorRpLoadReportStart();                 // the server accepted the connection
void MajorRpLoadReportDownload(uint uiBytes);  // a file has to be downloaded
void MajorRpLoadReportDownloadFinished();
void MajorRpLoadReportPulse();  // prints the report to the F8 console once everything has started
