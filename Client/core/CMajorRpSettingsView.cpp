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

using namespace MajorRpLook;

namespace
{
    constexpr float ROWS_LEFT = 500;
    constexpr float ROWS_TOP = 44;
    constexpr float ROW_HEIGHT = 63;
    constexpr float FIRST_HEADER_HEIGHT = 34;
    constexpr float HEADER_HEIGHT = 56;
    constexpr float ROWS_RIGHT_MARGIN = 56;
    constexpr float SLIDER_WIDTH = 360;
    constexpr float KEY_WIDTH = 190;

    float Clamp01(float f)
    {
        return std::min(1.0f, std::max(0.0f, f));
    }
}  // namespace

CMajorRpSettingsView::CMajorRpSettingsView(IMajorRpSettingsModel& model, std::string strFontDir, std::string strImageDir)
    : m_model(model), m_strFontDir(std::move(strFontDir)), m_strImageDir(std::move(strImageDir))
{
}

CMajorRpSettingsView::~CMajorRpSettingsView()
{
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
        m_canvas.Release();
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
void CMajorRpSettingsView::PaintRow(size_t uiRow)
{
    const SMajorRpSettingsRow& row = m_rows[uiRow];
    const float                y = GetRowTop(uiRow);
    const float                fRight = m_iWidth - ROWS_RIGHT_MARGIN;
    if (row.type == SMajorRpSettingsRow::HEADER)
    {
        const float fHeight = uiRow ? HEADER_HEIGHT : FIRST_HEADER_HEIGHT;
        if (y + fHeight > ROWS_TOP && y < GetListBottom())
            m_canvas.Text(row.strLabel, CMajorRpCanvas::FONT_HEADER, COLOR_HEADER, {ROWS_LEFT, y + fHeight - 32, fRight - ROWS_LEFT, 28},
                          CMajorRpCanvas::ALIGN_LEFT);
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
        m_canvas.Shape({ROWS_LEFT - 14, y + 1, fRight - ROWS_LEFT + 28, ROW_HEIGHT - 3}, 4, 0, COLOR_CONTROL, 0.45f);
    m_canvas.Shape({ROWS_LEFT, y + ROW_HEIGHT - 1, fRight - ROWS_LEFT, 1}, 0, 0, COLOR_LINE);

    const float fControlLeft = row.type == SMajorRpSettingsRow::CHOICE ? rects.previous.x : control.x;
    m_canvas.Text(row.strLabel, CMajorRpCanvas::FONT_NORMAL, textColor, {ROWS_LEFT, y, fControlLeft - ROWS_LEFT - 24, ROW_HEIGHT - 1},
                  CMajorRpCanvas::ALIGN_LEFT);

    switch (row.type)
    {
        case SMajorRpSettingsRow::TOGGLE:
            m_canvas.Shape(control, 4, SKEW, row.bOn ? (isHot(PART_TOGGLE) ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : COLOR_CONTROL, fAlpha);
            m_canvas.Shape({control.x + (row.bOn ? 41 : 5), control.y + 5, 28, 26}, 2, SKEW, row.bOn ? COLOR_ON_ORANGE : COLOR_DIM, fAlpha);
            break;

        case SMajorRpSettingsRow::SLIDER:
        {
            const float fPosition = Clamp01(row.fValue) * control.w;
            m_canvas.Shape(control, 5, 0, COLOR_CONTROL, fAlpha);
            if (fPosition > 1)
                m_canvas.Shape({control.x, control.y, std::max(10.0f, fPosition), control.h}, 5, 0, isHot(PART_SLIDER) ? COLOR_ORANGE_HOVER : COLOR_ORANGE,
                               fAlpha);
            m_canvas.Shape({control.x + fPosition - 9, control.y - 13, 18, 36}, 3, SKEW, COLOR_WHITE, fAlpha);
            m_canvas.Text(row.strValue, CMajorRpCanvas::FONT_STRONG, textColor, {fRight - 80, y, 80, ROW_HEIGHT - 1}, CMajorRpCanvas::ALIGN_RIGHT);
            break;
        }

        case SMajorRpSettingsRow::CHOICE:
            for (const bool bNext : {false, true})
            {
                const SRect& button = bNext ? rects.second : rects.previous;
                const bool   bHot = isHot(bNext ? PART_NEXT : PART_PREVIOUS);
                m_canvas.Shape(button, 4, 0, bHot ? COLOR_ORANGE : COLOR_CONTROL, fAlpha);
                m_canvas.Text(bNext ? "\xE2\x80\xBA" : "\xE2\x80\xB9", CMajorRpCanvas::FONT_STRONG, bHot ? COLOR_ON_ORANGE : textColor,
                              {button.x, button.y - 3, button.w, button.h}, CMajorRpCanvas::ALIGN_CENTER);
            }
            m_canvas.Text(row.strValue, CMajorRpCanvas::FONT_STRONG, textColor, control, CMajorRpCanvas::ALIGN_CENTER);
            break;

        case SMajorRpSettingsRow::TEXT:
        {
            const bool bActive = m_iTextRow == iRow;
            m_canvas.Shape(control, 4, 0, bActive || isHot(PART_TEXT) ? COLOR_CONTROL : COLOR_BUTTON);
            m_canvas.Shape({control.x, control.y + control.h - 3, control.w, 3}, 0, 0, bActive ? COLOR_ORANGE : COLOR_BUTTON_HOVER);
            const float fWidth = m_canvas.Text(row.strValue, CMajorRpCanvas::FONT_STRONG, COLOR_WHITE,
                                               {control.x + 14, control.y, control.w - 28, control.h - 2}, CMajorRpCanvas::ALIGN_LEFT);
            if (bActive && m_bCaret)
                m_canvas.Shape({std::min(control.x + control.w - 12, control.x + 15 + fWidth), control.y + 9, 2, 24}, 0, 0, COLOR_WHITE);
            m_canvas.Shape(rects.second, 4, 0, isHot(PART_NEW_TEXT) ? COLOR_BUTTON_HOVER : COLOR_BUTTON);
            m_canvas.Text("Random", CMajorRpCanvas::FONT_STRONG, COLOR_TEXT, rects.second, CMajorRpCanvas::ALIGN_CENTER);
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
                m_canvas.Shape(key, 4, 0, bHot ? COLOR_ORANGE : strKey.empty() ? COLOR_BUTTON : COLOR_CONTROL, bHot || !strKey.empty() ? 1 : 0.6f);
                m_canvas.Text(strKey.empty() ? "-" : strKey, CMajorRpCanvas::FONT_STRONG,
                              bHot             ? COLOR_ON_ORANGE
                              : strKey.empty() ? COLOR_DIM
                                               : COLOR_TEXT,
                              {key.x + 6, key.y, key.w - 12, key.h}, CMajorRpCanvas::ALIGN_CENTER);
            }
            break;

        default:
            break;
    }
}

void CMajorRpSettingsView::PaintKeyQuestion()
{
    // The window behind steps back
    unsigned long* pPixels = m_canvas.GetPixels();
    for (int i = 0; i < m_iWidth * m_iHeight; i++)
        pPixels[i] = (pPixels[i] >> 2) & 0x3F3F3F;

    const SRect box{m_iWidth / 2.0f - 400, m_iHeight / 2.0f - 80, 800, 200};
    m_canvas.Shape(box, 6, 0, 0x1F1712);
    m_canvas.Text(m_strKeyFor, CMajorRpCanvas::FONT_STRONG, COLOR_WHITE, {box.x + 46, box.y + 72, box.w - 92, 36}, CMajorRpCanvas::ALIGN_LEFT);
    m_canvas.Text(m_bKeyIsAxis ? "Move a stick or trigger on the gamepad. Escape leaves it empty." : "Press a key or a mouse button. Escape leaves it empty.",
                  CMajorRpCanvas::FONT_NORMAL, COLOR_TEXT, {box.x + 46, box.y + 116, box.w - 92, 36}, CMajorRpCanvas::ALIGN_LEFT);
}

void CMajorRpSettingsView::Paint()
{
    m_canvas.Fill(COLOR_PANEL);

    for (int i = 0; i < static_cast<int>(m_pages.size()); i++)
    {
        const SRect rect = GetTabRect(i);
        const bool  bSelected = i == m_iPage;
        const bool  bHot = m_hover == SHit{PART_TAB, i};
        if (bSelected)
            m_canvas.Shape(rect, 4, SKEW, COLOR_ORANGE);
        m_canvas.Text(m_pages[i], CMajorRpCanvas::FONT_TAB,
                      bSelected ? COLOR_ON_ORANGE
                      : bHot    ? COLOR_TEXT
                                : COLOR_DIM,
                      {rect.x + 18, rect.y - 5, rect.w - 18, rect.h}, CMajorRpCanvas::ALIGN_LEFT, SKEW);
    }

    const std::pair<EPart, const char*> footer[] = {{PART_DEFAULTS, "LOAD DEFAULTS"}, {PART_CANCEL, "CANCEL"}, {PART_SAVE, "SAVE"}};
    for (const auto& [part, szText] : footer)
    {
        const SRect rect = GetFooterRect(part);
        const bool  bHot = m_hover.part == part;
        const bool  bSave = part == PART_SAVE;
        m_canvas.Shape(rect, 4, SKEW, bSave ? (bHot ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : (bHot ? COLOR_BUTTON_HOVER : COLOR_BUTTON));
        m_canvas.Text(szText, CMajorRpCanvas::FONT_BUTTON, bSave ? COLOR_ON_ORANGE : COLOR_TEXT, {rect.x, rect.y - 4, rect.w, rect.h},
                      CMajorRpCanvas::ALIGN_CENTER, SKEW);
    }

    // The rows are cut off at the top and bottom of the list
    const SRect list{0, ROWS_TOP, static_cast<float>(m_iWidth), GetListBottom() - ROWS_TOP};
    m_canvas.SetClip(&list);
    for (size_t i = 0; i < m_rows.size(); i++)
        PaintRow(i);
    m_canvas.SetClip(nullptr);

    if (GetMaxScroll() > 0)
    {
        const bool bHot = m_hover.part == PART_SCROLLBAR || m_drag.part == PART_SCROLLBAR;
        m_canvas.Shape({m_iWidth - 34.0f, ROWS_TOP, 8, GetListBottom() - ROWS_TOP}, 4, 0, COLOR_BUTTON, 0.7f);
        m_canvas.Shape(GetScrollThumb(), 4, 0, bHot ? COLOR_ORANGE : 0x5A4636);
    }
    if (IsKeyQuestionVisible())
        PaintKeyQuestion();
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
    if (!m_bDirty || (!m_canvas.IsReady() && !m_canvas.Create(m_iWidth, m_iHeight, m_strFontDir)))
        return;

    Paint();
    D3DLOCKED_RECT locked{};
    if (FAILED(m_pTexture->LockRect(0, &locked, nullptr, 0)))
        return;
    const unsigned long* pPixels = m_canvas.GetPixels();
    for (int y = 0; y < m_iHeight; y++)
    {
        const unsigned long* pSource = pPixels + static_cast<size_t>(y) * m_iWidth;
        DWORD*               pTarget = reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch);
        const bool           bCornerRow = y < PANEL_CORNER || y >= m_iHeight - PANEL_CORNER;
        for (int x = 0; x < m_iWidth; x++)
        {
            // GDI leaves the alpha channel empty
            DWORD dwAlpha = PANEL_ALPHA;
            if (bCornerRow && (x < PANEL_CORNER || x >= m_iWidth - PANEL_CORNER))
                dwAlpha = static_cast<DWORD>(
                    PANEL_ALPHA * Coverage(x + 0.5f - m_iWidth / 2.0f, y + 0.5f - m_iHeight / 2.0f, m_iWidth / 2.0f, m_iHeight / 2.0f, PANEL_CORNER));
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
