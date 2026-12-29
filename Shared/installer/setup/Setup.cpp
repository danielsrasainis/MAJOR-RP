/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Shared/installer/setup/Setup.cpp
 *  PURPOSE:     The window of the installer and the uninstaller. It looks like the main menu of the game
 *
 *  All positions are for a 1920x1080 picture, like in the menu. The pictures (pictures\*.jpg) already contain the words
 *  and the light of the helicopter; "off" is the same picture with the light switched off.
 *
 *****************************************************************************/

#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
namespace Gdiplus  // gdiplus.h needs them
{
    using std::max;
    using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <thread>
#include "Install.h"
#include "Resource.h"
#include "../../../Client/core/CMajorRpCanvas.h"
#include "../../../Client/core/CMajorRpDialogPainter.h"

using namespace MajorRpLook;

namespace
{
    constexpr const wchar_t* WINDOW_CLASS = L"PortlandRpSetup";
    constexpr const wchar_t* WINDOW_TITLE = L"Portland RP";
    constexpr UINT_PTR       TIMER = 1;
    constexpr UINT           TIMER_MS = 33;
    constexpr UINT           WM_FINISHED = WM_APP + 1;
    constexpr int            NOTHING = -1;
    constexpr int            DIALOG = 1000;  // + number of the button

    enum EItem
    {
        ITEM_INSTALL_FOLDER,
        ITEM_GTA_FOLDER,
        ITEM_DESKTOP,
        ITEM_START_MENU,
        ITEM_BACK,
        ITEM_GO,
    };

    using Picture = std::vector<unsigned long>;

    std::string ToUtf8(const std::wstring& str)
    {
        std::string result(WideCharToMultiByte(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0, nullptr, nullptr), 0);
        WideCharToMultiByte(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
        return result;
    }

    std::pair<const void*, DWORD> GetData(int iId)
    {
        HRSRC hResource = FindResourceW(nullptr, MAKEINTRESOURCEW(iId), reinterpret_cast<LPCWSTR>(RT_RCDATA));
        return {LockResource(LoadResource(nullptr, hResource)), SizeofResource(nullptr, hResource)};
    }

    void Sound(int iId)
    {
        PlaySoundW(static_cast<LPCWSTR>(GetData(iId).first), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }

    // Windows can only load fonts by name from files
    std::wstring MakeFontFolder()
    {
        wchar_t szWindows[MAX_PATH]{};
        GetWindowsDirectoryW(szWindows, MAX_PATH);
        const std::wstring strFolder = std::wstring(szWindows) + L"\\Temp\\PortlandRpSetup" + std::to_wstring(GetCurrentProcessId()) + L"\\";
        CreateDirectoryW(strFolder.c_str(), nullptr);
        for (const auto& [iId, szName] : {std::pair{IDR_FONT_REGULAR, L"PRP-Roboto-Regular.ttf"}, {IDR_FONT_MEDIUM, L"PRP-Roboto-Medium.ttf"}, {IDR_FONT_ANTON, L"Anton.ttf"}})
        {
            const auto [pData, dwSize] = GetData(iId);
            HANDLE hFile = CreateFileW((strFolder + szName).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            DWORD  dwWritten;
            if (hFile == INVALID_HANDLE_VALUE)
                continue;
            WriteFile(hFile, pData, dwSize, &dwWritten, nullptr);
            CloseHandle(hFile);
        }
        return strFolder;
    }

    void RemoveFontFolder(const std::wstring& strFolder)
    {
        for (const wchar_t* szName : {L"PRP-Roboto-Regular.ttf", L"PRP-Roboto-Medium.ttf", L"Anton.ttf"})
            DeleteFileW((strFolder + szName).c_str());
        RemoveDirectoryW(strFolder.substr(0, strFolder.size() - 1).c_str());
    }

    Picture LoadPicture(int iId, int iWidth, int iHeight)
    {
        Picture picture(static_cast<size_t>(iWidth) * iHeight);
        const auto [pData, dwSize] = GetData(iId);
        HGLOBAL hMemory = GlobalAlloc(GMEM_MOVEABLE, dwSize);
        if (!pData || !hMemory)
            return picture;
        memcpy(GlobalLock(hMemory), pData, dwSize);
        GlobalUnlock(hMemory);
        IStream* pStream = nullptr;
        if (CreateStreamOnHGlobal(hMemory, TRUE, &pStream) != S_OK)
            return picture;
        {
            Gdiplus::Bitmap   source(pStream);
            Gdiplus::Bitmap   target(iWidth, iHeight, iWidth * 4, PixelFormat32bppRGB, reinterpret_cast<BYTE*>(picture.data()));
            Gdiplus::Graphics graphics(&target);
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::ImageAttributes attributes;
            attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);  // no dark line at the edges
            graphics.DrawImage(&source, Gdiplus::Rect(0, 0, iWidth, iHeight), 0, 0, source.GetWidth(), source.GetHeight(), Gdiplus::UnitPixel, &attributes);
        }
        pStream->Release();
        return picture;
    }

    // t: 0 = a, 256 = b
    unsigned long Mix(unsigned long a, unsigned long b, unsigned int t)
    {
        const unsigned long rb = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8;
        const unsigned long g = ((a & 0x00FF00) * (256 - t) + (b & 0x00FF00) * t) >> 8;
        return (rb & 0xFF00FF) | (g & 0x00FF00);
    }

    struct SWord  // of a picture that can be clicked
    {
        SMajorRpRect rect;
        int          iPicture;
    };
    struct SPage
    {
        int                iOff;    // picture without light
        int                iSteady;  // picture that is lit all the time, 0 = depends on the mouse
        std::vector<SWord> words;
    };
    enum EPage
    {
        PAGE_START,
        PAGE_FOLDERS,
        PAGE_BUSY,
        PAGE_READY,
        PAGE_REMOVE,
        PAGE_REMOVING,
        PAGE_REMOVED,
    };
    const SPage PAGES[] = {
        {IDR_START_OFF, 0, {{{730, 770, 550, 215}, IDR_START_0}, {{1605, 835, 205, 135}, IDR_START_1}}},
        {IDR_START_OFF, IDR_START_OFF, {}},
        {IDR_BUSY_OFF, IDR_BUSY_0, {}},
        {IDR_READY_OFF, 0, {{{740, 735, 480, 255}, IDR_READY_0}, {{1565, 835, 270, 135}, IDR_READY_1}}},
        {IDR_REMOVE_OFF, 0, {{{720, 785, 640, 200}, IDR_REMOVE_0}, {{1545, 835, 300, 135}, IDR_REMOVE_1}}},
        {IDR_REMOVING_OFF, IDR_REMOVING_0, {}},
        {IDR_REMOVED_OFF, 0, {{{830, 785, 420, 200}, IDR_REMOVED_0}}},
    };

    const SMajorRpRect PANEL{690, 496, 1150, 552};

    class CSetupWindow
    {
    public:
        CSetupWindow(Payload::CReader& payload, std::wstring strRemoveFolder) : m_payload(payload), m_strRemoveFolder(std::move(strRemoveFolder)) {}
        ~CSetupWindow()
        {
            if (m_worker.joinable())
                m_worker.join();
            m_canvas.Release();
            RemoveFontFolder(m_strFonts);
        }
        void Run(const std::wstring& strStartError);

    private:
        static LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
        LRESULT                 HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);

        void Paint(HDC hDC);
        void PaintFolders();
        void PaintProgress();
        void Blend(const Picture& picture, int iWidth, int iHeight, int iX, int iY, bool bPremultiplied);
        void Animate();
        void Refresh() { InvalidateRect(m_hWnd, nullptr, FALSE); }

        const Picture& GetPicture(int iId);
        void           Show(EPage page);
        int            HitTest(int iX, int iY) const;
        void           Hover(int iItem);
        void           Click(int iItem);
        void           PressFolderItem(int iItem);
        void           Close();
        void           UpdateFolders();
        void           PickFolder(bool bGta);
        void           StartWork(bool bRemove);
        void           Ask(const std::string& strTitle, const std::wstring& strText, std::vector<std::string> buttons, std::function<void(int)> fnAnswer = {});

        SMajorRpRect GetItemRect(int iItem) const;
        bool         CanInstall() const { return m_strProblem.empty(); }

        Payload::CReader&      m_payload;
        std::wstring           m_strRemoveFolder;  // empty = this is the installer
        std::wstring           m_strFonts;
        std::string            m_strFontsAnsi;
        HWND                   m_hWnd = nullptr;
        int                    m_iWidth = 0;
        int                    m_iHeight = 0;
        float                  m_fScale = 1;
        CMajorRpCanvas         m_canvas;
        std::map<int, Picture> m_pictures;

        EPage m_page = PAGE_START;
        int   m_iHovered = NOTHING;
        int   m_iPicture = 0;      // the lit picture that is shown or fading out
        float m_fLight = 0;        // 0 = off
        int   m_iLastPercent = -1;
        DWORD m_dwStart = 0;

        Install::SChoice         m_choice;
        std::string              m_strProblem;  // why INSTALL can't be pressed
        std::string              m_strSpace;
        CMajorRpCanvas::SSticker m_title;

        std::unique_ptr<CMajorRpDialogPainter> m_pDialog;
        Picture                                m_dialogPicture;
        std::function<void(int)>               m_fnAnswer;

        Install::SProgress m_progress;
        std::thread        m_worker;
        std::wstring       m_strResult;
        bool               m_bWorking = false;
        bool               m_bQuitAfterWork = false;
        bool               m_bRemoved = false;
    };

    const Picture& CSetupWindow::GetPicture(int iId)
    {
        Picture& picture = m_pictures[iId];
        if (picture.empty())
            picture = LoadPicture(iId, m_iWidth, m_iHeight);
        return picture;
    }

    void CSetupWindow::Show(EPage page)
    {
        m_page = page;
        m_iHovered = NOTHING;
        m_fLight = 0;
        m_iPicture = PAGES[page].iSteady;
        if (page == PAGE_FOLDERS)
            UpdateFolders();
        // Load the pictures now, not when the mouse moves
        GetPicture(PAGES[page].iOff);
        for (const SWord& word : PAGES[page].words)
            GetPicture(word.iPicture);
        POINT point;
        GetCursorPos(&point);
        ScreenToClient(m_hWnd, &point);
        m_iHovered = HitTest(point.x, point.y);
        Refresh();
    }

    void CSetupWindow::Ask(const std::string& strTitle, const std::wstring& strText, std::vector<std::string> buttons, std::function<void(int)> fnAnswer)
    {
        SMajorRpDialogContent content;
        content.strTitle = strTitle;
        content.strMessage = ToUtf8(strText);
        content.buttons = std::move(buttons);
        m_pDialog = std::make_unique<CMajorRpDialogPainter>(content, m_strFontsAnsi, static_cast<float>(m_iWidth), static_cast<float>(m_iHeight));
        m_dialogPicture = m_pDialog->Paint();
        m_fnAnswer = std::move(fnAnswer);
        m_iHovered = NOTHING;
        Sound(IDR_SOUND_ERROR);
        Refresh();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Painting

    void CSetupWindow::Blend(const Picture& picture, int iWidth, int iHeight, int iX, int iY, bool bPremultiplied)
    {
        unsigned long* pPixels = m_canvas.GetPixels();
        for (int y = std::max(0, -iY); y < iHeight && y + iY < m_iHeight; y++)
        {
            for (int x = std::max(0, -iX); x < iWidth && x + iX < m_iWidth; x++)
            {
                const unsigned long source = picture[static_cast<size_t>(y) * iWidth + x];
                const unsigned int  uiAlpha = (source >> 24) + (source >> 31);  // 0-256
                unsigned long&      target = pPixels[static_cast<size_t>(y + iY) * m_iWidth + x + iX];
                target = bPremultiplied ? Mix(target, 0, uiAlpha) + (source & 0xFFFFFF) : Mix(target, source, uiAlpha);
            }
        }
    }

    void CSetupWindow::Paint(HDC hDC)
    {
        const Picture& off = GetPicture(PAGES[m_page].iOff);
        unsigned long* pPixels = m_canvas.GetPixels();
        if (m_iPicture && m_iPicture != PAGES[m_page].iOff && m_fLight > 0)
        {
            const Picture& lit = GetPicture(m_iPicture);
            // The lamp isn't quite steady
            const float        fTime = (GetTickCount() - m_dwStart) / 1000.0f;
            const float        fFlicker = 0.95f + 0.05f * std::sin(fTime * 2.1f) * std::sin(fTime * 5.3f + 1);
            const unsigned int t = static_cast<unsigned int>(256 * m_fLight * fFlicker);
            for (size_t i = 0; i < off.size(); i++)
                pPixels[i] = Mix(off[i], lit[i], t);
        }
        else
            std::copy(off.begin(), off.end(), pPixels);

        if (m_page == PAGE_FOLDERS)
            PaintFolders();
        if (m_page == PAGE_BUSY || m_page == PAGE_REMOVING)
            PaintProgress();
        if (m_pDialog)
        {
            for (int i = 0, iCount = m_iWidth * m_iHeight; i < iCount; i++)
                pPixels[i] = Mix(m_canvas.GetPixels()[i], 0, 110);
            Blend(m_dialogPicture, m_pDialog->GetWidth(), m_pDialog->GetHeight(), m_pDialog->GetX(), m_pDialog->GetY(), false);
        }

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = m_iWidth;
        info.bmiHeader.biHeight = -m_iHeight;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        SetDIBitsToDevice(hDC, 0, 0, m_iWidth, m_iHeight, 0, 0, 0, m_iHeight, m_canvas.GetPixels(), &info, DIB_RGB_COLORS);
    }

    SMajorRpRect CSetupWindow::GetItemRect(int iItem) const
    {
        const float fLeft = PANEL.x + 50;
        const float fRight = PANEL.x + PANEL.w - 50;
        switch (iItem)
        {
            case ITEM_INSTALL_FOLDER:
                return {fRight - 190, PANEL.y + 112, 190, 60};
            case ITEM_GTA_FOLDER:
                return {fRight - 190, PANEL.y + 226, 190, 60};
            case ITEM_DESKTOP:
                return {fLeft, PANEL.y + 308, 360, 48};
            case ITEM_START_MENU:
                return {fLeft + 420, PANEL.y + 308, 400, 48};
            case ITEM_BACK:
                return {fRight - 480, PANEL.y + PANEL.h - 100, 200, 70};
            default:
                return {fRight - 260, PANEL.y + PANEL.h - 100, 260, 70};
        }
    }

    void CSetupWindow::PaintFolders()
    {
        const auto button = [&](int iItem, const char* szText, bool bOrange, bool bEnabled = true)
        {
            const SMajorRpRect  rect = GetItemRect(iItem);
            const bool          bHovered = m_iHovered == iItem && bEnabled;
            const unsigned long color = !bEnabled ? COLOR_CONTROL
                                        : bOrange ? (bHovered ? COLOR_ORANGE_HOVER : COLOR_ORANGE)
                                                  : (bHovered ? COLOR_BUTTON_HOVER : COLOR_BUTTON);
            m_canvas.Shape(rect, 4, SKEW, color);
            m_canvas.Text(szText, CMajorRpCanvas::FONT_BUTTON, !bEnabled ? COLOR_DIM : bOrange ? COLOR_ON_ORANGE : COLOR_WHITE, rect, CMajorRpCanvas::ALIGN_CENTER,
                          SKEW);
        };
        const auto folder = [&](int iItem, const char* szTitle, const std::wstring& strPath, const char* szEmpty)
        {
            const SMajorRpRect change = GetItemRect(iItem);
            const SMajorRpRect box{PANEL.x + 50, change.y, change.x - 24 - PANEL.x - 50, change.h};
            m_canvas.Text(szTitle, CMajorRpCanvas::FONT_HEADER, COLOR_HEADER, {box.x, box.y - 38, box.w, 32}, CMajorRpCanvas::ALIGN_LEFT);
            m_canvas.Shape(box, 4, 0, COLOR_CONTROL);
            m_canvas.Text(strPath.empty() ? szEmpty : ToUtf8(strPath), CMajorRpCanvas::FONT_NORMAL, strPath.empty() ? COLOR_ORANGE : COLOR_WHITE,
                          {box.x + 20, box.y, box.w - 40, box.h}, CMajorRpCanvas::ALIGN_LEFT);
            button(iItem, "CHANGE", false);
        };
        const auto toggle = [&](int iItem, const char* szText, bool bOn)
        {
            const SMajorRpRect rect = GetItemRect(iItem);
            const SMajorRpRect track{rect.x, rect.y + 8, 62, 32};
            m_canvas.Shape(track, 16, 0, bOn ? (m_iHovered == iItem ? COLOR_ORANGE_HOVER : COLOR_ORANGE) : (m_iHovered == iItem ? COLOR_BUTTON_HOVER : COLOR_CONTROL));
            m_canvas.Shape({track.x + (bOn ? 34 : 4), track.y + 4, 24, 24}, 12, 0, bOn ? COLOR_WHITE : COLOR_DIM);
            m_canvas.Text(szText, CMajorRpCanvas::FONT_NORMAL, COLOR_TEXT, {rect.x + 80, rect.y, rect.w - 80, rect.h}, CMajorRpCanvas::ALIGN_LEFT);
        };

        m_canvas.Shape(PANEL, 8, 0, COLOR_PANEL);
        folder(ITEM_INSTALL_FOLDER, "INSTALL PORTLAND RP TO", m_choice.strFolder, "");
        folder(ITEM_GTA_FOLDER, "YOUR GTA SAN ANDREAS", m_choice.strGta, "Not found. Please choose the folder with gta_sa.exe");
        toggle(ITEM_DESKTOP, "Desktop shortcut", m_choice.bDesktop);
        toggle(ITEM_START_MENU, "Start menu shortcut", m_choice.bStartMenu);
        m_canvas.Shape({PANEL.x + 50, PANEL.y + 374, PANEL.w - 100, 2}, 0, 0, COLOR_LINE);
        m_canvas.Text(m_strProblem.empty() ? m_strSpace : m_strProblem, CMajorRpCanvas::FONT_NORMAL, m_strProblem.empty() ? COLOR_DIM : COLOR_ORANGE,
                      {PANEL.x + 50, PANEL.y + 384, PANEL.w - 100, 44}, CMajorRpCanvas::ALIGN_LEFT);
        button(ITEM_BACK, "BACK", false);
        button(ITEM_GO, "INSTALL", true, CanInstall());
        Blend(m_title.pixels, m_title.iWidth, m_title.iHeight, static_cast<int>((PANEL.x + 160) * m_fScale) - m_title.iLeft,
              static_cast<int>((PANEL.y - 82) * m_fScale) - m_title.iTop, true);
    }

    void CSetupWindow::PaintProgress()
    {
        const float        fDone = m_progress.iPermille / 1000.0f;
        const SMajorRpRect bar{775, 1024, 780, 20};
        m_canvas.Shape({bar.x - 26, 976, bar.w + 52, 86}, 6, SKEW, COLOR_PANEL, 0.88f);
        m_canvas.Text(ToUtf8(m_progress.szStep.load()), CMajorRpCanvas::FONT_NORMAL, COLOR_TEXT, {bar.x, 982, bar.w - 120, 38}, CMajorRpCanvas::ALIGN_LEFT);
        m_canvas.Text(std::to_string(static_cast<int>(fDone * 100)) + "%", CMajorRpCanvas::FONT_BUTTON, COLOR_WHITE, {bar.x, 980, bar.w, 40},
                      CMajorRpCanvas::ALIGN_RIGHT);
        m_canvas.Shape(bar, 4, SKEW, COLOR_CONTROL);
        if (fDone > 0.005f)
        {
            const SMajorRpRect done{bar.x, bar.y, std::max(10.0f, bar.w * fDone), bar.h};
            m_canvas.Shape(done, 4, SKEW, COLOR_ORANGE);
            // A light runs over the finished part, so it is clear that something still happens
            const float fX = done.x - 160 + std::fmod((GetTickCount() - m_dwStart) * 0.45f, 1100.0f);
            m_canvas.SetClip(&done);
            for (int i = 0; i < 8; i++)
                m_canvas.Shape({fX + i * 9, bar.y, 144.0f - i * 18, bar.h}, 4, SKEW, COLOR_WHITE, 0.05f);
            m_canvas.SetClip(nullptr);
        }
    }

    void CSetupWindow::Animate()
    {
        const SPage& page = PAGES[m_page];
        int          iWanted = page.iSteady;
        if (!iWanted && !m_pDialog && m_iHovered >= 0 && m_iHovered < static_cast<int>(page.words.size()))
            iWanted = page.words[m_iHovered].iPicture;
        const float fBefore = m_fLight;
        if (iWanted && (iWanted == m_iPicture || m_fLight <= 0))
        {
            m_iPicture = iWanted;
            m_fLight = std::min(1.0f, m_fLight + 0.2f);
        }
        else
            m_fLight = std::max(0.0f, m_fLight - (iWanted ? 0.34f : 0.2f));
        if ((m_fLight > 0 && m_iPicture != page.iOff) || fBefore != m_fLight || m_bWorking)
            Refresh();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mouse and buttons

    int CSetupWindow::HitTest(int iX, int iY) const
    {
        if (m_pDialog)
        {
            const int iButton = m_pDialog->HitTest(static_cast<float>(iX), static_cast<float>(iY));
            return iButton >= 0 ? DIALOG + iButton : NOTHING;
        }
        const float fX = iX / m_fScale;
        const float fY = iY / m_fScale;
        if (m_page == PAGE_FOLDERS)
        {
            for (int i = ITEM_INSTALL_FOLDER; i <= ITEM_GO; i++)
                if (GetItemRect(i).Contains(fX, fY) && (i != ITEM_GO || CanInstall()))
                    return i;
            return NOTHING;
        }
        const std::vector<SWord>& words = PAGES[m_page].words;
        for (size_t i = 0; i < words.size(); i++)
            if (words[i].rect.Contains(fX, fY))
                return static_cast<int>(i);
        return NOTHING;
    }

    void CSetupWindow::Hover(int iItem)
    {
        if (iItem == m_iHovered)
            return;
        m_iHovered = iItem;
        if (iItem != NOTHING)
            Sound(IDR_SOUND_HOVER);
        if (m_pDialog && m_pDialog->SetHovered(iItem >= DIALOG ? iItem - DIALOG : CMajorRpDialogPainter::NOTHING))
            m_dialogPicture = m_pDialog->Paint();
        Refresh();
    }

    void CSetupWindow::Click(int iItem)
    {
        if (iItem == NOTHING)
            return;
        Sound(IDR_SOUND_CLICK);
        if (iItem >= DIALOG)
        {
            const auto fnAnswer = std::move(m_fnAnswer);
            m_fnAnswer = {};
            m_pDialog.reset();
            m_iHovered = NOTHING;
            Refresh();
            if (fnAnswer)
                fnAnswer(iItem - DIALOG);
            return;
        }
        switch (m_page)
        {
            case PAGE_START:
                iItem == 0 ? Show(PAGE_FOLDERS) : Close();
                break;
            case PAGE_FOLDERS:
                PressFolderItem(iItem);
                break;
            case PAGE_READY:
                if (iItem == 0)
                {
                    // Started from here it still has the rights of an administrator, so its first start needs no second question
                    const std::wstring strExe = m_choice.strFolder + L"\\Launcher.exe";
                    ShellExecuteW(m_hWnd, L"open", strExe.c_str(), nullptr, m_choice.strFolder.c_str(), SW_SHOWNORMAL);
                }
                Close();
                break;
            case PAGE_REMOVE:
                iItem == 0 ? StartWork(true) : Close();
                break;
            case PAGE_REMOVED:
                Close();
                break;
            default:
                break;
        }
    }

    void CSetupWindow::PressFolderItem(int iItem)
    {
        switch (iItem)
        {
            case ITEM_INSTALL_FOLDER:
            case ITEM_GTA_FOLDER:
                PickFolder(iItem == ITEM_GTA_FOLDER);
                break;
            case ITEM_DESKTOP:
                m_choice.bDesktop = !m_choice.bDesktop;
                break;
            case ITEM_START_MENU:
                m_choice.bStartMenu = !m_choice.bStartMenu;
                break;
            case ITEM_BACK:
                Show(PAGE_START);
                break;
            case ITEM_GO:
                UpdateFolders();
                if (CanInstall())
                    StartWork(false);
                break;
        }
        Refresh();
    }

    void CSetupWindow::Close()
    {
        if (m_bWorking)
        {
            if (m_page == PAGE_BUSY && !m_pDialog)
                Ask("Stop?", L"Portland RP is not installed yet. Do you want to stop?", {"Stop", "Continue"},
                    [this](int iButton)
                    {
                        if (iButton == 0 && m_bWorking)
                        {
                            m_bQuitAfterWork = true;
                            m_progress.bCancel = true;
                        }
                    });
            return;
        }
        // Let the click be heard
        ShowWindow(m_hWnd, SW_HIDE);
        Sleep(250);
        DestroyWindow(m_hWnd);
    }

    void CSetupWindow::UpdateFolders()
    {
        const uint64_t ullNeeded = Install::GetNeededSpace(m_payload, m_choice);
        const uint64_t ullFree = Install::GetFreeDiskSpace(m_choice.strFolder);
        char           szSpace[128];
        const Install::EMap map = Install::GetMap(m_payload, m_choice.strFolder);
        snprintf(szSpace, sizeof(szSpace), "Needs %.1f GB, %.1f GB free%s", ullNeeded / 1073741824.0, ullFree / 1073741824.0,
                 map == Install::EMap::WORK_FOLDER ? ". The newest map comes from your work folder" : map == Install::EMap::INSTALLED ? ". The map stays as it is" : "");
        m_strSpace = szSpace;
        m_strProblem.clear();
        if (Install::IsWorkFolder(m_choice.strFolder))
            m_strProblem = "This is the work folder with the newest map. Choose another one.";
        else if (map == Install::EMap::MISSING)
            m_strProblem = "This installer is only for the client, there is no map in it.";
        else if (m_choice.strGta.empty())
            m_strProblem = "Portland RP needs GTA San Andreas on this computer.";
        else if (!Install::HasGta(m_choice.strGta))
            m_strProblem = "There is no GTA San Andreas in this folder.";
        else if (ullFree < ullNeeded)
            m_strProblem = "Not enough space. " + m_strSpace;
    }

    void CSetupWindow::PickFolder(bool bGta)
    {
        IFileOpenDialog* pDialog = nullptr;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, reinterpret_cast<void**>(&pDialog))))
            return;
        pDialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
        pDialog->SetTitle(bGta ? L"Where is GTA San Andreas (gta_sa.exe)?" : L"Where to install Portland RP?");
        std::wstring strPath;
        IShellItem*  pItem = nullptr;
        if (pDialog->Show(m_hWnd) == S_OK && pDialog->GetResult(&pItem) == S_OK)
        {
            PWSTR szPath = nullptr;
            if (pItem->GetDisplayName(SIGDN_FILESYSPATH, &szPath) == S_OK)
            {
                strPath = szPath;
                CoTaskMemFree(szPath);
            }
            pItem->Release();
        }
        pDialog->Release();
        if (strPath.empty())
            return;
        while (strPath.back() == L'\\')
            strPath.pop_back();
        if (bGta)
            m_choice.strGta = Install::GetRealGta(strPath);
        else
        {
            // Never straight into "D:\" or a folder with other things in it
            const bool bPortland = GetFileAttributesW((strPath + L"\\Launcher.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
            if (!bPortland && _wcsicmp(strPath.substr(strPath.rfind(L'\\') + 1).c_str(), L"Portland RP") != 0)
                strPath += L"\\Portland RP";
            m_choice.strFolder = strPath;
        }
        UpdateFolders();
        Refresh();
    }

    void CSetupWindow::StartWork(bool bRemove)
    {
        if (m_worker.joinable())
            m_worker.join();
        m_progress.iPermille = 0;
        m_progress.bCancel = false;
        m_progress.szStep = bRemove ? L"Your GTA San Andreas stays as it is" : L"Getting ready";
        m_bWorking = true;
        Show(bRemove ? PAGE_REMOVING : PAGE_BUSY);
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
        m_worker = std::thread(
            [this, bRemove]
            {
                CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                m_strResult = bRemove ? Install::Remove(m_strRemoveFolder, m_progress) : Install::Run(m_payload, m_choice, m_progress);
                CoUninitialize();
                PostMessageW(m_hWnd, WM_FINISHED, bRemove, 0);
            });
    }

    // ----------------------------------------------------------------------------------------------------------------

    LRESULT CALLBACK CSetupWindow::WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_NCCREATE)
        {
            CSetupWindow* pWindow = static_cast<CSetupWindow*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
            pWindow->m_hWnd = hWnd;
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pWindow));
        }
        CSetupWindow* pThis = reinterpret_cast<CSetupWindow*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
        return pThis ? pThis->HandleMessage(uMsg, wParam, lParam) : DefWindowProcW(hWnd, uMsg, wParam, lParam);
    }

    LRESULT CSetupWindow::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        switch (uMsg)
        {
            case WM_PAINT:
            {
                PAINTSTRUCT paint;
                HDC         hDC = BeginPaint(m_hWnd, &paint);
                Paint(hDC);
                EndPaint(m_hWnd, &paint);
                return 0;
            }
            case WM_ERASEBKGND:
                return 1;

            case WM_NCCALCSIZE:  // no frame
                return 0;
            case WM_NCACTIVATE:
                return TRUE;
            case WM_NCPAINT:
                return 0;

            case WM_TIMER:
                Animate();
                return 0;

            case WM_NCHITTEST:
            {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ScreenToClient(m_hWnd, &point);
                if (HitTest(point.x, point.y) != NOTHING)
                    return HTCLIENT;
                Hover(NOTHING);
                return HTCAPTION;  // everything else moves the window
            }
            case WM_NCLBUTTONDBLCLK:
            case WM_NCRBUTTONUP:
                return 0;

            case WM_MOUSEMOVE:
            {
                Hover(HitTest(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, m_hWnd, 0};
                TrackMouseEvent(&track);
                return 0;
            }
            case WM_MOUSELEAVE:
                Hover(NOTHING);
                return 0;
            case WM_LBUTTONUP:
                Click(HitTest(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
                return 0;
            case WM_SETCURSOR:
                SetCursor(LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(LOWORD(lParam) == HTCLIENT ? IDC_HAND : IDC_ARROW)));
                return TRUE;

            case WM_KEYDOWN:
                if (m_pDialog && (wParam == VK_RETURN || wParam == VK_ESCAPE))
                    Click(DIALOG + (wParam == VK_RETURN ? static_cast<int>(m_pDialog->GetContent().buttons.size()) - 1 : 0));
                else if (wParam == VK_ESCAPE)
                    m_page == PAGE_FOLDERS ? Show(PAGE_START) : Close();
                return 0;
            case WM_CLOSE:
                Close();
                return 0;

            case WM_FINISHED:
            {
                m_worker.join();
                m_bWorking = false;
                SetThreadExecutionState(ES_CONTINUOUS);
                m_pDialog.reset();
                const bool bRemove = wParam != 0;
                if (m_progress.iPermille == 1000)
                {
                    m_bRemoved = bRemove;
                    Show(bRemove ? PAGE_REMOVED : PAGE_READY);
                    if (m_strResult.empty())
                        Sound(IDR_SOUND_CLICK);
                    else
                        Ask("Almost done", m_strResult, {"OK"});  // a few files stayed
                }
                else if (m_strResult == L"-")
                    m_bQuitAfterWork ? Close() : Show(PAGE_FOLDERS);
                else
                {
                    Show(bRemove ? PAGE_REMOVE : PAGE_FOLDERS);
                    Ask(bRemove ? "Not removed" : "Not installed", m_strResult, {"OK"});
                }
                return 0;
            }

            case WM_DESTROY:
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(m_hWnd, uMsg, wParam, lParam);
    }

    void CSetupWindow::Run(const std::wstring& strStartError)
    {
        // Two thirds of the screen
        const int iScreenWidth = GetSystemMetrics(SM_CXSCREEN);
        const int iScreenHeight = GetSystemMetrics(SM_CYSCREEN);
        m_iWidth = std::clamp(std::min(iScreenWidth, iScreenHeight * 16 / 9) * 2 / 3, 1024, 2560);
        m_iWidth = m_iWidth / 16 * 16;
        m_iHeight = m_iWidth / 16 * 9;
        m_fScale = m_iWidth / 1920.0f;
        m_dwStart = GetTickCount();

        m_strFonts = MakeFontFolder();
        m_strFontsAnsi = ToUtf8(m_strFonts);
        if (!m_canvas.Create(m_iWidth, m_iHeight, m_strFontsAnsi, m_fScale))
            return;
        m_title = CMajorRpCanvas::MakeSticker("Choose folders", 92 * m_fScale, 900 * m_fScale, m_strFontsAnsi);
        m_choice.strFolder = Install::FindInstallFolder();
        m_choice.strGta = Install::FindGta();

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &CSetupWindow::WindowProc;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.hIcon = LoadIconW(windowClass.hInstance, MAKEINTRESOURCEW(IDI_SETUP));
        windowClass.lpszClassName = WINDOW_CLASS;
        RegisterClassExW(&windowClass);
        CreateWindowExW(WS_EX_APPWINDOW, WINDOW_CLASS, WINDOW_TITLE, WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, (iScreenWidth - m_iWidth) / 2,
                        (iScreenHeight - m_iHeight) / 2, m_iWidth, m_iHeight, nullptr, nullptr, windowClass.hInstance, this);
        if (!m_hWnd)
            return;
        Show(m_strRemoveFolder.empty() ? PAGE_START : PAGE_REMOVE);
        ShowWindow(m_hWnd, SW_SHOW);
        SetForegroundWindow(m_hWnd);
        SetTimer(m_hWnd, TIMER, TIMER_MS, nullptr);
        if (!strStartError.empty())
            Ask("Sorry", strStartError, {"Close"}, [this](int) { Close(); });

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (m_bRemoved)
            Install::RemoveSelf(m_strRemoveFolder);
    }
}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    // Only one at a time
    CreateMutexW(nullptr, FALSE, L"PortlandRpSetupMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (HWND hOther = FindWindowW(WINDOW_CLASS, nullptr))
            SetForegroundWindow(hOther);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR                    token = 0;
    Gdiplus::GdiplusStartup(&token, &input, nullptr);

    std::wstring strExe(32768, 0);
    strExe.resize(GetModuleFileNameW(nullptr, strExe.data(), static_cast<DWORD>(strExe.size())));
    const size_t       uiSlash = strExe.rfind(L'\\');
    const std::wstring strName = strExe.substr(uiSlash + 1);

    Payload::CReader payload;
    std::wstring     strRemoveFolder, strError;
    if (!payload.Open(strExe))
    {
        if (_wcsnicmp(strName.c_str(), L"Uninstall", 9) == 0)
            strRemoveFolder = strExe.substr(0, uiSlash);
        else
            strError = L"This installer file is not complete. Please download it again.";
    }
    {
        CSetupWindow window(payload, strRemoveFolder);
        window.Run(strError);
    }
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return 0;
}
