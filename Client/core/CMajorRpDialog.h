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
#include "CMajorRpDialogPainter.h"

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

    // Puts a painted picture into a GUI image and gives the image its size
    static bool LoadPicture(CGUIStaticImage& image, CGUITexture& texture, const std::vector<unsigned long>& picture, int iWidth, int iHeight);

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
