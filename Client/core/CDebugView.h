/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CDebugView.h
 *  PURPOSE:     Header file for debug view class
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#pragma once

#include "CGUI.h"
#include <gui/CGUI.h>
#include "CChat.h"
#include <deque>

#define DEBUGVIEW_WIDTH      576                         // Debugview default width
#define DEBUGVIEW_TEXT_COLOR CColor(235, 221, 178, 255)  // Debugview default text color

class CDebugView : public CChat
{
public:
    CDebugView(CGUI* pManager, const CVector2D& vecPosition);

    void Draw(bool bUseCacheTexture, bool bAllowOutline);
    void Output(const char* szText, bool bColorCoded);

#if MAJORRP_DEBUGVIEW_V2
    // Portland RP: own store + drawing (CChat lines are not used)
    void Clear();
#endif

protected:
    // Debug view doesn't support position changes unlike chat box
    void UpdatePosition() override {};

#if MAJORRP_DEBUGVIEW_V2
    enum class EEntryType
    {
        NONE,
        INFO,
        WARNING,
        ERROR_,
    };
    struct SEntry
    {
        EEntryType  type = EEntryType::NONE;
        std::string strSource;   // "resource\\file.lua:12" (empty if none)
        std::string strMessage;
        unsigned    uiDupCount = 1;
        CColor      color;       // colour the line was sent with (used when there is no type)
    };
    std::deque<SEntry> m_Entries;
    int                m_iEntryScroll = 0;
    long long          m_llLastScrollTime = 0;

    void DrawV2();
#endif
};
