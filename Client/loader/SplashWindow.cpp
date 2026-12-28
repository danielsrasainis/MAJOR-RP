/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        Client/loader/SplashWindow.cpp
 *  PURPOSE:     This file implements the functionality to show a splash window
 *               before the game window appears. The splash window will be
 *               created and rendered on a separate thread to avoid blocking
                 the main thread.
 *
 *  Multi Theft Auto is available from https://multitheftauto.com/
 *
 *****************************************************************************/

#include "resource.h"
#include "majorrp_config.h"
#include <atomic>
#include <chrono>
#include <vector>

static UINT GetWindowDpi(HWND window);
static SIZE GetPrimaryMonitorSize();
static LONG ScaleToDpi(LONG value, UINT dpi);

using hrc = std::chrono::high_resolution_clock;

///////////////////////////////////////////////////////////////////////////
//
// Splash window logic.
//
///////////////////////////////////////////////////////////////////////////

// Portland RP: the splash is only the logo, without a card, text or loading bar, in the middle of the
// screen. It fades in and fades out again with the same effect; the game is launched when it is gone (Danex, 2026-12-28).
// The window needs per-pixel transparency, so it is drawn with UpdateLayeredWindow instead of WM_PAINT.
class Splash final
{
public:
    bool CreateSplashWindow(HINSTANCE instance);
    void DestroySplashWindow();

    bool CreateDeviceResources();
    void ReleaseDeviceResources();

    bool Update();
    void UpdateFade();
    void OnDestroy();

    void Show() const;
    void Hide() const;
    void BringToFront() const;

    bool HasFadedOut() const { return m_fadedOut; }

private:
    void Present(BYTE alpha) const;

    WNDCLASS m_windowClass{};
    HWND     m_window{};
    int      m_x{};
    int      m_y{};
    int      m_width{};
    int      m_height{};

    // Logo, premultiplied 32-bit colour, already scaled to the window size
    HBITMAP m_logoBitmap{};
    HGDIOBJ m_logoPrevious{};
    HDC     m_logoContext{};

    hrc::time_point   m_fadeStart{};
    std::atomic<bool> m_fadedOut{false};  // read by the main thread in WaitForSplashFade
};

static Splash g_splash{};

/**
 * @brief The window procedure for the splash window.
 */
static long CALLBACK HandleSplashWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_ERASEBKGND)
        return 1;

    if (message == WM_DESTROY)
    {
        g_splash.OnDestroy();
        return 0;
    }

    return DefWindowProc(window, message, wParam, lParam);
}

/**
 * @brief Creates the splash window.
 * @param instance The instance handle of the loader DLL.
 * @return true if the window was created successfully, false otherwise.
 */
bool Splash::CreateSplashWindow(HINSTANCE instance)
{
    if (m_window != nullptr)
        return false;

    WNDCLASS windowClass{};
    windowClass.lpfnWndProc = &HandleSplashWindowMessage;
    windowClass.style = 0;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    windowClass.hIcon = LoadIconA(GetModuleHandle(nullptr), MAKEINTRESOURCE(110));  // IDI_ICON1 from Launcher
    windowClass.lpszClassName = TEXT("SplashWindow");

    if (!RegisterClass(&windowClass))
    {
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return false;
    }

    // WS_EX_LAYERED for the transparent logo, WS_EX_TRANSPARENT so the invisible window never blocks a mouse click
    HWND window = CreateWindowExA(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT, windowClass.lpszClassName, "Portland RP", WS_POPUP, CW_USEDEFAULT,
                                  CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL, instance, NULL);

    if (window == nullptr)
    {
        UnregisterClass(windowClass.lpszClassName, windowClass.hInstance);
        return false;
    }

    // Same shape as splash.bmp (1080x713)
    SIZE monitorSize = GetPrimaryMonitorSize();
    UINT dpi = GetWindowDpi(window);
    m_width = ScaleToDpi(640, dpi);
    m_height = MulDiv(m_width, 713, 1080);
    m_x = (monitorSize.cx - m_width) / 2;
    m_y = (monitorSize.cy - m_height) / 2;

    // Nothing is visible until the first UpdateLayeredWindow call. Showing the window here keeps the loader in the
    // foreground, so Windows lets the game window come to the front later.
    ShowWindow(window, SW_SHOW);

    m_windowClass = windowClass;
    m_window = window;
    return true;
}

/**
 * @brief Destroys the splash window and unregisters its window class.
 */
void Splash::DestroySplashWindow()
{
    ReleaseDeviceResources();

    if (m_window != nullptr)
    {
        DestroyWindow(m_window);
        m_window = {};
    }

    if (m_windowClass.hInstance != nullptr)
    {
        UnregisterClass(m_windowClass.lpszClassName, m_windowClass.hInstance);
        m_windowClass = {};
    }
}

/**
 * @brief Loads the logo and scales it to the window size.
 */
bool Splash::CreateDeviceResources()
{
    if (!m_window)
        return false;

    ReleaseDeviceResources();

    // LR_CREATEDIBSECTION keeps the alpha channel of the 32-bit bitmap
    HBITMAP resource =
        static_cast<HBITMAP>(LoadImageA(m_windowClass.hInstance, MAKEINTRESOURCEA(IDB_BITMAP1), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION | LR_DEFAULTCOLOR));
    if (resource == nullptr)
        return false;

    HDC screen = GetDC(nullptr);
    if (screen == nullptr)
    {
        DeleteObject(resource);
        return false;
    }

    bool success = false;

    do
    {
        BITMAP source{};
        if (!GetObject(resource, sizeof(source), &source) || source.bmBitsPixel != 32)
            break;

        const int sourceWidth = source.bmWidth;
        const int sourceHeight = source.bmHeight;

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = sourceWidth;
        info.bmiHeader.biHeight = -sourceHeight;  // top-down
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        std::vector<BYTE> pixels(static_cast<size_t>(sourceWidth) * sourceHeight * 4);
        if (GetDIBits(screen, resource, 0, sourceHeight, pixels.data(), &info, DIB_RGB_COLORS) != sourceHeight)
            break;

        void* target = nullptr;
        info.bmiHeader.biWidth = m_width;
        info.bmiHeader.biHeight = -m_height;
        m_logoBitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &target, nullptr, 0);
        if (m_logoBitmap == nullptr || target == nullptr)
            break;

        // Scaled by hand because StretchBlt loses the alpha channel: 2x2 bilinear samples per pixel. The colours are
        // premultiplied, so averaging them doesn't put a dark or light line around the logo.
        BYTE* out = static_cast<BYTE*>(target);
        for (int y = 0; y < m_height; ++y)
        {
            for (int x = 0; x < m_width; ++x, out += 4)
            {
                float sum[4]{};
                for (int sample = 0; sample < 4; ++sample)
                {
                    const float sx = std::max(0.0f, (x + 0.25f + 0.5f * (sample & 1)) * sourceWidth / m_width - 0.5f);
                    const float sy = std::max(0.0f, (y + 0.25f + 0.5f * (sample >> 1)) * sourceHeight / m_height - 0.5f);
                    const int   x0 = std::min(static_cast<int>(sx), sourceWidth - 1);
                    const int   y0 = std::min(static_cast<int>(sy), sourceHeight - 1);
                    const int   x1 = std::min(x0 + 1, sourceWidth - 1);
                    const int   y1 = std::min(y0 + 1, sourceHeight - 1);
                    const float fx = sx - x0;
                    const float fy = sy - y0;
                    const BYTE* p00 = &pixels[(static_cast<size_t>(y0) * sourceWidth + x0) * 4];
                    const BYTE* p10 = &pixels[(static_cast<size_t>(y0) * sourceWidth + x1) * 4];
                    const BYTE* p01 = &pixels[(static_cast<size_t>(y1) * sourceWidth + x0) * 4];
                    const BYTE* p11 = &pixels[(static_cast<size_t>(y1) * sourceWidth + x1) * 4];
                    for (int c = 0; c < 4; ++c)
                        sum[c] += (p00[c] * (1 - fx) + p10[c] * fx) * (1 - fy) + (p01[c] * (1 - fx) + p11[c] * fx) * fy;
                }
                for (int c = 0; c < 4; ++c)
                    out[c] = static_cast<BYTE>(sum[c] * 0.25f + 0.5f);
            }
        }

        m_logoContext = CreateCompatibleDC(screen);
        if (m_logoContext == nullptr)
            break;

        m_logoPrevious = SelectObject(m_logoContext, m_logoBitmap);
        success = true;
    } while (false);

    ReleaseDC(nullptr, screen);
    DeleteObject(resource);

    if (!success)
        ReleaseDeviceResources();

    m_fadeStart = hrc::now();  // the fade starts when the logo is ready to be drawn
    return success;
}

/**
 * @brief Releases the logo.
 */
void Splash::ReleaseDeviceResources()
{
    if (m_logoContext)
    {
        if (m_logoPrevious)
            SelectObject(m_logoContext, m_logoPrevious);
        DeleteDC(m_logoContext);
        m_logoContext = {};
        m_logoPrevious = {};
    }

    if (m_logoBitmap)
    {
        DeleteObject(m_logoBitmap);
        m_logoBitmap = {};
    }
}

/**
 * @brief Polls the splash window message queue and updates the logo fade.
 */
bool Splash::Update()
{
    if (!m_window)
        return false;

    MSG msg{};

    while (PeekMessage(&msg, m_window, 0, 0, PM_NOREMOVE))
    {
        if (msg.message == WM_QUIT)
            return false;

        if (GetMessage(&msg, m_window, 0, 0))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    UpdateFade();
    return true;
}

/**
 * @brief Called when the splash window is destroyed.
 */
void Splash::OnDestroy()
{
    m_window = {};
}

/**
 * @brief Draws the logo.
 * @param alpha Opacity of the whole logo.
 */
void Splash::Present(BYTE alpha) const
{
    POINT         position{m_x, m_y};
    SIZE          size{m_width, m_height};
    POINT         origin{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA};
    UpdateLayeredWindow(m_window, nullptr, &position, &size, m_logoContext, &origin, 0, &blend, ULW_ALPHA);
}

/**
 * @brief Fades the logo in and, with the same speed and curve mirrored, out again.
 *        Afterwards the window stays open but invisible until the game window is there (see ShowWindow above).
 */
void Splash::UpdateFade()
{
    if (m_fadedOut || !m_window)
        return;

    const float elapsed = static_cast<float>(std::chrono::duration_cast<std::chrono::milliseconds>(hrc::now() - m_fadeStart).count());

    // 0 -> 1 while it appears, 1 -> 0 while it disappears
    const float t = std::max(0.0f, std::min(elapsed, 2.0f * MAJORRP_SPLASH_FADE_MS - elapsed) / MAJORRP_SPLASH_FADE_MS);
    Present(static_cast<BYTE>(255 * t * t * (3 - 2 * t) + 0.5f));

    if (elapsed >= 2.0f * MAJORRP_SPLASH_FADE_MS)
        m_fadedOut = true;
}

/**
 * @brief Shows the splash window.
 */
void Splash::Show() const
{
    if (m_window)
    {
        ShowWindow(m_window, SW_SHOW);
    }
}

/**
 * @brief Hides the splash window.
 */
void Splash::Hide() const
{
    if (m_window)
    {
        ShowWindow(m_window, SW_HIDE);
    }
}

/**
 * @brief Brings the splash window to the front.
 */
void Splash::BringToFront() const
{
    if (m_window)
    {
        SetForegroundWindow(m_window);
        SetWindowPos(m_window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    }
}

///////////////////////////////////////////////////////////////////////////
//
// Splash thread logic.
//
///////////////////////////////////////////////////////////////////////////

class SplashThread final
{
public:
    void Create(HINSTANCE instance);
    void Destroy();

    bool Exists() const { return m_thread != nullptr; }
    bool ShouldExit() const { return m_exitEvent == nullptr || WaitForSingleObject(m_exitEvent, 0) == WAIT_OBJECT_0; }

    void Run(HINSTANCE instance);
    void PostRun();

private:
    HANDLE m_thread{};
    HANDLE m_exitEvent{};
};

static SplashThread g_splashThread{};

/**
 * @brief The entry point for the splash window thread.
 */
static DWORD WINAPI RunSplashThread(LPVOID instance)
{
    g_splashThread.Run(static_cast<HINSTANCE>(instance));
    g_splashThread.PostRun();
    return 0;
}

/**
 * @brief Creates the splash window thread.
 * @param instance The instance handle of the loader DLL.
 */
void SplashThread::Create(HINSTANCE instance)
{
    if (m_thread != nullptr)
        return;

    HANDLE exitEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    if (exitEvent == nullptr)
        return;

    HANDLE thread = CreateThread(nullptr, 0, RunSplashThread, instance, 0, nullptr);

    if (thread == nullptr)
    {
        CloseHandle(exitEvent);
        return;
    }

    m_thread = thread;
    m_exitEvent = exitEvent;
}

/**
 * @brief Destroys the splash window thread and the splash window, if it still exists.
 */
void SplashThread::Destroy()
{
    if (m_thread)
    {
        SetEvent(m_exitEvent);
        WaitForSingleObject(m_thread, 3000);
        CloseHandle(m_thread);
        m_thread = {};
    }

    if (m_exitEvent)
    {
        CloseHandle(m_exitEvent);
        m_exitEvent = {};
    }

    g_splash.DestroySplashWindow();
}

/**
 * @brief The main loop of the splash window thread.
 * @param instance The instance handle of the loader DLL.
 */
void SplashThread::Run(HINSTANCE instance)
{
    if (!g_splash.CreateSplashWindow(instance))
        return;

    if (!g_splash.CreateDeviceResources())
    {
        g_splash.DestroySplashWindow();
        return;
    }

    MSG msg{};

    while (true)
    {
        if (g_splashThread.ShouldExit())
            break;

        if (!g_splash.Update())
            break;

        Sleep(10);
    }

    g_splash.DestroySplashWindow();
}

/**
 * @brief Cleans up the splash window thread on thread exit.
 */
void SplashThread::PostRun()
{
    if (m_exitEvent)
    {
        CloseHandle(m_exitEvent);
        m_exitEvent = {};
    }

    if (m_thread)
    {
        CloseHandle(m_thread);
        m_thread = {};
    }
}

///////////////////////////////////////////////////////////////////////////
//
// Splash interface functions.
//
///////////////////////////////////////////////////////////////////////////

void ShowSplash(HINSTANCE instance)
{
    // The logo is shown once per start. The loader calls this several times "to make sure it is showing".
    static bool shown = false;

    if (g_splashThread.Exists())
    {
        g_splash.BringToFront();
    }
    else if (!shown)
    {
        shown = true;

        // The first call comes with the instance of the launcher .exe, but the logo is a resource of this .dll
        HMODULE module = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&g_splashThread), &module))
            instance = module;
        g_splashThread.Create(instance);
    }
}

/**
 * @brief Waits until the logo has faded out, so the game starts after it.
 *        Returns right away if there is no logo (a dialog closed it, or it could not be created).
 */
void WaitForSplashFade()
{
    // The limit is only a safety net: the game must start even if the splash thread hangs
    const hrc::time_point giveUp = hrc::now() + std::chrono::milliseconds(2 * MAJORRP_SPLASH_FADE_MS + 1000);

    while (g_splashThread.Exists() && !g_splash.HasFadedOut() && hrc::now() < giveUp)
        Sleep(10);
}

void HideSplash()
{
    g_splashThread.Destroy();
    g_splash.DestroySplashWindow();
}

void SuspendSplash()
{
    g_splash.Hide();
}

void ResumeSplash()
{
    g_splash.Show();
}

///////////////////////////////////////////////////////////////////////////
//
// Utility functions.
//
///////////////////////////////////////////////////////////////////////////

/**
 * @brief Returns the dots per inch (dpi) value for the specified window.
 */
static UINT GetWindowDpi(HWND window)
{
    // Minimum version: Windows 10, version 1607
    using GetDpiForWindow_t = UINT(WINAPI*)(HWND);

    static GetDpiForWindow_t Win32GetDpiForWindow = ([] {
        HMODULE user32 = LoadLibrary("user32");
        return user32 ? reinterpret_cast<GetDpiForWindow_t>(static_cast<void*>(GetProcAddress(user32, "GetDpiForWindow"))) : nullptr;
    })();

    if (Win32GetDpiForWindow)
        return Win32GetDpiForWindow(window);

    HDC  screenDC = GetDC(NULL);
    auto x = static_cast<UINT>(GetDeviceCaps(screenDC, LOGPIXELSX));
    ReleaseDC(NULL, screenDC);
    return x;
}

/**
 * @brief Returns the width and height of the primary monitor.
 */
static SIZE GetPrimaryMonitorSize()
{
    POINT    zero{};
    HMONITOR primaryMonitor = MonitorFromPoint(zero, MONITOR_DEFAULTTOPRIMARY);

    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    GetMonitorInfo(primaryMonitor, &monitorInfo);

    // Portland RP: the whole monitor, not the area without the taskbar, so the logo is exactly in the middle
    const RECT& area = monitorInfo.rcMonitor;
    return {area.right - area.left, area.bottom - area.top};
}

/**
 * @brief Scales the value from the default screen dpi (96) to the provided dpi.
 */
static LONG ScaleToDpi(LONG value, UINT dpi)
{
    return static_cast<LONG>(ceil(value * static_cast<float>(dpi) / USER_DEFAULT_SCREEN_DPI));
}
