/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpDialog.h
 *  PURPOSE:     Small window with a title, a text and buttons
 *
 *****************************************************************************/

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "CMajorRpCanvas.h"

struct SMajorRpDialogContent
{
    std::string              strTitle;
    std::string              strMessage;
    std::vector<std::string> buttons;  // left to right, the last one is the orange one
    bool                     bEdit = false;
    std::string              strEdit;
    size_t                   uiMaxEditLength = 64;

    bool operator==(const SMajorRpDialogContent&) const = default;
};

// Paints the window and finds out what was clicked. It knows nothing about the GUI, so it can be tested on its own.
class CMajorRpDialogPainter
{
public:
    // strFontDir ends with a backslash
    CMajorRpDialogPainter(SMajorRpDialogContent content, const std::string& strFontDir, float fScreenWidth, float fScreenHeight);

    static constexpr int NOTHING = -1;
    static constexpr int EDIT = -2;

    // Position on the screen, in the middle of it
    int GetX() const { return m_iX; }
    int GetY() const { return m_iY; }
    int GetWidth() const { return m_iWidth; }
    int GetHeight() const { return m_iHeight; }

    int  HitTest(float fScreenX, float fScreenY) const;  // number of the button, EDIT or NOTHING
    bool SetHovered(int iItem);                          // true = has to be painted again
    bool SetCaret(bool bVisible);
    void SetEditText(const std::string& strText) { m_content.strEdit = strText; }

    const SMajorRpDialogContent& GetContent() const { return m_content; }

    // Pixels with normal alpha, GetWidth() x GetHeight()
    std::vector<unsigned long> Paint();

private:
    SMajorRpRect GetButtonRect(int iButton) const;
    SMajorRpRect GetEditRect() const;

    SMajorRpDialogContent    m_content;
    float                    m_fScale;
    CMajorRpCanvas           m_canvas;  // only the dark box
    CMajorRpCanvas::SSticker m_title;
    std::vector<float>       m_buttonWidths;
    float                    m_fTextHeight = 0;
    float                    m_fBoxHeight = 0;
    int                      m_iBoxX = 0;  // place of the box in the picture; the title sticks out
    int                      m_iBoxY = 0;
    int                      m_iX = 0;
    int                      m_iY = 0;
    int                      m_iWidth = 0;
    int                      m_iHeight = 0;
    int                      m_iHovered = NOTHING;
    bool                     m_bCaret = false;
};

class CGUIStaticImage;
class CGUITexture;

// The same as a part of the game's GUI
class CMajorRpDialog
{
public:
    CMajorRpDialog() = default;
    ~CMajorRpDialog();
    CMajorRpDialog(const CMajorRpDialog&) = delete;
    CMajorRpDialog& operator=(const CMajorRpDialog&) = delete;

    // onButton gets the number of the button. It may close or change this window.
    void Show(const SMajorRpDialogContent& content, std::function<void(int)> onButton);
    void Hide();
    bool IsVisible() const { return m_pPainter != nullptr; }
    void SetEditHandler(std::function<void(const std::string&)> onEdit) { m_onEdit = std::move(onEdit); }

    // Input for the window in front. Returns true if the message is dealt with.
    static bool ProcessMessage(UINT uMsg, WPARAM wParam, float fMouseX, float fMouseY);
    static bool IsAnyWaiting();  // a window with buttons is open
    static void Pulse();         // every frame

private:
    void Click(int iItem);
    void Type(wchar_t c);
    void Update();

    static std::vector<CMajorRpDialog*> ms_open;  // the last one is in front

    std::unique_ptr<CMajorRpDialogPainter>  m_pPainter;
    std::unique_ptr<CGUITexture>            m_pTexture;
    std::unique_ptr<CGUIStaticImage>        m_pImage;
    std::function<void(int)>                m_onButton;
    std::function<void(const std::string&)> m_onEdit;
};
