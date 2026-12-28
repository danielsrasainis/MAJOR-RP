/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpDialog.cpp
 *  PURPOSE:     Small window with a title, a text and buttons, as a part of the game's GUI
 *
 *  It is one picture in the GUI. The mouse and keyboard come from CLocalGUI::ProcessMessage before the GUI library
 *  sees them, so nothing behind the window can be clicked while it waits for an answer.
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpDialog.h"
#include "CMajorRpSound.h"
#include <algorithm>

extern CCore* g_pCore;

std::vector<CMajorRpDialog*> CMajorRpDialog::ms_open;

CMajorRpDialog::~CMajorRpDialog()
{
    Hide();
}

void CMajorRpDialog::Show(const SMajorRpDialogContent& content, std::function<void(int)> onButton)
{
    m_onButton = std::move(onButton);
    if (!IsVisible())
        MajorRpPlaySound(EMajorRpSound::POPUP);
    CGUI*           pGUI = g_pCore->GetGUI();
    const CVector2D vecScreen = pGUI->GetResolution();
    m_pPainter = std::make_unique<CMajorRpDialogPainter>(content, CalcMTASAPath("MTA\\cgui\\fonts\\"), vecScreen.fX, vecScreen.fY);

    if (!m_pImage)
    {
        m_pTexture.reset(pGUI->CreateTexture());
        m_pImage.reset(pGUI->CreateStaticImage());
        m_pImage->SetFrameEnabled(false);
        m_pImage->SetAlwaysOnTop(true);
    }
    ms_open.erase(std::remove(ms_open.begin(), ms_open.end(), this), ms_open.end());
    ms_open.push_back(this);
    Update();
    m_pImage->SetVisible(true);
    m_pImage->BringToFront();
}

void CMajorRpDialog::Hide()
{
    ms_open.erase(std::remove(ms_open.begin(), ms_open.end(), this), ms_open.end());
    m_pPainter.reset();
    if (m_pImage)
        m_pImage->SetVisible(false);
}

bool CMajorRpDialog::LoadPicture(CGUIStaticImage& image, CGUITexture& texture, const std::vector<unsigned long>& picture, int iWidth, int iHeight)
{
    // The GUI library makes square textures and leaves the rest of them undefined, so fill the square here
    const int                  iSize = std::max({iWidth, iHeight, 1});
    std::vector<unsigned long> square(static_cast<size_t>(iSize) * iSize);
    for (int y = 0; y < iHeight; y++)
        std::copy_n(&picture[static_cast<size_t>(y) * iWidth], iWidth, &square[static_cast<size_t>(y) * iSize]);
    try
    {
        texture.LoadFromMemory(square.data(), iSize, iSize);
    }
    catch (...)
    {
        return false;  // no video memory: the last picture stays
    }
    if (!image.LoadFromTexture(&texture))
        return false;
    // Without this the library never makes an element bigger than the screen, and a wide square picture gets squashed
    const CVector2D vecSize(static_cast<float>(iSize), static_cast<float>(iSize));
    image.SetMaximumSize(vecSize);
    image.SetSize(vecSize, false);
    return true;
}

void CMajorRpDialog::Update()
{
    if (LoadPicture(*m_pImage, *m_pTexture, m_pPainter->Paint(), m_pPainter->GetWidth(), m_pPainter->GetHeight()))
        m_pImage->SetPosition(CVector2D(static_cast<float>(m_pPainter->GetX()), static_cast<float>(m_pPainter->GetY())), false);
}

void CMajorRpDialog::Click(int iItem)
{
    // The handler can close this window or show another text in it
    const std::function<void(int)> onButton = m_onButton;
    MajorRpPlaySound(EMajorRpSound::CLICK);
    if (onButton)
        onButton(iItem);
    else
        Hide();
}

void CMajorRpDialog::Type(wchar_t c)
{
    const SMajorRpDialogContent& content = m_pPainter->GetContent();
    if (!content.bEdit)
        return;
    std::string strText = content.strEdit;
    if (c == L'\b' && !strText.empty())
        strText.pop_back();
    else if (c > 32 && c < 127 && strText.size() < content.uiMaxEditLength)  // the only characters a nick can have
        strText += static_cast<char>(c);
    else
        return;
    m_pPainter->SetEditText(strText);
    if (m_onEdit)
        m_onEdit(strText);
    Update();
}

bool CMajorRpDialog::IsAnyWaiting()
{
    return std::any_of(ms_open.begin(), ms_open.end(), [](const CMajorRpDialog* pDialog) { return !pDialog->m_pPainter->GetContent().buttons.empty(); });
}

void CMajorRpDialog::Pulse()
{
    for (CMajorRpDialog* pDialog : ms_open)
        if (pDialog->m_pPainter->SetCaret(GetTickCount32() % 1000 < 500))
            pDialog->Update();
}

bool CMajorRpDialog::ProcessMessage(UINT uMsg, WPARAM wParam, float fMouseX, float fMouseY)
{
    // Windows without buttons ("please wait") don't take any input
    const auto iter = std::find_if(ms_open.rbegin(), ms_open.rend(), [](const CMajorRpDialog* p) { return !p->m_pPainter->GetContent().buttons.empty(); });
    if (iter == ms_open.rend())
        return false;
    CMajorRpDialog*        pDialog = *iter;
    CMajorRpDialogPainter& painter = *pDialog->m_pPainter;
    const int              iButtons = static_cast<int>(painter.GetContent().buttons.size());

    switch (uMsg)
    {
        case WM_MOUSEMOVE:
        {
            const int iItem = painter.HitTest(fMouseX, fMouseY);
            if (painter.SetHovered(iItem))
            {
                if (iItem >= 0)
                    MajorRpPlaySound(EMajorRpSound::HOVER);
                pDialog->Update();
                const char* szCursor = iItem >= 0 ? "MouseHand" : "MouseArrow";
                pDialog->m_pImage->SetProperty("MouseCursorImage", SString("set:CGUI-Images image:%s", szCursor));
                g_pCore->GetGUI()->SetMouseCursorImage(szCursor);
            }
            return false;  // the GUI library moves the cursor
        }

        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        {
            const int iItem = painter.HitTest(fMouseX, fMouseY);
            if (iItem >= 0)
                pDialog->Click(iItem);
            return true;
        }

        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MOUSEWHEEL:
            return true;

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE)
                pDialog->Click(0);  // NO, CANCEL or the only button
            else if (wParam == VK_RETURN && (iButtons == 1 || painter.GetContent().bEdit))
                pDialog->Click(iButtons - 1);
            return true;

        case WM_CHAR:
            pDialog->Type(static_cast<wchar_t>(wParam));
            return true;

        default:
            return false;
    }
}
