/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpDialogPainter.cpp
 *  PURPOSE:     Paints the small window with a title, a text and buttons
 *
 *  Design approved by Danex 2026-12-28 (PortlandRP_logi_demo.html): "one question", "invalid nick".
 *
 *****************************************************************************/

// No StdInc.h: the launcher uses this file too
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include "CMajorRpDialogPainter.h"
#include <algorithm>
#include <cmath>

using namespace MajorRpLook;

namespace
{
    // Sizes on a 1920x1080 screen
    constexpr float BOX_WIDTH = 800;
    constexpr float PADDING = 46;
    constexpr float TEXT_TOP = 72;
    constexpr float TEXT_MAX_HEIGHT = 480;
    constexpr float EDIT_HEIGHT = 56;
    constexpr float BUTTON_HEIGHT = 68;
    constexpr float BUTTON_GAP = 16;
    constexpr float BOTTOM = 40;
    constexpr float TITLE_SIZE = 88;
}  // namespace

CMajorRpDialogPainter::CMajorRpDialogPainter(SMajorRpDialogContent content, const std::string& strFontDir, float fScreenWidth, float fScreenHeight)
    : m_content(std::move(content)), m_fScale(std::clamp(std::min(fScreenHeight / 1080, fScreenWidth / 1100), 0.55f, 2.5f))
{
    // The stock texts have empty lines around them
    std::string& strMessage = m_content.strMessage;
    const size_t uiFirst = strMessage.find_first_not_of(" \r\n\t");
    const size_t uiLast = strMessage.find_last_not_of(" \r\n\t");
    strMessage = uiFirst == std::string::npos ? "" : strMessage.substr(uiFirst, uiLast - uiFirst + 1);

    CMajorRpCanvas measure;
    if (!measure.Create(1, 1, strFontDir, m_fScale))
        return;
    m_fTextHeight = std::min(TEXT_MAX_HEIGHT, measure.GetTextHeight(strMessage, CMajorRpCanvas::FONT_NORMAL, BOX_WIDTH - 2 * PADDING));
    for (std::string& strButton : m_content.buttons)
    {
        strButton = ToUpper(strButton);
        m_buttonWidths.push_back(std::max(120.0f, measure.GetTextWidth(strButton, CMajorRpCanvas::FONT_BUTTON) + 60));
    }
    m_fBoxHeight = TEXT_TOP + m_fTextHeight + BOTTOM;
    if (m_content.bEdit)
        m_fBoxHeight += 24 + EDIT_HEIGHT;
    if (!m_content.buttons.empty())
        m_fBoxHeight += 30 + BUTTON_HEIGHT;

    m_title = CMajorRpCanvas::MakeSticker(m_content.strTitle, TITLE_SIZE * m_fScale, (BOX_WIDTH - 90) * m_fScale, strFontDir);
    const int iBoxWidth = static_cast<int>(BOX_WIDTH * m_fScale);
    const int iBoxHeight = static_cast<int>(m_fBoxHeight * m_fScale);
    if (!m_canvas.Create(iBoxWidth, iBoxHeight, strFontDir, m_fScale))
        return;

    // Two thirds of the title are above the box
    m_iBoxY = m_title.iHeight * 62 / 100;
    m_iWidth = iBoxWidth;
    m_iHeight = m_iBoxY + iBoxHeight;
    m_iX = static_cast<int>((fScreenWidth - m_iWidth) / 2);
    m_iY = std::max(0, static_cast<int>((fScreenHeight - iBoxHeight) / 2) - m_iBoxY);
}

SMajorRpRect CMajorRpDialogPainter::GetButtonRect(int iButton) const
{
    float x = BOX_WIDTH - PADDING;
    for (int i = static_cast<int>(m_buttonWidths.size()) - 1; i >= iButton; i--)
        x -= m_buttonWidths[i] + (i > iButton ? BUTTON_GAP : 0);
    return {x, m_fBoxHeight - BOTTOM - BUTTON_HEIGHT, m_buttonWidths[iButton], BUTTON_HEIGHT};
}

SMajorRpRect CMajorRpDialogPainter::GetEditRect() const
{
    return {PADDING, TEXT_TOP + m_fTextHeight + 24, BOX_WIDTH - 2 * PADDING, EDIT_HEIGHT};
}

int CMajorRpDialogPainter::HitTest(float fScreenX, float fScreenY) const
{
    const float x = (fScreenX - m_iX) / m_fScale;
    const float y = (fScreenY - m_iY - m_iBoxY) / m_fScale;
    for (int i = 0; i < static_cast<int>(m_buttonWidths.size()); i++)
        if (GetButtonRect(i).Contains(x, y))
            return i;
    return m_content.bEdit && GetEditRect().Contains(x, y) ? EDIT : NOTHING;
}

bool CMajorRpDialogPainter::SetHovered(int iItem)
{
    const bool bChanged = iItem != m_iHovered;
    m_iHovered = iItem;
    return bChanged;
}

bool CMajorRpDialogPainter::SetCaret(bool bVisible)
{
    const bool bChanged = m_content.bEdit && bVisible != m_bCaret;
    m_bCaret = bVisible;
    return bChanged;
}

std::vector<unsigned long> CMajorRpDialogPainter::Paint()
{
    if (!m_canvas.IsReady())
        return std::vector<unsigned long>(static_cast<size_t>(m_iWidth) * m_iHeight);

    m_canvas.Fill(COLOR_PANEL);
    m_canvas.Text(m_content.strMessage, CMajorRpCanvas::FONT_NORMAL, COLOR_TEXT, {PADDING, TEXT_TOP, BOX_WIDTH - 2 * PADDING, m_fTextHeight + 2},
                  CMajorRpCanvas::ALIGN_WRAP);
    if (m_content.bEdit)
    {
        const SMajorRpRect edit = GetEditRect();
        m_canvas.Shape(edit, 4, 0, COLOR_BUTTON);
        m_canvas.Shape({edit.x, edit.y + edit.h - 3, edit.w, 3}, 0, 0, COLOR_ORANGE);
        const float fWidth = m_canvas.Text(m_content.strEdit, CMajorRpCanvas::FONT_STRONG, COLOR_WHITE, {edit.x + 16, edit.y, edit.w - 32, edit.h - 2},
                                           CMajorRpCanvas::ALIGN_LEFT);
        if (m_bCaret)
            m_canvas.Shape({std::min(edit.x + edit.w - 14, edit.x + 17 + fWidth), edit.y + 14, 2, 27}, 0, 0, COLOR_WHITE);
    }
    for (int i = 0; i < static_cast<int>(m_buttonWidths.size()); i++)
    {
        const SMajorRpRect button = GetButtonRect(i);
        const bool         bMain = i == static_cast<int>(m_buttonWidths.size()) - 1;
        const bool         bHot = i == m_iHovered;
        m_canvas.Shape(button, 4, SKEW, bMain ? (bHot ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : (bHot ? COLOR_BUTTON_HOVER : COLOR_BUTTON));
        m_canvas.Text(m_content.buttons[i], CMajorRpCanvas::FONT_BUTTON, bMain ? COLOR_ON_ORANGE : COLOR_TEXT, {button.x, button.y - 4, button.w, button.h},
                      CMajorRpCanvas::ALIGN_CENTER, SKEW);
    }

    return CMajorRpCanvas::Compose(m_canvas, m_title, static_cast<int>(36 * m_fScale), m_iBoxY, PANEL_CORNER * m_fScale);
}
