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

#include "StdInc.h"
#include "CMajorRpDialog.h"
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
    const float x = (fScreenX - m_iX - m_iBoxX) / m_fScale;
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
    std::vector<unsigned long> picture(static_cast<size_t>(m_iWidth) * m_iHeight);
    if (!m_canvas.IsReady())
        return picture;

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

    // The box...
    const unsigned long* pBox = m_canvas.GetPixels();
    const int            iBoxWidth = m_canvas.GetWidth();
    const int            iBoxHeight = m_canvas.GetHeight();
    const float          fCorner = PANEL_CORNER * m_fScale;
    for (int y = 0; y < iBoxHeight; y++)
    {
        for (int x = 0; x < iBoxWidth; x++)
        {
            const float         f = Coverage(x + 0.5f - iBoxWidth / 2.0f, y + 0.5f - iBoxHeight / 2.0f, iBoxWidth / 2.0f, iBoxHeight / 2.0f, fCorner);
            const unsigned long alpha = static_cast<unsigned long>(PANEL_ALPHA * f + 0.5f);
            picture[static_cast<size_t>(y + m_iBoxY) * m_iWidth + x + m_iBoxX] = (alpha << 24) | (pBox[static_cast<size_t>(y) * iBoxWidth + x] & 0xFFFFFF);
        }
    }

    // ... and the title over its upper edge
    const int iTitleX = m_iBoxX + static_cast<int>(36 * m_fScale) - m_title.iLeft;
    for (int y = 0; y < m_title.iHeight && y < m_iHeight; y++)
    {
        for (int x = std::max(0, -iTitleX); x < m_title.iWidth && x + iTitleX < m_iWidth; x++)
        {
            const unsigned long over = m_title.pixels[static_cast<size_t>(y) * m_title.iWidth + x];  // premultiplied
            unsigned long&      pixel = picture[static_cast<size_t>(y) * m_iWidth + x + iTitleX];
            const float         fOver = (over >> 24) / 255.0f;
            const float         fUnder = (pixel >> 24) / 255.0f * (1 - fOver);
            const float         fAlpha = fOver + fUnder;
            if (fOver <= 0)
                continue;
            unsigned long result = static_cast<unsigned long>(fAlpha * 255 + 0.5f) << 24;
            for (int iShift = 0; iShift < 24; iShift += 8)
            {
                const float fValue = (((over >> iShift) & 0xFF) + ((pixel >> iShift) & 0xFF) * fUnder) / fAlpha;
                result |= static_cast<unsigned long>(std::min(255.0f, fValue + 0.5f)) << iShift;
            }
            pixel = result;
        }
    }
    return picture;
}
