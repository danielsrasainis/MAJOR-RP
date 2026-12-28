/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpSettingsView.cpp
 *  PURPOSE:     Settings window of the living main menu
 *
 *  Design approved by Danex 2026-12-28 (PortlandRP_logi_demo.html). The sizes and colours below come from that demo.
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpSettingsView.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <d3d9.h>
#include <d3dx9.h>

namespace
{
    constexpr float SKEW = 0.105f;  // tan(6 degrees): the lettering of the logo leans this much
    constexpr float ROWS_LEFT = 500;
    constexpr float ROWS_TOP = 44;
    constexpr float ROW_HEIGHT = 63;
    constexpr float FIRST_HEADER_HEIGHT = 34;
    constexpr float HEADER_HEIGHT = 56;
    constexpr float ROWS_RIGHT_MARGIN = 56;
    constexpr float SLIDER_WIDTH = 360;
    constexpr float KEY_WIDTH = 190;

    constexpr unsigned long COLOR_PANEL = 0x120D0A;
    constexpr unsigned long COLOR_TEXT = 0xEFE6DA;
    constexpr unsigned long COLOR_WHITE = 0xFFFAF2;
    constexpr unsigned long COLOR_DIM = 0x8B7B6D;
    constexpr unsigned long COLOR_HEADER = 0xFF9A57;
    constexpr unsigned long COLOR_LINE = 0x2A2019;
    constexpr unsigned long COLOR_CONTROL = 0x33281F;
    constexpr unsigned long COLOR_BUTTON = 0x2B211A;
    constexpr unsigned long COLOR_BUTTON_HOVER = 0x4A392C;
    constexpr unsigned long COLOR_ORANGE = 0xFF6A13;
    constexpr unsigned long COLOR_ORANGE_HOVER = 0xFF8A3D;
    constexpr unsigned long COLOR_ON_ORANGE = 0x170B03;

    constexpr int PANEL_ALPHA = 0xF2;

    std::wstring ToWide(const std::string& str)
    {
        std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), wide.data(), static_cast<int>(wide.size()));
        return wide;
    }

    float Clamp01(float f)
    {
        return std::min(1.0f, std::max(0.0f, f));
    }

    // How much of a pixel lies inside a rounded box. x, y: distance from the middle of the box
    float Coverage(float x, float y, float fHalfWidth, float fHalfHeight, float fRadius)
    {
        const float qx = std::fabs(x) - fHalfWidth + fRadius;
        const float qy = std::fabs(y) - fHalfHeight + fRadius;
        const float ox = std::max(qx, 0.0f);
        const float oy = std::max(qy, 0.0f);
        const float fDistance = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - fRadius;
        return Clamp01(0.5f - fDistance);
    }
}  // namespace

CMajorRpSettingsView::CMajorRpSettingsView(IMajorRpSettingsModel& model, std::string strFontDir, std::string strImageDir)
    : m_model(model), m_strFontDir(std::move(strFontDir)), m_strImageDir(std::move(strImageDir))
{
}

CMajorRpSettingsView::~CMajorRpSettingsView()
{
    ReleaseSurface();
    for (IDirect3DTexture9* pTexture : {m_pTexture, m_pTitle, m_pKeyTitle})
        if (pTexture)
            pTexture->Release();
}

void CMajorRpSettingsView::SetVisibleArea(float fLeft, float fTop, float fRight, float fBottom)
{
    // Smaller on screens that show less of the scene (4:3 cuts off the sides, 21:9 the top and bottom)
    const int iWidth = static_cast<int>(std::min(1700.0f, fRight - fLeft - 60));
    const int iHeight = static_cast<int>(std::min(880.0f, fBottom - fTop - 130));
    if (iWidth != m_iWidth || iHeight != m_iHeight)
    {
        ReleaseSurface();
        if (m_pTexture)
            m_pTexture->Release();
        m_pTexture = nullptr;
        m_iWidth = iWidth;
        m_iHeight = iHeight;
    }
    m_fX = std::floor((fLeft + fRight - iWidth) / 2);
    m_fY = std::floor((fTop + fBottom - iHeight) / 2 + 30);  // the title sticks out at the top
    m_bDirty = true;
}

void CMajorRpSettingsView::Open()
{
    m_bOpen = true;
    m_pages = m_model.MajorRpGetPages();
    m_strKeyFor.clear();
    SelectPage(m_iPage);
}

void CMajorRpSettingsView::Close()
{
    m_bOpen = false;
    m_strKeyFor.clear();
    m_hover = m_drag = SHit();
    m_iTextRow = -1;
}

void CMajorRpSettingsView::ShowKeyQuestion(const std::string& strFor, bool bAxis)
{
    m_strKeyFor = strFor;
    m_bKeyIsAxis = bAxis;
    m_hover = m_drag = SHit();
    m_bDirty = true;
}

void CMajorRpSettingsView::SelectPage(int iPage)
{
    if (m_pages.empty())
        return;
    const int iPages = static_cast<int>(m_pages.size());
    m_iPage = (iPage % iPages + iPages) % iPages;
    m_fScroll = 0;
    m_iTextRow = -1;
    m_drag = SHit();
    m_rows.clear();
    Refresh();
    m_bDirty = true;
}

void CMajorRpSettingsView::Refresh()
{
    m_refreshTime = std::chrono::steady_clock::now();
    std::vector<SMajorRpSettingsRow> rows = m_model.MajorRpGetRows(m_iPage);
    if (rows == m_rows)
        return;
    m_rows = std::move(rows);
    m_fScroll = std::min(m_fScroll, GetMaxScroll());
    m_hover = HitTest(m_fMouseX, m_fMouseY);
    m_bDirty = true;
}

//
// Layout. Everything is relative to the top left corner of the window
//
float CMajorRpSettingsView::GetRowTop(size_t uiRow) const
{
    float y = ROWS_TOP - m_fScroll;
    for (size_t i = 0; i < uiRow && i < m_rows.size(); i++)
        y += m_rows[i].type != SMajorRpSettingsRow::HEADER ? ROW_HEIGHT : i ? HEADER_HEIGHT : FIRST_HEADER_HEIGHT;
    return y;
}

float CMajorRpSettingsView::GetContentHeight() const
{
    return GetRowTop(m_rows.size()) + m_fScroll - ROWS_TOP;
}

float CMajorRpSettingsView::GetMaxScroll() const
{
    return std::max(0.0f, GetContentHeight() - (GetListBottom() - ROWS_TOP));
}

CMajorRpSettingsView::SRect CMajorRpSettingsView::GetTabRect(int iTab) const
{
    return {44, 92.0f + iTab * 70, 330, 70};
}

CMajorRpSettingsView::SRect CMajorRpSettingsView::GetFooterRect(EPart part) const
{
    const float y = m_iHeight - 100.0f;
    if (part == PART_DEFAULTS)
        return {44, y, 245, 68};
    if (part == PART_CANCEL)
        return {m_iWidth - 44.0f - 120 - 16 - 151, y, 151, 68};
    return {m_iWidth - 44.0f - 120, y, 120, 68};
}

CMajorRpSettingsView::SRect CMajorRpSettingsView::GetScrollThumb() const
{
    const float fView = GetListBottom() - ROWS_TOP;
    const float fHeight = std::max(48.0f, fView * fView / std::max(fView, GetContentHeight()));
    const float fMax = GetMaxScroll();
    return {m_iWidth - 34.0f, ROWS_TOP + (fMax > 0 ? (fView - fHeight) * m_fScroll / fMax : 0), 8, fHeight};
}

CMajorRpSettingsView::SRowRects CMajorRpSettingsView::GetRowRects(size_t uiRow) const
{
    const SMajorRpSettingsRow& row = m_rows[uiRow];
    const float                fRight = m_iWidth - ROWS_RIGHT_MARGIN;
    const float                y = GetRowTop(uiRow);
    switch (row.type)
    {
        case SMajorRpSettingsRow::TOGGLE:
            return {{fRight - 74, y + 13, 74, 36}, {}, {}};
        case SMajorRpSettingsRow::SLIDER:
            return {{fRight - 96 - SLIDER_WIDTH, y + 26, SLIDER_WIDTH, 10}, {}, {}};
        case SMajorRpSettingsRow::CHOICE:
            return {{fRight - 316, y + 9, 272, 44}, {fRight - 44, y + 9, 44, 44}, {fRight - 360, y + 9, 44, 44}};
        case SMajorRpSettingsRow::TEXT:
            return {{fRight - 140 - 330, y + 9, 320, 44}, {fRight - 140, y + 9, 140, 44}, {}};
        case SMajorRpSettingsRow::KEYS:
            if (row.bSecondKey)
                return {{fRight - KEY_WIDTH * 2 - 12, y + 9, KEY_WIDTH, 44}, {fRight - KEY_WIDTH, y + 9, KEY_WIDTH, 44}, {}};
            return {{fRight - KEY_WIDTH, y + 9, KEY_WIDTH, 44}, {}, {}};
        default:
            return {};
    }
}

CMajorRpSettingsView::SHit CMajorRpSettingsView::HitTest(float fX, float fY) const
{
    fX -= m_fX;
    fY -= m_fY;
    if (IsKeyQuestionVisible())
        return {};
    for (int i = 0; i < static_cast<int>(m_pages.size()); i++)
        if (GetTabRect(i).Contains(fX, fY))
            return {PART_TAB, i};
    for (EPart part : {PART_DEFAULTS, PART_CANCEL, PART_SAVE})
        if (GetFooterRect(part).Contains(fX, fY))
            return {part, 0};

    if (fY < ROWS_TOP || fY >= GetListBottom())
        return {};
    if (GetMaxScroll() > 0 && fX >= m_iWidth - 44 && fX < m_iWidth - 16)
        return {PART_SCROLLBAR, 0};

    for (size_t i = 0; i < m_rows.size(); i++)
    {
        const float y = GetRowTop(i);
        if (m_rows[i].type == SMajorRpSettingsRow::HEADER || !m_rows[i].bEnabled || fY < y || fY >= y + ROW_HEIGHT || fX < ROWS_LEFT ||
            fX >= m_iWidth - ROWS_RIGHT_MARGIN)
            continue;
        const int       iRow = static_cast<int>(i);
        const SRowRects rects = GetRowRects(i);
        switch (m_rows[i].type)
        {
            case SMajorRpSettingsRow::TOGGLE:
                return {PART_TOGGLE, iRow};  // the whole line, it is easier to hit
            case SMajorRpSettingsRow::SLIDER:
                if (SRect{rects.control.x - 14, y, rects.control.w + 28, ROW_HEIGHT}.Contains(fX, fY))
                    return {PART_SLIDER, iRow};
                break;
            case SMajorRpSettingsRow::CHOICE:
                if (rects.previous.Contains(fX, fY))
                    return {PART_PREVIOUS, iRow};
                if (rects.control.Contains(fX, fY) || rects.second.Contains(fX, fY))
                    return {PART_NEXT, iRow};
                break;
            case SMajorRpSettingsRow::TEXT:
                if (rects.control.Contains(fX, fY))
                    return {PART_TEXT, iRow};
                if (rects.second.Contains(fX, fY))
                    return {PART_NEW_TEXT, iRow};
                break;
            case SMajorRpSettingsRow::KEYS:
                if (rects.control.Contains(fX, fY))
                    return {PART_KEY, iRow};
                if (rects.second.Contains(fX, fY))
                    return {PART_KEY2, iRow};
                break;
            default:
                break;
        }
    }
    return {};
}

//
// Input
//
void CMajorRpSettingsView::MouseMove(float fX, float fY)
{
    if (fX == m_fMouseX && fY == m_fMouseY)
        return;
    m_fMouseX = fX;
    m_fMouseY = fY;

    if (m_drag.part == PART_SLIDER)
        DragSlider(fX);
    else if (m_drag.part == PART_SCROLLBAR)
    {
        const float fRange = GetListBottom() - ROWS_TOP - GetScrollThumb().h;
        if (fRange > 0)
            ScrollTo((fY - m_fY - m_fDragOffset - ROWS_TOP) / fRange * GetMaxScroll());
    }
    if (m_drag.part != PART_NONE)
        return;

    const SHit hit = HitTest(fX, fY);
    if (hit == m_hover)
        return;
    m_hover = hit;
    m_bDirty = true;
    if (hit.part == PART_TAB || hit.part == PART_DEFAULTS || hit.part == PART_CANCEL || hit.part == PART_SAVE)
        m_model.MajorRpSound(false);
}

void CMajorRpSettingsView::MouseDown(float fX, float fY)
{
    m_fMouseX = fX;
    m_fMouseY = fY;
    const SHit hit = HitTest(fX, fY);
    m_iTextRow = hit.part == PART_TEXT ? hit.iIndex : -1;
    m_bDirty = true;
    if (hit.part == PART_NONE)
        return;
    if (hit.part != PART_SCROLLBAR)
        m_model.MajorRpSound(true);

    const int iId = hit.iIndex < static_cast<int>(m_rows.size()) ? m_rows[hit.iIndex].iId : 0;
    switch (hit.part)
    {
        case PART_TAB:
            SelectPage(hit.iIndex);
            return;
        case PART_DEFAULTS:
            m_model.MajorRpLoadDefaults(m_iPage);
            break;
        case PART_CANCEL:
            m_model.MajorRpCancel();
            return;
        case PART_SAVE:
            m_model.MajorRpSave();
            return;
        case PART_TOGGLE:
            m_model.MajorRpSetToggle(iId, !m_rows[hit.iIndex].bOn);
            break;
        case PART_SLIDER:
            m_drag = hit;
            DragSlider(fX);
            return;
        case PART_PREVIOUS:
            m_model.MajorRpStepChoice(iId, -1);
            break;
        case PART_NEXT:
            m_model.MajorRpStepChoice(iId, 1);
            break;
        case PART_TEXT:
            m_caretTime = std::chrono::steady_clock::now();
            break;
        case PART_NEW_TEXT:
            m_model.MajorRpNewText(iId);
            break;
        case PART_KEY:
            m_model.MajorRpBindKey(iId, 0);
            break;
        case PART_KEY2:
            m_model.MajorRpBindKey(iId, 1);
            break;
        case PART_SCROLLBAR:
        {
            const SRect thumb = GetScrollThumb();
            const float y = fY - m_fY;
            // Beside the thumb: take it by the middle
            m_fDragOffset = y >= thumb.y && y < thumb.y + thumb.h ? y - thumb.y : thumb.h / 2;
            m_drag = hit;
            return;
        }
        default:
            break;
    }
    Refresh();
}

void CMajorRpSettingsView::MouseUp()
{
    if (m_drag.part == PART_NONE)
        return;
    m_drag = SHit();
    m_hover = HitTest(m_fMouseX, m_fMouseY);
    m_bDirty = true;
}

void CMajorRpSettingsView::MouseWheel(int iDirection)
{
    if (!IsKeyQuestionVisible() && m_drag.part == PART_NONE)
        ScrollTo(m_fScroll - iDirection * ROW_HEIGHT * 2);
}

void CMajorRpSettingsView::ScrollTo(float fScroll)
{
    fScroll = std::floor(std::min(GetMaxScroll(), std::max(0.0f, fScroll)));
    if (fScroll == m_fScroll)
        return;
    m_fScroll = fScroll;
    m_hover = HitTest(m_fMouseX, m_fMouseY);
    m_bDirty = true;
}

void CMajorRpSettingsView::DragSlider(float fX)
{
    if (m_drag.iIndex >= static_cast<int>(m_rows.size()))
        return;
    const SMajorRpSettingsRow& row = m_rows[m_drag.iIndex];
    float                      fValue = Clamp01((fX - m_fX - GetRowRects(m_drag.iIndex).control.x) / SLIDER_WIDTH);
    if (row.iSteps > 0)
        fValue = std::floor(fValue * row.iSteps + 0.5f) / row.iSteps;
    else
        fValue = std::floor(fValue * 100 + 0.5f) / 100;  // whole percents, so the number and the value agree
    if (std::fabs(fValue - row.fValue) < 0.001f)
        return;
    m_model.MajorRpSetSlider(row.iId, fValue);
    Refresh();
}

void CMajorRpSettingsView::Character(wchar_t c)
{
    if (m_iTextRow < 0 || m_iTextRow >= static_cast<int>(m_rows.size()))
        return;
    const SMajorRpSettingsRow& row = m_rows[m_iTextRow];
    std::string                strText = row.strValue;
    if (c == L'\r')
    {
        m_iTextRow = -1;
        m_bDirty = true;
        return;
    }
    if (c == L'\b')
    {
        if (strText.empty())
            return;
        strText.pop_back();
    }
    else if (c > 32 && c < 127)  // the only characters a nick can have
        strText += static_cast<char>(c);
    else
        return;
    m_model.MajorRpSetText(row.iId, strText);
    m_caretTime = std::chrono::steady_clock::now();
    Refresh();
    m_bDirty = true;
}

//
// Painting
//
bool CMajorRpSettingsView::CreateSurface()
{
    if (m_pPixels)
        return true;

    for (const char* szFile : {"PRP-Roboto-Regular.ttf", "PRP-Roboto-Medium.ttf", "Anton.ttf"})
        AddFontResourceExW(ToWide(m_strFontDir + szFile).c_str(), FR_PRIVATE, nullptr);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = m_iWidth;
    info.bmiHeader.biHeight = -m_iHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* pBits = nullptr;
    m_hDC = CreateCompatibleDC(nullptr);
    m_hBitmap = m_hDC ? CreateDIBSection(m_hDC, &info, DIB_RGB_COLORS, &pBits, nullptr, 0) : nullptr;
    if (m_hBitmap && pBits)
    {
        m_hOldBitmap = SelectObject(m_hDC, m_hBitmap);
        m_pPixels = static_cast<unsigned long*>(pBits);
        SetBkMode(m_hDC, TRANSPARENT);
        SetGraphicsMode(m_hDC, GM_ADVANCED);  // for the leaning letters

        const auto makeFont = [](int iSize, int iWeight, const wchar_t* szFace)
        {
            return CreateFontW(-iSize, 0, 0, 0, iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, szFace);
        };
        m_hTabFont = makeFont(38, FW_NORMAL, L"Anton");
        m_hButtonFont = makeFont(32, FW_NORMAL, L"Anton");
        m_hFont = makeFont(26, FW_NORMAL, L"PRP Roboto");
        m_hStrongFont = makeFont(26, FW_MEDIUM, L"PRP Roboto Medium");
        m_hHeaderFont = makeFont(22, FW_MEDIUM, L"PRP Roboto Medium");
    }
    else
        ReleaseSurface();
    m_bDirty = true;
    return m_pPixels != nullptr;
}

void CMajorRpSettingsView::ReleaseSurface()
{
    if (!m_hDC)
        return;
    if (m_hOldBitmap)
        SelectObject(m_hDC, m_hOldBitmap);
    if (m_hBitmap)
        DeleteObject(m_hBitmap);
    DeleteDC(m_hDC);
    for (HFONT* pFont : {&m_hTabFont, &m_hButtonFont, &m_hFont, &m_hStrongFont, &m_hHeaderFont})
    {
        if (*pFont)
            DeleteObject(*pFont);
        *pFont = nullptr;
    }
    m_hDC = nullptr;
    m_hBitmap = nullptr;
    m_hOldBitmap = nullptr;
    m_pPixels = nullptr;
    for (const char* szFile : {"PRP-Roboto-Regular.ttf", "PRP-Roboto-Medium.ttf", "Anton.ttf"})
        RemoveFontResourceExW(ToWide(m_strFontDir + szFile).c_str(), FR_PRIVATE, nullptr);
}

void CMajorRpSettingsView::Shape(const SRect& rect, float fRadius, float fSkew, unsigned long rgb, float fAlpha)
{
    GdiFlush();  // Windows may still be busy with the text before this
    const float fMiddleX = rect.x + rect.w / 2;
    const float fMiddleY = rect.y + rect.h / 2;
    const float fLean = std::fabs(fSkew) * rect.h / 2;
    const int   iLeft = std::max(static_cast<int>(m_clip.x), static_cast<int>(std::floor(rect.x - fLean)) - 1);
    const int   iRight = std::min(static_cast<int>(m_clip.x + m_clip.w), static_cast<int>(std::ceil(rect.x + rect.w + fLean)) + 1);
    const int   iTop = std::max(static_cast<int>(m_clip.y), static_cast<int>(std::floor(rect.y)) - 1);
    const int   iBottom = std::min(static_cast<int>(m_clip.y + m_clip.h), static_cast<int>(std::ceil(rect.y + rect.h)) + 1);
    for (int y = iTop; y < iBottom; y++)
    {
        unsigned long* pRow = m_pPixels + static_cast<size_t>(y) * m_iWidth;
        const float    dy = y + 0.5f - fMiddleY;
        for (int x = iLeft; x < iRight; x++)
        {
            const float f = Coverage(x + 0.5f - fMiddleX + dy * fSkew, dy, rect.w / 2, rect.h / 2, fRadius) * fAlpha;
            if (f <= 0)
                continue;
            unsigned long result = 0;
            for (int iShift = 0; iShift < 24; iShift += 8)
            {
                const float fOld = static_cast<float>((pRow[x] >> iShift) & 0xFF);
                const float fNew = static_cast<float>((rgb >> iShift) & 0xFF);
                result |= static_cast<unsigned long>(fOld + (fNew - fOld) * f + 0.5f) << iShift;
            }
            pRow[x] = result;
        }
    }
}

// iAlign: DT_LEFT, DT_CENTER or DT_RIGHT, or DT_WORDBREAK for more than one line. Returns the width of a single line.
int CMajorRpSettingsView::Text(const std::string& str, HFONT hFont, unsigned long rgb, const SRect& rect, int iAlign, float fSkew)
{
    const std::wstring strText = ToWide(str);
    SelectObject(m_hDC, hFont);
    SetTextColor(m_hDC, RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));

    const float fMiddleY = rect.y + rect.h / 2;
    XFORM       transform{1, 0, -fSkew, 1, fSkew * fMiddleY, 0};
    SetWorldTransform(m_hDC, &transform);

    RECT       area{static_cast<LONG>(rect.x), static_cast<LONG>(rect.y), static_cast<LONG>(rect.x + rect.w), static_cast<LONG>(rect.y + rect.h)};
    const UINT uiFormat = DT_NOPREFIX | (iAlign == DT_WORDBREAK ? DT_WORDBREAK : iAlign | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    DrawTextW(m_hDC, strText.c_str(), static_cast<int>(strText.size()), &area, uiFormat);

    SIZE size{};
    GetTextExtentPoint32W(m_hDC, strText.c_str(), static_cast<int>(strText.size()), &size);
    transform = XFORM{1, 0, 0, 1, 0, 0};
    SetWorldTransform(m_hDC, &transform);
    return size.cx;
}

void CMajorRpSettingsView::PaintRow(size_t uiRow)
{
    const SMajorRpSettingsRow& row = m_rows[uiRow];
    const float                y = GetRowTop(uiRow);
    const float                fRight = m_iWidth - ROWS_RIGHT_MARGIN;
    if (row.type == SMajorRpSettingsRow::HEADER)
    {
        const float fHeight = uiRow ? HEADER_HEIGHT : FIRST_HEADER_HEIGHT;
        if (y + fHeight > ROWS_TOP && y < GetListBottom())
            Text(row.strLabel, m_hHeaderFont, COLOR_HEADER, {ROWS_LEFT, y + fHeight - 32, fRight - ROWS_LEFT, 28}, DT_LEFT);
        return;
    }
    if (y + ROW_HEIGHT <= ROWS_TOP || y >= GetListBottom())
        return;

    const int           iRow = static_cast<int>(uiRow);
    const auto          isHot = [&](EPart part) { return m_drag.part == PART_NONE ? m_hover == SHit{part, iRow} : m_drag == SHit{part, iRow}; };
    const auto          rects = GetRowRects(uiRow);
    const SRect&        control = rects.control;
    const float         fAlpha = row.bEnabled ? 1 : 0.4f;
    const unsigned long textColor = row.bEnabled ? COLOR_TEXT : 0x6A5F55;

    if (row.type == SMajorRpSettingsRow::TOGGLE && isHot(PART_TOGGLE))
        Shape({ROWS_LEFT - 14, y + 1, fRight - ROWS_LEFT + 28, ROW_HEIGHT - 3}, 4, 0, COLOR_CONTROL, 0.45f);
    Shape({ROWS_LEFT, y + ROW_HEIGHT - 1, fRight - ROWS_LEFT, 1}, 0, 0, COLOR_LINE);

    const float fControlLeft = row.type == SMajorRpSettingsRow::CHOICE ? rects.previous.x : control.x;
    Text(row.strLabel, m_hFont, textColor, {ROWS_LEFT, y, fControlLeft - ROWS_LEFT - 24, ROW_HEIGHT - 1}, DT_LEFT);

    switch (row.type)
    {
        case SMajorRpSettingsRow::TOGGLE:
            Shape(control, 4, SKEW, row.bOn ? (isHot(PART_TOGGLE) ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : COLOR_CONTROL, fAlpha);
            Shape({control.x + (row.bOn ? 41 : 5), control.y + 5, 28, 26}, 2, SKEW, row.bOn ? COLOR_ON_ORANGE : COLOR_DIM, fAlpha);
            break;

        case SMajorRpSettingsRow::SLIDER:
        {
            const float fPosition = Clamp01(row.fValue) * control.w;
            Shape(control, 5, 0, COLOR_CONTROL, fAlpha);
            if (fPosition > 1)
                Shape({control.x, control.y, std::max(10.0f, fPosition), control.h}, 5, 0, isHot(PART_SLIDER) ? COLOR_ORANGE_HOVER : COLOR_ORANGE, fAlpha);
            Shape({control.x + fPosition - 9, control.y - 13, 18, 36}, 3, SKEW, COLOR_WHITE, fAlpha);
            Text(row.strValue, m_hStrongFont, textColor, {fRight - 80, y, 80, ROW_HEIGHT - 1}, DT_RIGHT);
            break;
        }

        case SMajorRpSettingsRow::CHOICE:
            for (const bool bNext : {false, true})
            {
                const SRect& button = bNext ? rects.second : rects.previous;
                const bool   bHot = isHot(bNext ? PART_NEXT : PART_PREVIOUS);
                Shape(button, 4, 0, bHot ? COLOR_ORANGE : COLOR_CONTROL, fAlpha);
                Text(bNext ? "\xE2\x80\xBA" : "\xE2\x80\xB9", m_hStrongFont, bHot ? COLOR_ON_ORANGE : textColor, {button.x, button.y - 3, button.w, button.h},
                     DT_CENTER);
            }
            Text(row.strValue, m_hStrongFont, textColor, control, DT_CENTER);
            break;

        case SMajorRpSettingsRow::TEXT:
        {
            const bool bActive = m_iTextRow == iRow;
            Shape(control, 4, 0, bActive || isHot(PART_TEXT) ? COLOR_CONTROL : COLOR_BUTTON);
            Shape({control.x, control.y + control.h - 3, control.w, 3}, 0, 0, bActive ? COLOR_ORANGE : COLOR_BUTTON_HOVER);
            const int iWidth = Text(row.strValue, m_hStrongFont, COLOR_WHITE, {control.x + 14, control.y, control.w - 28, control.h - 2}, DT_LEFT);
            if (bActive && m_bCaret)
                Shape({std::min(control.x + control.w - 12, control.x + 15 + iWidth), control.y + 9, 2, 24}, 0, 0, COLOR_WHITE);
            Shape(rects.second, 4, 0, isHot(PART_NEW_TEXT) ? COLOR_BUTTON_HOVER : COLOR_BUTTON);
            Text("Random", m_hStrongFont, COLOR_TEXT, rects.second, DT_CENTER);
            break;
        }

        case SMajorRpSettingsRow::KEYS:
            for (const bool bSecond : {false, true})
            {
                if (bSecond && !row.bSecondKey)
                    break;
                const SRect&       key = bSecond ? rects.second : control;
                const std::string& strKey = bSecond ? row.strValue2 : row.strValue;
                const bool         bHot = isHot(bSecond ? PART_KEY2 : PART_KEY);
                Shape(key, 4, 0, bHot ? COLOR_ORANGE : strKey.empty() ? COLOR_BUTTON : COLOR_CONTROL, bHot || !strKey.empty() ? 1 : 0.6f);
                Text(strKey.empty() ? "-" : strKey, m_hStrongFont,
                     bHot             ? COLOR_ON_ORANGE
                     : strKey.empty() ? COLOR_DIM
                                      : COLOR_TEXT,
                     {key.x + 6, key.y, key.w - 12, key.h}, DT_CENTER);
            }
            break;

        default:
            break;
    }
}

void CMajorRpSettingsView::PaintKeyQuestion()
{
    // The window behind steps back
    GdiFlush();
    for (int i = 0; i < m_iWidth * m_iHeight; i++)
        m_pPixels[i] = (m_pPixels[i] >> 2) & 0x3F3F3F;

    const SRect box{m_iWidth / 2.0f - 400, m_iHeight / 2.0f - 80, 800, 200};
    Shape(box, 6, 0, 0x1F1712);
    Text(m_strKeyFor, m_hStrongFont, COLOR_WHITE, {box.x + 46, box.y + 72, box.w - 92, 36}, DT_LEFT);
    Text(m_bKeyIsAxis ? "Move a stick or trigger on the gamepad. Escape leaves it empty." : "Press a key or a mouse button. Escape leaves it empty.", m_hFont,
         COLOR_TEXT, {box.x + 46, box.y + 116, box.w - 92, 36}, DT_LEFT);
}

void CMajorRpSettingsView::Paint()
{
    m_clip = {0, 0, static_cast<float>(m_iWidth), static_cast<float>(m_iHeight)};
    GdiFlush();
    std::fill(m_pPixels, m_pPixels + static_cast<size_t>(m_iWidth) * m_iHeight, COLOR_PANEL);

    for (int i = 0; i < static_cast<int>(m_pages.size()); i++)
    {
        const SRect rect = GetTabRect(i);
        const bool  bSelected = i == m_iPage;
        const bool  bHot = m_hover == SHit{PART_TAB, i};
        if (bSelected)
            Shape(rect, 4, SKEW, COLOR_ORANGE);
        Text(m_pages[i], m_hTabFont,
             bSelected ? COLOR_ON_ORANGE
             : bHot    ? COLOR_TEXT
                       : COLOR_DIM,
             {rect.x + 18, rect.y - 5, rect.w - 18, rect.h}, DT_LEFT, SKEW);
    }

    const std::pair<EPart, const char*> footer[] = {{PART_DEFAULTS, "LOAD DEFAULTS"}, {PART_CANCEL, "CANCEL"}, {PART_SAVE, "SAVE"}};
    for (const auto& [part, szText] : footer)
    {
        const SRect rect = GetFooterRect(part);
        const bool  bHot = m_hover.part == part;
        const bool  bSave = part == PART_SAVE;
        Shape(rect, 4, SKEW, bSave ? (bHot ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : (bHot ? COLOR_BUTTON_HOVER : COLOR_BUTTON));
        Text(szText, m_hButtonFont, bSave ? COLOR_ON_ORANGE : COLOR_TEXT, {rect.x, rect.y - 4, rect.w, rect.h}, DT_CENTER, SKEW);
    }

    // The rows are cut off at the top and bottom of the list
    m_clip = {0, ROWS_TOP, static_cast<float>(m_iWidth), GetListBottom() - ROWS_TOP};
    SaveDC(m_hDC);
    IntersectClipRect(m_hDC, 0, static_cast<int>(ROWS_TOP), m_iWidth, static_cast<int>(GetListBottom()));
    for (size_t i = 0; i < m_rows.size(); i++)
        PaintRow(i);
    RestoreDC(m_hDC, -1);
    m_clip = {0, 0, static_cast<float>(m_iWidth), static_cast<float>(m_iHeight)};

    if (GetMaxScroll() > 0)
    {
        const bool bHot = m_hover.part == PART_SCROLLBAR || m_drag.part == PART_SCROLLBAR;
        Shape({m_iWidth - 34.0f, ROWS_TOP, 8, GetListBottom() - ROWS_TOP}, 4, 0, COLOR_BUTTON, 0.7f);
        Shape(GetScrollThumb(), 4, 0, bHot ? COLOR_ORANGE : 0x5A4636);
    }
    if (IsKeyQuestionVisible())
        PaintKeyQuestion();
    GdiFlush();
}

void CMajorRpSettingsView::LoadTitle(IDirect3DDevice9* pDevice, const char* szFile, IDirect3DTexture9*& pTexture)
{
    if (!pTexture && FAILED(D3DXCreateTextureFromFileExW(pDevice, ToWide(m_strImageDir + szFile).c_str(), D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2, 1, 0,
                                                         D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_FILTER_NONE, D3DX_FILTER_NONE, 0, nullptr, nullptr, &pTexture)))
        pTexture = nullptr;
}

void CMajorRpSettingsView::Update(IDirect3DDevice9* pDevice)
{
    if (!m_bOpen)
        return;

    const auto now = std::chrono::steady_clock::now();
    // Gamepads come and go, and an option can change another one
    if (m_drag.part == PART_NONE && now - m_refreshTime > std::chrono::milliseconds(500))
        Refresh();
    const bool bCaret = m_iTextRow >= 0 && std::chrono::duration_cast<std::chrono::milliseconds>(now - m_caretTime).count() % 1000 < 500;
    if (bCaret != m_bCaret)
    {
        m_bCaret = bCaret;
        m_bDirty = true;
    }

    LoadTitle(pDevice, "title_settings.png", m_pTitle);
    LoadTitle(pDevice, "title_press_key.png", m_pKeyTitle);
    if (!m_pTexture)
    {
        if (FAILED(pDevice->CreateTexture(m_iWidth, m_iHeight, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_pTexture, nullptr)))
        {
            m_pTexture = nullptr;
            return;
        }
        m_bDirty = true;
    }
    if (!m_bDirty || !CreateSurface())
        return;

    Paint();
    D3DLOCKED_RECT locked{};
    if (FAILED(m_pTexture->LockRect(0, &locked, nullptr, 0)))
        return;
    constexpr int CORNER = 6;
    for (int y = 0; y < m_iHeight; y++)
    {
        const unsigned long* pSource = m_pPixels + static_cast<size_t>(y) * m_iWidth;
        DWORD*               pTarget = reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch);
        const bool           bCornerRow = y < CORNER || y >= m_iHeight - CORNER;
        for (int x = 0; x < m_iWidth; x++)
        {
            // GDI leaves the alpha channel empty
            DWORD dwAlpha = PANEL_ALPHA;
            if (bCornerRow && (x < CORNER || x >= m_iWidth - CORNER))
                dwAlpha = static_cast<DWORD>(PANEL_ALPHA *
                                             Coverage(x + 0.5f - m_iWidth / 2.0f, y + 0.5f - m_iHeight / 2.0f, m_iWidth / 2.0f, m_iHeight / 2.0f, CORNER));
            pTarget[x] = (dwAlpha << 24) | (pSource[x] & 0xFFFFFF);
        }
    }
    m_pTexture->UnlockRect(0);
    m_bDirty = false;
}

std::vector<CMajorRpSettingsView::SQuad> CMajorRpSettingsView::GetQuads() const
{
    std::vector<SQuad> quads;
    if (!m_bOpen || !m_pTexture)
        return quads;
    quads.push_back({m_pTexture, m_fX, m_fY, static_cast<float>(m_iWidth), static_cast<float>(m_iHeight), false});
    if (IsKeyQuestionVisible())
    {
        if (m_pKeyTitle)
            quads.push_back({m_pKeyTitle, m_fX + m_iWidth / 2 - 400 + 30, m_fY + m_iHeight / 2 - 80 - 62, 430, 110, true});
    }
    else if (m_pTitle)
        quads.push_back({m_pTitle, m_fX + 37, m_fY - 78, 429, 145, true});
    return quads;
}
