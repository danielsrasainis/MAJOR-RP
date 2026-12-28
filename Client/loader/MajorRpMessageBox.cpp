/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Client/loader/MajorRpMessageBox.cpp
 *  PURPOSE:     Windows of the launcher in the style of the game: questions, errors and "the game crashed"
 *
 *  Every function here gives up quietly if something doesn't work; the caller then uses the plain Windows box.
 *
 *****************************************************************************/

#include "Dialogs.h"
#include "majorrp_config.h"
#include "../core/CMajorRpDialogPainter.h"
#include <algorithm>
#include <mmsystem.h>
#include <windowsx.h>

#pragma comment(lib, "winmm.lib")

SString GetMTASAPath();  // Utils.cpp

namespace
{
    constexpr const char* WINDOW_CLASS = "PortlandRpMessage";
    constexpr int         FAILED_TO_SHOW = -1;

    class CMessageWindow
    {
    public:
        // Returns the number of the button. The first button is the answer for Escape and Alt+F4
        int Run(const SMajorRpDialogContent& content, bool bTopmost);

    private:
        static LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
        LRESULT                 HandleMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
        bool                    Draw(HWND hWnd);
        void                    Hover(HWND hWnd, int iItem);

        std::unique_ptr<CMajorRpDialogPainter> m_pPainter;
        int                                    m_iButtons = 0;
        int                                    m_iPressed = FAILED_TO_SHOW;
        bool                                   m_bDone = false;
        bool                                   m_bPlaced = false;
    };

    bool CMessageWindow::Draw(HWND hWnd)
    {
        const std::vector<unsigned long> picture = m_pPainter->Paint();
        SIZE                             size{m_pPainter->GetWidth(), m_pPainter->GetHeight()};
        BITMAPINFO                       info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = size.cx;
        info.bmiHeader.biHeight = -size.cy;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void*   pBits = nullptr;
        HDC     hDC = CreateCompatibleDC(nullptr);
        HBITMAP hBitmap = hDC ? CreateDIBSection(hDC, &info, DIB_RGB_COLORS, &pBits, nullptr, 0) : nullptr;
        bool    bOk = false;
        if (hBitmap && pBits)
        {
            // Windows wants the colours multiplied by the alpha
            unsigned long* pTarget = static_cast<unsigned long*>(pBits);
            for (size_t i = 0; i < picture.size(); i++)
            {
                const unsigned long a = picture[i] >> 24;
                unsigned long       pixel = a << 24;
                for (int iShift = 0; iShift < 24; iShift += 8)
                    pixel |= (((picture[i] >> iShift) & 0xFF) * a / 255) << iShift;
                pTarget[i] = pixel;
            }
            HGDIOBJ       hOld = SelectObject(hDC, hBitmap);
            POINT         origin{};
            POINT         position{m_pPainter->GetX(), m_pPainter->GetY()};
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            // Only the first time in the middle: the player can drag it away
            bOk = UpdateLayeredWindow(hWnd, nullptr, m_bPlaced ? nullptr : &position, &size, hDC, &origin, 0, &blend, ULW_ALPHA) != FALSE;
            m_bPlaced = true;
            SelectObject(hDC, hOld);
        }
        if (hBitmap)
            DeleteObject(hBitmap);
        if (hDC)
            DeleteDC(hDC);
        return bOk;
    }

    void CMessageWindow::Hover(HWND hWnd, int iItem)
    {
        if (m_pPainter->SetHovered(iItem))
            Draw(hWnd);
    }

    LRESULT CALLBACK CMessageWindow::WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_NCCREATE)
            SetWindowLongPtrA(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTA*>(lParam)->lpCreateParams));
        CMessageWindow* pThis = reinterpret_cast<CMessageWindow*>(GetWindowLongPtrA(hWnd, GWLP_USERDATA));
        return pThis ? pThis->HandleMessage(hWnd, uMsg, wParam, lParam) : DefWindowProcA(hWnd, uMsg, wParam, lParam);
    }

    LRESULT CMessageWindow::HandleMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        const auto getItem = [&](int x, int y)
        { return m_pPainter->HitTest(static_cast<float>(x + m_pPainter->GetX()), static_cast<float>(y + m_pPainter->GetY())); };

        switch (uMsg)
        {
            case WM_NCHITTEST:
            {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ScreenToClient(hWnd, &point);
                if (getItem(point.x, point.y) >= 0)
                    return HTCLIENT;
                Hover(hWnd, CMajorRpDialogPainter::NOTHING);
                return HTCAPTION;  // everything but the buttons can be used to move the window
            }

            case WM_MOUSEMOVE:
            {
                Hover(hWnd, getItem(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hWnd, 0};
                TrackMouseEvent(&track);
                return 0;
            }

            case WM_MOUSELEAVE:
                Hover(hWnd, CMajorRpDialogPainter::NOTHING);
                return 0;

            case WM_SETCURSOR:
                SetCursor(LoadCursorA(nullptr, reinterpret_cast<LPCSTR>(LOWORD(lParam) == HTCLIENT ? IDC_HAND : IDC_ARROW)));
                return TRUE;

            case WM_LBUTTONUP:
            {
                const int iItem = getItem(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
                if (iItem >= 0)
                {
                    m_iPressed = iItem;
                    m_bDone = true;
                }
                return 0;
            }

            case WM_KEYDOWN:
                if (wParam == VK_RETURN || wParam == VK_ESCAPE)
                {
                    m_iPressed = wParam == VK_RETURN ? m_iButtons - 1 : 0;
                    m_bDone = true;
                }
                return 0;

            case WM_CLOSE:
                m_iPressed = 0;
                m_bDone = true;
                return 0;

            default:
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
    }

    int CMessageWindow::Run(const SMajorRpDialogContent& content, bool bTopmost)
    {
        const SString strRoot = GetMTASAPath();
        if (content.buttons.empty() || !FileExists(PathJoin(strRoot, "MTA", "cgui", "fonts", "Anton.ttf")))
            return FAILED_TO_SHOW;

        m_iButtons = static_cast<int>(content.buttons.size());
        m_pPainter =
            std::make_unique<CMajorRpDialogPainter>(content, PathJoin(strRoot, "MTA", "cgui", "fonts") + "\\",
                                                    static_cast<float>(GetSystemMetrics(SM_CXSCREEN)), static_cast<float>(GetSystemMetrics(SM_CYSCREEN)));
        if (m_pPainter->GetWidth() <= 0)
            return FAILED_TO_SHOW;

        WNDCLASSA windowClass{};
        windowClass.lpfnWndProc = &CMessageWindow::WindowProc;
        windowClass.hInstance = GetModuleHandleA(nullptr);
        windowClass.hIcon = LoadIconA(windowClass.hInstance, MAKEINTRESOURCEA(110));  // IDI_ICON1 from Launcher
        windowClass.lpszClassName = WINDOW_CLASS;
        RegisterClassA(&windowClass);

        HWND hWnd =
            CreateWindowExA(WS_EX_LAYERED | WS_EX_APPWINDOW | (bTopmost ? WS_EX_TOPMOST : 0), WINDOW_CLASS, MAJORRP_PRODUCT_NAME, WS_POPUP, m_pPainter->GetX(),
                            m_pPainter->GetY(), m_pPainter->GetWidth(), m_pPainter->GetHeight(), nullptr, nullptr, windowClass.hInstance, this);
        if (!hWnd)
            return FAILED_TO_SHOW;
        if (!Draw(hWnd))
        {
            DestroyWindow(hWnd);
            return FAILED_TO_SHOW;
        }
        ShowWindow(hWnd, SW_SHOW);
        SetForegroundWindow(hWnd);
        SetFocus(hWnd);
        PlaySoundA(PathJoin(strRoot, "MTA", "sounds", "menu", "error.wav"), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);

        MSG msg{};
        while (!m_bDone && IsWindow(hWnd))
        {
            const BOOL bResult = GetMessageA(&msg, nullptr, 0, 0);
            if (bResult <= 0)
            {
                // The program is closing: leave the message for the loop that waits for it
                if (bResult == 0)
                    PostQuitMessage(static_cast<int>(msg.wParam));
                m_iPressed = 0;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (IsWindow(hWnd))
            DestroyWindow(hWnd);
        return m_iPressed;
    }
}  // namespace

int MajorRpMessageBox(const SString& strText, const SString& strCaption, UINT uiType)
{
    // Left to right, the last one is the orange one
    std::vector<std::pair<const char*, int>> buttons;
    switch (uiType & MB_TYPEMASK)
    {
        case MB_OK:
            buttons = {{_("OK"), IDOK}};
            break;
        case MB_OKCANCEL:
            buttons = {{_("Cancel"), IDCANCEL}, {_("OK"), IDOK}};
            break;
        case MB_YESNO:
            buttons = {{_("No"), IDNO}, {_("Yes"), IDYES}};
            break;
        case MB_RETRYCANCEL:
            buttons = {{_("Cancel"), IDCANCEL}, {"Retry", IDRETRY}};
            break;
        default:
            return 0;
    }

    SMajorRpDialogContent content;
    content.strTitle = strCaption;
    content.strMessage = strText;
    for (const auto& [szText, iId] : buttons)
        content.buttons.push_back(szText);
    CMessageWindow window;
    const int      iButton = window.Run(content, (uiType & (MB_TOPMOST | MB_SYSTEMMODAL)) != 0);
    return iButton < 0 ? 0 : buttons[iButton].second;
}

SString MajorRpShowCrash(const SString& strCrashInfo)
{
    // The report is several screens long. Show what helps to recognise the crash; the rest is in the saved report
    std::vector<SString> lines;
    strCrashInfo.Replace("\r", "").Split("\n", lines);
    SString strMessage;
    SString strCode;
    for (const SString& strLine : lines)
    {
        SString       strName, strValue;
        const SString strTrimmed = strLine.TrimStart(" ").TrimEnd(" ");
        if (strTrimmed.BeginsWith("** ") || strTrimmed.BeginsWith("Reason:"))
            strMessage += strTrimmed.Replace("** ", "").Replace(" **", "") + "\n";
        else if (strTrimmed.Split(" = ", &strName, &strValue))
        {
            if (strName == "Time")
                strMessage += strValue + "\n";
            else if (strName == "Module")
                strMessage += "Module: " + ExtractFilename(strValue) + "\n";
            else if (strName == "Code")
                strCode = "Code: " + strValue;
            else if (strName == "Offset")
                strMessage += strCode + "   Offset: " + strValue + "\n";
        }
        if (strMessage.length() > 500)
            break;
    }
    strMessage += "\nThe report was saved. Do you want to restart the game?";

    // The game may have left the desktop in its own resolution
    ChangeDisplaySettingsA(nullptr, 0);
    Sleep(300);

    SMajorRpDialogContent content;
    content.strTitle = "The game crashed";
    content.strMessage = strMessage;
    content.buttons = {"Close", "Open reports", "Restart"};
    for (;;)
    {
        CMessageWindow window;
        switch (window.Run(content, true))
        {
            case 0:
                return "quit";
            case 1:
                ShellExecuteNonBlocking("open", CalcMTASAPath("mta\\dumps"));
                break;  // and ask again
            case 2:
                return "ok";
            default:
                return "";
        }
    }
}
