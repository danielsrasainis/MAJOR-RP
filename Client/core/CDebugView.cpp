/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CDebugView.cpp
 *  PURPOSE:     In-game debug view window implementation
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"

extern CCore* g_pCore;
extern CChat* g_pChat;

CDebugView::CDebugView(CGUI* pManager, const CVector2D& vecPosition) : CChat()
{
    CChat* pChat = g_pChat;
    g_pChat = this;

    m_pManager = pManager;

    CVector2D vecResolution = m_pManager->GetResolution();
    m_vecScale = CVector2D(vecResolution.fX / 800.0f, vecResolution.fY / 600.0f);
    m_vecBackgroundPosition = vecPosition * vecResolution;

    m_bUseCEGUI = false;
    m_ulChatLineLife = 0;
    m_ulChatLineFadeOut = 0;
    m_bCssStyleText = false;
    m_bCssStyleBackground = false;
    m_bVisible = false;
    m_bInputVisible = false;
    m_uiNumLines = 7;
    m_uiMostRecentLine = 0;
    m_uiScrollOffset = 0;
    m_fSmoothScroll = 0;
    m_fSmoothLastTimeSeconds = 0;
    m_fSmoothAllowAfter = 0;
    m_fSmoothScrollResetTime = 0;
    m_fSmoothRepeatTimer = 0;
    m_pFont = m_pManager->GetBoldFont();
    m_pDXFont = NULL;
    SetDxFont(g_pCore->GetGraphics()->GetFont());
    m_fNativeWidth = DEBUGVIEW_WIDTH;
    m_fRcpUsingDxFontScale = 1;
    m_bCanChangeWidth = false;
    m_iScrollingBack = 0;
    m_fCssStyleOverrideAlpha = 0.0f;
    m_fBackgroundAlpha = 0.0f;
    m_fInputBackgroundAlpha = 0.f;
    m_pCacheTexture = NULL;
    m_iCacheTextureRevision = 0;
    m_iReportCount = 0;
    m_Color = CColor(0, 0, 0, 100);
    m_TextColor = DEBUGVIEW_TEXT_COLOR;
    unsigned long ulBackgroundColor = COLOR_ARGB(m_Color.A, m_Color.R, m_Color.G, m_Color.B);

    m_pBackground = m_pManager->CreateStaticImage();
    m_pBackgroundTexture = m_pManager->CreateTexture();

    m_pBackgroundTexture->LoadFromMemory(&ulBackgroundColor, 1, 1);
    m_pBackground->LoadFromTexture(m_pBackgroundTexture);
    m_pBackground->MoveToBack();
    m_pBackground->SetPosition(m_vecBackgroundPosition);
    m_pBackground->SetSize(m_vecBackgroundSize);
    m_pBackground->SetEnabled(false);
    m_pBackground->SetVisible(false);

    m_pInput = NULL;
    m_pInputTexture = NULL;

    g_pChat = pChat;

    UpdateGUI();
}

void CDebugView::Draw(bool bUseCacheTexture, bool bAllowOutline)
{
#if MAJORRP_DEBUGVIEW_V2
    if (m_pBackground)
        m_pBackground->SetVisible(false);
    if (!m_bVisible)
        return;
    DrawV2();
#else
    // Are we visible?
    if (!m_bVisible)
        return;

    // Make the chat use our data, dirty as you like!
    CChat* pChat = g_pChat;
    g_pChat = this;

    // Force the window on screen
    CVector2D vecPosition(0.23f, 0.985f);
    CVector2D vecResolution = m_pManager->GetResolution();
    float     height = m_uiNumLines * GetFontHeight(1) * m_vecScale.fY;
    m_vecBackgroundPosition = vecPosition * vecResolution - CVector2D(0, height);
    m_vecBackgroundPosition.fX = Round(m_vecBackgroundPosition.fX);
    m_vecBackgroundPosition.fY = Round(m_vecBackgroundPosition.fY);
    m_pBackground->SetPosition(m_vecBackgroundPosition);

    CChat::Draw(bUseCacheTexture, bAllowOutline);
    g_pChat = pChat;
#endif
}

void CDebugView::Output(const char* szText, bool bColorCoded)
{
#if MAJORRP_DEBUGVIEW_V2
    if (!szText)
        return;
    SEntry entry;
    entry.color = m_TextColor;
    std::string strText = bColorCoded ? std::string(RemoveColorCodes(szText)) : std::string(szText);

    // Strip line breaks
    for (char& c : strText)
        if (c == '\n' || c == '\r' || c == '\t')
            c = ' ';

    // "  [DUP x3]" at the end (CDuplicateLineFilter)
    size_t dupPos = strText.rfind("[DUP x");
    if (dupPos != std::string::npos && !strText.empty() && strText.back() == ']')
    {
        entry.uiDupCount = std::max(1, atoi(strText.c_str() + dupPos + 6));
        strText.erase(dupPos);
        while (!strText.empty() && strText.back() == ' ')
            strText.pop_back();
    }

    // Type prefix
    struct
    {
        const char* szPrefix;
        EEntryType  type;
    } static const prefixes[] = {{"ERROR: ", EEntryType::ERROR_}, {"WARNING: ", EEntryType::WARNING}, {"INFO: ", EEntryType::INFO}};
    for (const auto& prefix : prefixes)
    {
        size_t len = strlen(prefix.szPrefix);
        if (strText.compare(0, len, prefix.szPrefix) == 0)
        {
            entry.type = prefix.type;
            strText.erase(0, len);
            break;
        }
    }

    // Source "folder\\file.lua:45: message"
    size_t colon = strText.find(": ");
    if (colon != std::string::npos && colon > 0)
    {
        std::string strSource = strText.substr(0, colon);
        size_t      lastColon = strSource.rfind(':');
        bool        bHasLine = lastColon != std::string::npos && lastColon + 1 < strSource.size() &&
                        strSource.find_first_not_of("0123456789", lastColon + 1) == std::string::npos;
        if (strSource.find(' ') == std::string::npos && (bHasLine || strSource.find(".lua") != std::string::npos))
        {
            entry.strSource = strSource;
            strText.erase(0, colon + 2);
        }
    }
    entry.strMessage = strText;

    m_Entries.push_back(entry);
    while (m_Entries.size() > 100)
        m_Entries.pop_front();
    if (m_iEntryScroll > 0)
        m_iEntryScroll = std::min<int>(m_iEntryScroll + 1, (int)m_Entries.size() - 1);
#else
    CChat* pChat = g_pChat;
    g_pChat = this;
    CChat::Output(szText, bColorCoded);
    g_pChat = pChat;
#endif
}

#if MAJORRP_DEBUGVIEW_V2
//
// Portland RP debug view (Danex 2026-12-03, preview "A2 final"):
// one panel at the bottom centre with the same look as the chat-system chat box
// (fill 14,16,22 alpha 215, radius 14, 1px white edge alpha 16), Roboto,
// a coloured WARN / INFO / ERROR tag, grey file name, white message and an "xN" badge for repeats.
//
void CDebugView::Clear()
{
    m_Entries.clear();
    m_iEntryScroll = 0;
}

namespace
{
    CGraphicsInterface* Gfx() { return g_pCore->GetGraphics(); }

    unsigned long WithAlpha(unsigned char r, unsigned char g, unsigned char b, float a)
    {
        int ia = (int)(a + 0.5f);
        return COLOR_ARGB((unsigned char)std::max(0, std::min(255, ia)), r, g, b);
    }

    // Horizontal span of a rounded rect at row iRow (0..h-1); returns false if nothing to draw.
    // fInset = distance of the edge from the side, used for anti aliased ends.
    float RowInset(int iRow, int h, float r)
    {
        float fy;
        if (iRow < r)
            fy = r - (iRow + 0.5f);
        else if (iRow >= h - r)
            fy = (iRow + 0.5f) - (h - r);
        else
            return 0;
        if (fy > r)
            fy = r;
        return r - sqrtf(std::max(0.f, r * r - fy * fy));
    }

    // Filled anti aliased rounded rectangle, drawn row by row so semi transparent colours don't overlap
    void DrawRoundRect(int x, int y, int w, int h, float r, unsigned char R, unsigned char G, unsigned char B, unsigned char A)
    {
        if (w <= 0 || h <= 0)
            return;
        r = std::min(r, std::min(w, h) * 0.5f);
        int iCorner = (int)ceilf(r);

        // Middle block in one go
        if (h - 2 * iCorner > 0)
            Gfx()->DrawRectangle((float)x, (float)(y + iCorner), (float)w, (float)(h - 2 * iCorner), COLOR_ARGB(A, R, G, B));

        for (int i = 0; i < h; i++)
        {
            if (i >= iCorner && i < h - iCorner)
                continue;
            float fInset = RowInset(i, h, r);
            int   iFull = (int)ceilf(fInset);
            float fCover = iFull - fInset;  // coverage of the partly covered pixel at each end
            int   iSpan = w - 2 * iFull;
            if (iSpan > 0)
                Gfx()->DrawRectangle((float)(x + iFull), (float)(y + i), (float)iSpan, 1, COLOR_ARGB(A, R, G, B));
            if (iFull > 0 && fCover > 0.02f && iSpan >= 0)
            {
                unsigned long c = WithAlpha(R, G, B, A * fCover);
                Gfx()->DrawRectangle((float)(x + iFull - 1), (float)(y + i), 1, 1, c);
                Gfx()->DrawRectangle((float)(x + w - iFull), (float)(y + i), 1, 1, c);
            }
        }
    }

    // Rounded outline of width iThick (the "xN" badge)
    void DrawRoundRing(int x, int y, int w, int h, float r, int iThick, unsigned char R, unsigned char G, unsigned char B, unsigned char A)
    {
        r = std::min(r, std::min(w, h) * 0.5f);
        float ri = std::max(0.f, r - iThick);
        int   wi = w - 2 * iThick, hi = h - 2 * iThick;
        for (int i = 0; i < h; i++)
        {
            float fInset = RowInset(i, h, r);
            int   iFull = (int)ceilf(fInset);
            float fCover = iFull - fInset;
            int   x0 = x + iFull, x1 = x + w - iFull;  // outer span [x0, x1)
            if (iFull > 0 && fCover > 0.02f)
            {
                unsigned long c = WithAlpha(R, G, B, A * fCover);
                Gfx()->DrawRectangle((float)(x0 - 1), (float)(y + i), 1, 1, c);
                Gfx()->DrawRectangle((float)x1, (float)(y + i), 1, 1, c);
            }
            int ii = i - iThick;
            if (ii < 0 || ii >= hi)
            {
                if (x1 > x0)
                    Gfx()->DrawRectangle((float)x0, (float)(y + i), (float)(x1 - x0), 1, COLOR_ARGB(A, R, G, B));
                continue;
            }
            float fInner = RowInset(ii, hi, ri);
            int   xi0 = x + iThick + (int)floorf(fInner), xi1 = x + iThick + wi - (int)floorf(fInner);
            if (xi0 > x0)
                Gfx()->DrawRectangle((float)x0, (float)(y + i), (float)(xi0 - x0), 1, COLOR_ARGB(A, R, G, B));
            if (x1 > xi1)
                Gfx()->DrawRectangle((float)xi1, (float)(y + i), (float)(x1 - xi1), 1, COLOR_ARGB(A, R, G, B));
        }
    }

    struct SFont
    {
        ID3DXFont* pFont = nullptr;
        float      fScale = 1;  // draw scale to use with pFont
        float      fHeight = 0;
    };

    SFont GetDebugFont(eFontType type, float fPixelHeight, const char* szUser)
    {
        SFont font;
        float fRequested = fPixelHeight / 15.0f;  // Roboto fonts are created 15px high
        float fUsed = 1;
        font.pFont = Gfx()->GetFont(type, &fUsed, fRequested, szUser);
        font.fScale = fRequested / std::max(0.01f, fUsed);
        font.fHeight = Gfx()->GetDXFontHeight(font.fScale, font.pFont);
        return font;
    }

    float TextWidth(const SFont& font, const std::string& str) { return Gfx()->GetDXTextExtent(str.c_str(), font.fScale, font.pFont); }

    void DrawDebugText(const SFont& font, float x, float y, const std::string& str, unsigned long ulColor, bool bShadow)
    {
        int ix = (int)x, iy = (int)y;
        int iw = (int)(TextWidth(font, str) + 4), ih = (int)(font.fHeight + 2);
        if (bShadow)
            Gfx()->DrawString(ix + 1, iy + 1, ix + 1 + iw, iy + 1 + ih, COLOR_ARGB(150, 0, 0, 0), str.c_str(), font.fScale, font.fScale,
                              DT_LEFT | DT_TOP | DT_NOCLIP | DT_SINGLELINE, font.pFont);
        Gfx()->DrawString(ix, iy, ix + iw, iy + ih, ulColor, str.c_str(), font.fScale, font.fScale, DT_LEFT | DT_TOP | DT_NOCLIP | DT_SINGLELINE,
                          font.pFont);
    }

    // Word wrap: first line has fFirstWidth, the rest fWidth
    std::vector<std::string> WrapText(const SFont& font, const std::string& str, float fFirstWidth, float fWidth)
    {
        std::vector<std::string> lines;
        std::string              cur;
        size_t                   pos = 0;
        while (pos <= str.size())
        {
            size_t      next = str.find(' ', pos);
            std::string word = str.substr(pos, next == std::string::npos ? std::string::npos : next - pos);
            std::string test = cur.empty() ? word : cur + " " + word;
            float       fMax = lines.empty() ? fFirstWidth : fWidth;
            if (TextWidth(font, test) <= fMax || cur.empty())
            {
                // Very long word without spaces: cut it
                if (cur.empty() && TextWidth(font, test) > fMax)
                {
                    std::string piece;
                    for (char c : word)
                    {
                        if (!piece.empty() && TextWidth(font, piece + c) > (lines.empty() ? fFirstWidth : fWidth))
                        {
                            lines.push_back(piece);
                            piece.clear();
                        }
                        piece += c;
                    }
                    cur = piece;
                }
                else
                    cur = test;
            }
            else
            {
                lines.push_back(cur);
                cur = word;
            }
            if (next == std::string::npos)
                break;
            pos = next + 1;
        }
        lines.push_back(cur);
        return lines;
    }
}  // namespace

void CDebugView::DrawV2()
{
    if (m_Entries.empty())
        return;

    // Scrolling (debug scroll up/down commands)
    long long llNow = GetTickCount64_();
    if (m_iScrollState != 0 && llNow - m_llLastScrollTime > 120)
    {
        m_llLastScrollTime = llNow;
        m_iEntryScroll = std::max(0, std::min<int>(m_iEntryScroll + (m_iScrollState > 0 ? 1 : -1), (int)m_Entries.size() - 1));
    }

    const float fScreenW = (float)Gfx()->GetViewportWidth();
    const float fScreenH = (float)Gfx()->GetViewportHeight();
    const float S = std::max(0.75f, std::min(1.5f, fScreenH / 1080.0f));
    auto        P = [S](float v) { return v * S; };

    SFont fontMsg = GetDebugFont(FONT_ROBOTO, P(19), "debugview-msg");
    SFont fontSrc = GetDebugFont(FONT_ROBOTO_MEDIUM, P(16.5f), "debugview-src");
    SFont fontTag = GetDebugFont(FONT_ROBOTO_BOLD, P(14), "debugview-tag");

    const float W = std::min(P(900), fScreenW - P(32));
    const float x0 = floorf((fScreenW - W) * 0.5f);
    const float pad = P(14);
    const float lineH = P(22);
    const float gap = P(8);
    const float tagH = P(17);
    const float badgeW = P(40);

    struct SRow
    {
        const SEntry*            pEntry;
        std::vector<std::string> lines;
        float                    tagW;
        float                    srcW;
    };
    std::vector<SRow> rows;

    // Newest entries, at most 7 (like the old debug view)
    const int iMaxEntries = 7;
    int       iLast = (int)m_Entries.size() - 1 - m_iEntryScroll;
    int       iFirst = std::max(0, iLast - iMaxEntries + 1);
    float     fTotalH = 0;
    for (int i = iFirst; i <= iLast; i++)
    {
        const SEntry& e = m_Entries[i];
        SRow          row;
        row.pEntry = &e;
        const char* szTag = e.type == EEntryType::WARNING ? "WARN" : e.type == EEntryType::ERROR_ ? "ERROR" : e.type == EEntryType::INFO ? "INFO" : "";
        row.tagW = *szTag ? TextWidth(fontTag, szTag) + P(16) : 0;
        row.srcW = e.strSource.empty() ? 0 : TextWidth(fontSrc, e.strSource) + P(7);
        float fTextX = row.tagW > 0 ? row.tagW + P(12) : 0;
        float fAvail = W - 2 * pad - fTextX - (e.uiDupCount > 1 ? badgeW + P(10) : 0);
        row.lines = WrapText(fontMsg, e.strMessage, fAvail - row.srcW, fAvail);
        if (row.lines.size() > 4)
        {
            row.lines.resize(4);
            row.lines.back() += " ...";
        }
        fTotalH += row.lines.size() * lineH + gap;
        rows.push_back(std::move(row));
    }

    const float H = floorf(pad - P(2) + fTotalH + pad - P(6));
    const float y0 = floorf(fScreenH - P(28) - H);

    // Panel: same as chat-system (border then fill)
    DrawRoundRect((int)x0 - 1, (int)y0 - 1, (int)W + 2, (int)H + 2, P(15), 255, 255, 255, 16);
    DrawRoundRect((int)x0, (int)y0, (int)W, (int)H, P(14), 14, 16, 22, 215);

    float y = y0 + pad - P(2);
    for (const SRow& row : rows)
    {
        const SEntry& e = *row.pEntry;
        float         tx = x0 + pad;
        unsigned char R = 0, G = 0, B = 0;
        const char*   szTag = "";
        switch (e.type)
        {
            case EEntryType::WARNING:
                R = 242, G = 169, B = 59, szTag = "WARN";
                break;
            case EEntryType::ERROR_:
                R = 240, G = 72, B = 72, szTag = "ERROR";
                break;
            case EEntryType::INFO:
                R = 80, G = 210, B = 120, szTag = "INFO";
                break;
            default:
                break;
        }
        if (row.tagW > 0)
        {
            DrawRoundRect((int)tx, (int)(y + P(2)), (int)row.tagW, (int)tagH, P(5), R, G, B, 255);
            float fTagTextW = TextWidth(fontTag, szTag);
            DrawDebugText(fontTag, tx + (row.tagW - fTagTextW) * 0.5f, y + P(2) + (tagH - fontTag.fHeight) * 0.5f, szTag, COLOR_ARGB(255, 18, 18, 18), false);
            tx += row.tagW + P(12);
        }

        unsigned long ulMsgColor = COLOR_ARGB(255, 240, 240, 240);
        if (e.type == EEntryType::INFO)
            ulMsgColor = COLOR_ARGB(255, 220, 245, 225);
        else if (e.type == EEntryType::NONE)
            ulMsgColor = COLOR_ARGB(255, e.color.R, e.color.G, e.color.B);

        float fMsgOffsetY = (lineH - fontMsg.fHeight) * 0.5f;
        float fSrcOffsetY = fMsgOffsetY + (fontMsg.fHeight - fontSrc.fHeight) * 0.75f;
        for (size_t i = 0; i < row.lines.size(); i++)
        {
            float xx = tx;
            if (i == 0 && row.srcW > 0)
            {
                DrawDebugText(fontSrc, xx, y + fSrcOffsetY, e.strSource, COLOR_ARGB(255, 200, 200, 205), true);
                xx += row.srcW;
            }
            DrawDebugText(fontMsg, xx, y + fMsgOffsetY, row.lines[i], ulMsgColor, true);
            y += lineH;
        }

        if (e.uiDupCount > 1)
        {
            float bx = x0 + W - pad - badgeW;
            float by = y - lineH * row.lines.size() + P(2);
            float bh = P(18);
            DrawRoundRect((int)bx, (int)by, (int)badgeW, (int)bh, bh * 0.5f, 0, 0, 0, 60);
            DrawRoundRing((int)bx, (int)by, (int)badgeW, (int)bh, bh * 0.5f, std::max(1, (int)(P(2) + 0.5f)), 242, 169, 59, 255);
            SString strDup("x%u", e.uiDupCount);
            float   fDupW = TextWidth(fontTag, strDup);
            DrawDebugText(fontTag, bx + (badgeW - fDupW) * 0.5f, by + (bh - fontTag.fHeight) * 0.5f, strDup, COLOR_ARGB(255, 242, 169, 59), false);
        }
        y += gap;
    }
}
#endif
