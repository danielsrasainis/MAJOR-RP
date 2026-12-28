/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpMenuScene.cpp
 *  PURPOSE:     Living main menu: the menu picture itself is the menu and the
 *               helicopter's searchlight points at the selected word
 *
 *  Why not GUI elements: the light cone, additive glows and the rotating helicopter can't be made from CEGUI
 *  images. Everything is drawn into one texture, which the menu shows as its background picture. That way
 *  windows (Settings, message boxes) and the menu fade keep working as before.
 *
 *  Design approved by Danex 2026-12-28 (PortlandRP_menu_demo.html). The numbers below come from that demo.
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpMenuScene.h"
#include "CMajorRpSettingsView.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <d3d9.h>
#include <d3dx9.h>
#include <mmsystem.h>

namespace
{
    constexpr float HALF_TURN = 3.14159265f;
    constexpr DWORD VERTEX_FORMAT = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2;
    constexpr float QUIT_FADE_SECONDS = 1.1f;

    struct SWord
    {
        const char* szFile;
        float       x, y, w, h;  // where the picture sits at full size
        float       fAnchorX;    // the word grows around this point on the baseline
    };

    constexpr float BASELINE = 948;

    enum
    {
        WORD_PLAY,
        WORD_CONTINUE,
        WORD_CONNECTING,
        WORD_ENTERING,
        WORD_SETTINGS,
        WORD_QUIT,
    };

    const SWord WORDS[] = {
        {"play", 732, 696, 506, 316, 975},     {"continue", 743, 810, 460, 178, 968},   {"connecting", 668, 797, 624, 196, 975},
        {"entering", 724, 794, 512, 200, 975}, {"settings", 1198, 813, 436, 174, 1412}, {"quit", 1635, 815, 244, 172, 1752},
    };

    // Disconnect screens, same order as SMajorRpEndScreen::EType
    struct SEndScreenStyle
    {
        const char* szTitle;
        float       x, y, w, h;                   // title picture
        float       fBeamX, fBeamY, fBeamRadius;  // where the searchlight points
        float       fNight;                       // how dark the city is, 1 = like the normal menu
        int         iButtons[2];                  // index into BUTTONS
    };

    struct SButton
    {
        const char*                szFile;
        float                      w;
        CMajorRpMenuScene::EButton action;
    };

    const SButton BUTTONS[] = {
        {"reconnect", 209, CMajorRpMenuScene::EButton::RECONNECT}, {"try_now", 179, CMajorRpMenuScene::EButton::RECONNECT},
        {"appeal", 314, CMajorRpMenuScene::EButton::DISCORD},      {"get_update", 295, CMajorRpMenuScene::EButton::DISCORD},
        {"main_menu", 215, CMajorRpMenuScene::EButton::MAIN_MENU}, {"quit", 125, CMajorRpMenuScene::EButton::QUIT},
    };
    constexpr float BUTTON_HEIGHT = 72;

    const SEndScreenStyle END_SCREENS[] = {
        {"banned", 994, 382, 647, 243, 1310, 520, 420, 1.93f, {2, 5}},  {"kicked", 1027, 384, 581, 241, 1310, 520, 420, 1, {0, 4}},
        {"offline", 865, 432, 901, 188, 1310, 560, 480, 2.44f, {1, 4}}, {"lost", 849, 441, 937, 179, 1310, 560, 480, 1.2f, {0, 4}},
        {"update", 873, 434, 884, 186, 1310, 560, 480, 1, {3, 5}},      {"disconnected", 857, 418, 917, 204, 1310, 560, 480, 1, {0, 4}},
    };

    constexpr int   PANEL_WIDTH = 950;
    constexpr int   PANEL_MAX_HEIGHT = 262;
    constexpr float PANEL_X = 830;
    constexpr float PANEL_Y = 640;
    constexpr float BUTTONS_Y = 910;
    constexpr float END_RIGHT = 1800;
    constexpr float END_BOTTOM = 995;

    // The words with their shadows span this area; it has to stay inside the visible part of the picture
    constexpr float WORDS_LEFT = 745;
    constexpr float WORDS_RIGHT = 1862;
    constexpr float WORDS_BOTTOM = 1030;  // including the status text below PLAY

    float Clamp01(float f)
    {
        return std::min(1.0f, std::max(0.0f, f));
    }

    // Moves a value towards its target, independent of the frame rate
    float Approach(float fValue, float fTarget, float fSeconds, float fSpeed)
    {
        return fValue + (fTarget - fValue) * (1 - std::exp(-fSeconds * fSpeed));
    }

    unsigned long Color(unsigned long rgb, float fAlpha)
    {
        return (static_cast<unsigned long>(Clamp01(fAlpha) * 255 + 0.5f) << 24) | (rgb & 0xFFFFFF);
    }

    // Same factor on all four channels: opacity for premultiplied pictures, brightness for light
    unsigned long Grey(float f)
    {
        const unsigned long c = static_cast<unsigned long>(Clamp01(f) * 255 + 0.5f);
        return (c << 24) | (c << 16) | (c << 8) | c;
    }

    unsigned long Scale(float r, float g, float b, float f)
    {
        f = Clamp01(f);
        return 0xFF000000 | (static_cast<unsigned long>(r * f) << 16) | (static_cast<unsigned long>(g * f) << 8) | static_cast<unsigned long>(b * f);
    }

    std::vector<char> ReadFile(const std::string& strPath)
    {
        // The install path can hold any character, so go through UTF-16
        const int            iLength = MultiByteToWideChar(CP_UTF8, 0, strPath.c_str(), -1, nullptr, 0);
        std::vector<wchar_t> path(iLength + 1);
        MultiByteToWideChar(CP_UTF8, 0, strPath.c_str(), -1, path.data(), iLength);
        std::vector<char> data;
        HANDLE            hFile = CreateFileW(path.data(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return data;
        const DWORD dwSize = GetFileSize(hFile, nullptr);
        DWORD       dwRead = 0;
        if (dwSize != INVALID_FILE_SIZE)
        {
            data.resize(dwSize);
            if (dwSize && !::ReadFile(hFile, data.data(), dwSize, &dwRead, nullptr))
                dwRead = 0;
            data.resize(dwRead);
        }
        CloseHandle(hFile);
        return data;
    }
}  // namespace

CMajorRpMenuScene::CMajorRpMenuScene(std::string strImageDir, std::string strSoundDir)
    : m_strImageDir(std::move(strImageDir)), m_strSoundDir(std::move(strSoundDir)), m_startTime(std::chrono::steady_clock::now())
{
}

CMajorRpMenuScene::~CMajorRpMenuScene()
{
    if (!m_sound.empty())
        PlaySoundW(nullptr, nullptr, 0);  // Windows must stop reading m_sound before it is freed
    for (IDirect3DTexture9* pTexture : m_textures)
        if (pTexture)
            pTexture->Release();
    if (m_pPanel)
        m_pPanel->Release();
}

bool CMajorRpMenuScene::LoadTextures(IDirect3DDevice9* pDevice)
{
    static_assert(TEX_TITLES == TEX_WORDS + 2 * std::size(WORDS));
    static_assert(TEX_BUTTONS == TEX_TITLES + std::size(END_SCREENS) && std::size(END_SCREENS) == SMajorRpEndScreen::NONE);
    static_assert(TEX_COUNT == TEX_BUTTONS + 2 * std::size(BUTTONS));

    std::array<std::string, TEX_COUNT> files{"scene.jpg", "night.png", "windows.png", "helicopter.png", "glow.png", "disc.png", "beam.png"};
    for (size_t i = 0; i < std::size(WORDS); i++)
    {
        files[TEX_WORDS + i * 2] = std::string("word_") + WORDS[i].szFile + ".png";
        files[TEX_WORDS + i * 2 + 1] = std::string("word_") + WORDS[i].szFile + "_lit.png";
    }

    for (size_t i = 0; i < std::size(END_SCREENS); i++)
        files[TEX_TITLES + i] = std::string("title_") + END_SCREENS[i].szTitle + ".png";
    for (size_t i = 0; i < std::size(BUTTONS); i++)
    {
        files[TEX_BUTTONS + i * 2] = std::string("button_") + BUTTONS[i].szFile + ".png";
        files[TEX_BUTTONS + i * 2 + 1] = std::string("button_") + BUTTONS[i].szFile + "_hover.png";
    }

    for (int i = 0; i < TEX_COUNT; i++)
    {
        if (m_textures[i])
            continue;
        const std::vector<char> data = ReadFile(m_strImageDir + files[i]);
        // Managed pool: Direct3D restores these by itself after a device reset (alt-tab, resolution change)
        if (data.empty() || FAILED(D3DXCreateTextureFromFileInMemoryEx(pDevice, data.data(), static_cast<UINT>(data.size()), D3DX_DEFAULT_NONPOW2,
                                                                       D3DX_DEFAULT_NONPOW2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_FILTER_NONE,
                                                                       D3DX_FILTER_NONE, 0, nullptr, nullptr, &m_textures[i])))
        {
            m_textures[i] = nullptr;
            return false;
        }
    }
    return true;
}

void CMajorRpMenuScene::SetVisibleArea(float fLeft, float fTop, float fRight, float fBottom)
{
    (void)fTop;
    m_fShiftX = std::min(0.0f, fRight - WORDS_RIGHT);
    m_fShiftX = std::max(m_fShiftX, fLeft - WORDS_LEFT);  // very narrow screens: at least PLAY stays whole
    m_fShiftY = std::min(0.0f, fBottom - WORDS_BOTTOM);
    m_fEndShiftX = std::max(std::min(0.0f, fRight - END_RIGHT), fLeft - PANEL_X + 10);
    m_fEndShiftY = std::min(0.0f, fBottom - END_BOTTOM);
}

void CMajorRpMenuScene::SetState(bool bInGame, EConnectState connectState, int iHovered)
{
    m_bInGame = bInGame;
    m_connectState = connectState;
    m_iHoveredButton = iHovered;
    if (IsEndScreenVisible())
        return;
    m_bLightOn = m_connectState != EConnectState::NONE || m_bQuitting || iHovered >= 0;
    if (m_connectState != EConnectState::NONE)
        m_iSelected = 0;
    else if (iHovered >= 0 && iHovered < 3 && !m_bQuitting)
        m_iSelected = iHovered;
}

int CMajorRpMenuScene::GetWord(int iItem) const
{
    if (iItem == 1)
        return WORD_SETTINGS;
    if (iItem == 2)
        return WORD_QUIT;
    if (m_connectState == EConnectState::CONNECTING)
        return WORD_CONNECTING;
    if (m_connectState == EConnectState::ENTERING)
        return WORD_ENTERING;
    return m_bInGame ? WORD_CONTINUE : WORD_PLAY;
}

int CMajorRpMenuScene::HitTest(float fX, float fY) const
{
    if (m_bQuitting || IsSettingsOpen())
        return -1;

    if (IsEndScreenVisible())
    {
        for (int i = 0; i < 2; i++)
        {
            float x, y, w, h;
            GetButtonRect(i, x, y, w, h);
            if (fX > x && fX < x + w && fY > y && fY < y + h)
                return i;
        }
        return -1;
    }

    // Words first: on narrow screens they can lie over the car. The pictures have about 25 px of glow around them.
    const int iItems = m_connectState == EConnectState::NONE ? 3 : 1;
    for (int i = 0; i < iItems; i++)
    {
        const SWord& word = WORDS[GetWord(i)];
        const float  x = word.x + m_fShiftX;
        const float  y = word.y + m_fShiftY;
        if (fX > x + 22 && fX < x + word.w - 22 && fY > y + 25 && fY < y + word.h - 25)
            return i;
    }
    if (iItems == 1)
        return -1;

    if (fY > 800 && fX < 760)
        return 0;  // car
    if (fY > 150 && fY < 690 && fX > 880 && fX < 1180)
        return 1;  // skyscraper
    if (fY > 320 && fY < 700 && fX > 1480)
        return 2;  // bridge
    return -1;
}

void CMajorRpMenuScene::GetStatusPosition(float& fX, float& fY) const
{
    fX = WORDS[WORD_PLAY].fAnchorX + m_fShiftX;
    fY = BASELINE + 62 + m_fShiftY;
}

void CMajorRpMenuScene::ShowEndScreen(const SMajorRpEndScreen& screen, const std::string& strFontDir)
{
    m_endScreen = screen;
    m_strFontDir = strFontDir;
    m_endScreenTime = std::chrono::steady_clock::now();
    m_bPanelDirty = true;  // made on the next Render, which has the device
    m_iHoveredButton = -1;
}

void CMajorRpMenuScene::CloseEndScreen()
{
    m_endScreen = SMajorRpEndScreen();
    m_iSelected = 0;
}

CMajorRpMenuScene::EButton CMajorRpMenuScene::GetButton(int iItem) const
{
    if (!IsEndScreenVisible() || iItem < 0 || iItem > 1)
        return EButton::NONE;
    return BUTTONS[END_SCREENS[m_endScreen.type].iButtons[iItem]].action;
}

void CMajorRpMenuScene::GetButtonRect(int iItem, float& x, float& y, float& w, float& h) const
{
    // Both buttons side by side, centred under the panel
    constexpr float        GAP = 12;
    const SEndScreenStyle& style = END_SCREENS[m_endScreen.type];
    const float            fFirst = BUTTONS[style.iButtons[0]].w;
    const float            fSecond = BUTTONS[style.iButtons[1]].w;
    x = PANEL_X + PANEL_WIDTH / 2.0f - (fFirst + GAP + fSecond) / 2 + (iItem ? fFirst + GAP : 0) + m_fEndShiftX;
    y = BUTTONS_Y + m_fEndShiftY;
    w = iItem ? fSecond : fFirst;
    h = BUTTON_HEIGHT;
}

// Writes the text into a picture once, with Windows' own text drawing: names and reasons can hold any letters, and an
// ID3DXFont would have to be released and restored around every device reset.
bool CMajorRpMenuScene::CreatePanel()
{
    m_bPanelDirty = false;
    if (m_pPanel)
    {
        m_pPanel->Release();
        m_pPanel = nullptr;
    }

    const auto toWide = [](const std::string& str)
    {
        std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), wide.data(), static_cast<int>(wide.size()));
        return wide;
    };
    const std::wstring fontFiles[] = {toWide(m_strFontDir + "PRP-Roboto-Regular.ttf"), toWide(m_strFontDir + "PRP-Roboto-Medium.ttf")};
    for (const std::wstring& strFile : fontFiles)
        AddFontResourceExW(strFile.c_str(), FR_PRIVATE, nullptr);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = PANEL_WIDTH;
    info.bmiHeader.biHeight = -PANEL_MAX_HEIGHT;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void*   pBits = nullptr;
    HDC     hDC = CreateCompatibleDC(nullptr);
    HBITMAP hBitmap = CreateDIBSection(hDC, &info, DIB_RGB_COLORS, &pBits, nullptr, 0);
    bool    bOk = hDC && hBitmap && pBits;
    if (bOk)
    {
        const auto makeFont = [](int iSize, int iWeight, const wchar_t* szFace)
        {
            return CreateFontW(-iSize, 0, 0, 0, iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, szFace);
        };
        HFONT   hLead = makeFont(30, FW_MEDIUM, L"PRP Roboto Medium");
        HFONT   hName = makeFont(26, FW_NORMAL, L"PRP Roboto");
        HFONT   hValue = makeFont(26, FW_MEDIUM, L"PRP Roboto Medium");
        HGDIOBJ hOldBitmap = SelectObject(hDC, hBitmap);
        HGDIOBJ hOldFont = SelectObject(hDC, hLead);

        RECT   all{0, 0, PANEL_WIDTH, PANEL_MAX_HEIGHT};
        HBRUSH hBrush = CreateSolidBrush(RGB(18, 13, 10));
        FillRect(hDC, &all, hBrush);
        DeleteObject(hBrush);
        SetBkMode(hDC, TRANSPARENT);

        // Returns the height of the text. DT_NOPREFIX: a player's "&" is a letter, not an underline
        const auto write = [&](const std::string& str, HFONT hFont, COLORREF color, int x, int y, int iWidth)
        {
            const std::wstring strText = toWide(str);
            const UINT         uiFormat = DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL;
            RECT               rect{x, y, x + iWidth, y};
            SelectObject(hDC, hFont);
            SetTextColor(hDC, color);
            DrawTextW(hDC, strText.c_str(), static_cast<int>(strText.size()), &rect, uiFormat | DT_CALCRECT);
            const int iHeight = rect.bottom - rect.top;
            rect = RECT{x, y, x + iWidth, std::min(y + iHeight, PANEL_MAX_HEIGHT - 16)};
            DrawTextW(hDC, strText.c_str(), static_cast<int>(strText.size()), &rect, uiFormat | DT_END_ELLIPSIS);
            return iHeight;
        };

        int y = 28;
        y += write(m_endScreen.strLead, hLead, RGB(239, 230, 218), 40, y, PANEL_WIDTH - 80) + 14;
        for (const auto& [strName, strValue] : m_endScreen.rows)
        {
            if (y > PANEL_MAX_HEIGHT - 44)
                break;
            write(strName, hName, RGB(169, 154, 138), 40, y, 180);
            y += write(strValue, hValue, RGB(239, 230, 218), 230, y, PANEL_WIDTH - 270) + 10;
        }
        m_iPanelHeight = std::min(y + 18, PANEL_MAX_HEIGHT);
        GdiFlush();

        SelectObject(hDC, hOldFont);
        SelectObject(hDC, hOldBitmap);
        DeleteObject(hLead);
        DeleteObject(hName);
        DeleteObject(hValue);

        bOk = SUCCEEDED(m_pDevice->CreateTexture(PANEL_WIDTH, PANEL_MAX_HEIGHT, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_pPanel, nullptr));
        D3DLOCKED_RECT locked{};
        if (bOk && SUCCEEDED(m_pPanel->LockRect(0, &locked, nullptr, 0)))
        {
            // GDI leaves the alpha channel empty: the box is almost solid, everything below it is transparent
            for (int iRow = 0; iRow < PANEL_MAX_HEIGHT; iRow++)
            {
                const DWORD* pSource = static_cast<const DWORD*>(pBits) + iRow * PANEL_WIDTH;
                DWORD*       pTarget = reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + iRow * locked.Pitch);
                const DWORD  dwAlpha = iRow < m_iPanelHeight ? 0xF2000000 : 0;
                for (int x = 0; x < PANEL_WIDTH; x++)
                    pTarget[x] = dwAlpha | (pSource[x] & 0xFFFFFF);
            }
            m_pPanel->UnlockRect(0);
        }
    }
    if (hBitmap)
        DeleteObject(hBitmap);
    if (hDC)
        DeleteDC(hDC);
    for (const std::wstring& strFile : fontFiles)
        RemoveFontResourceExW(strFile.c_str(), FR_PRIVATE, nullptr);
    return bOk;
}

void CMajorRpMenuScene::DrawEndScreen()
{
    if (m_bPanelDirty)
        CreatePanel();

    const SEndScreenStyle& style = END_SCREENS[m_endScreen.type];
    const float            fAge = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_endScreenTime).count();
    const float            t = Clamp01(fAge / 0.3f);
    const float            fEased = 1 - (1 - t) * (1 - t);

    // Police lights on the helicopter and the water: two red flashes, two blue ones
    if (m_endScreen.type == SMajorRpEndScreen::BANNED && !m_bQuitting)
    {
        const float q = std::fmod(m_fTime * 1.4f, 1.0f);
        SetBlend(BLEND_ADD);
        if (q < 0.12f || (q > 0.2f && q < 0.32f))
        {
            Glow(560, 1040, 620, 0xFF1414, 0.55f);
            Glow(1392 + m_fHeliX, 262 + m_fHeliY, 240, 0xFF1E1E, 0.9f);
        }
        else if ((q > 0.5f && q < 0.62f) || (q > 0.7f && q < 0.82f))
        {
            Glow(1250, 1060, 700, 0x1E46FF, 0.55f);
            Glow(1440 + m_fHeliX, 262 + m_fHeliY, 240, 0x325AFF, 0.9f);
        }
    }

    // The title drops onto the picture: a bit too big at first
    const float fScale = 1 + 0.18f * (1 - fEased);
    const float w = style.w * fScale;
    const float h = style.h * fScale;
    SetBlend(BLEND_PREMULTIPLIED);
    Quad(static_cast<ETexture>(TEX_TITLES + m_endScreen.type), style.x + m_fEndShiftX - (w - style.w) / 2, style.y + m_fEndShiftY - (h - style.h) / 2, w, h,
         Grey(fEased));

    if (m_pPanel)
    {
        SetBlend(BLEND_ALPHA);
        const float   x = PANEL_X + m_fEndShiftX - 0.5f;
        const float   y = PANEL_Y + m_fEndShiftY - 0.5f;
        const DWORD   color = Color(0xFFFFFF, fEased);
        const SVertex vertices[] = {{x, y, 0, 1, color, 0, 0, 0, 0},
                                    {x + PANEL_WIDTH, y, 0, 1, color, 1, 0, 0, 0},
                                    {x, y + PANEL_MAX_HEIGHT, 0, 1, color, 0, 1, 0, 0},
                                    {x + PANEL_WIDTH, y + PANEL_MAX_HEIGHT, 0, 1, color, 1, 1, 0, 0}};
        m_pDevice->SetTexture(0, m_pPanel);
        m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));
    }

    SetBlend(BLEND_PREMULTIPLIED);
    for (int i = 0; i < 2; i++)
    {
        float bx, by, bw, bh;
        GetButtonRect(i, bx, by, bw, bh);
        Quad(static_cast<ETexture>(TEX_BUTTONS + style.iButtons[i] * 2 + (i == m_iHoveredButton ? 1 : 0)), bx, by, bw, bh, Grey(fEased));
    }
}

bool CMajorRpMenuScene::IsSettingsOpen() const
{
    return m_pSettingsView && m_pSettingsView->IsOpen();
}

void CMajorRpMenuScene::DrawSettings()
{
    // Darken everything behind the window, the logo too. Plain black: take the alpha from the vertex colour
    SetBlend(BLEND_ALPHA);
    m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    Quad(TEX_NIGHT, 0, 0, WIDTH, HEIGHT, 0x8F000000);
    m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);

    for (const CMajorRpSettingsView::SQuad& quad : m_pSettingsView->GetQuads())
    {
        SetBlend(quad.bPremultiplied ? BLEND_PREMULTIPLIED : BLEND_ALPHA);
        const float   x = quad.x - 0.5f;
        const float   y = quad.y - 0.5f;
        const SVertex vertices[] = {{x, y, 0, 1, 0xFFFFFFFF, 0, 0, 0, 0},
                                    {x + quad.w, y, 0, 1, 0xFFFFFFFF, 1, 0, 0, 0},
                                    {x, y + quad.h, 0, 1, 0xFFFFFFFF, 0, 1, 0, 0},
                                    {x + quad.w, y + quad.h, 0, 1, 0xFFFFFFFF, 1, 1, 0, 0}};
        m_pDevice->SetTexture(0, quad.pTexture);
        m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));
    }
}

void CMajorRpMenuScene::BeginQuit()
{
    if (m_bQuitting)
        return;
    m_iSelected = 2;
    m_bQuitting = true;
    m_quitTime = std::chrono::steady_clock::now();
}

bool CMajorRpMenuScene::IsQuitFinished() const
{
    return m_bQuitting && std::chrono::duration<float>(std::chrono::steady_clock::now() - m_quitTime).count() > QUIT_FADE_SECONDS + 0.1f;
}

void CMajorRpMenuScene::Advance()
{
    const float fNow = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_startTime).count();
    const float fSeconds = std::min(0.05f, fNow - m_fTime);
    m_fTime = fNow;

    // On the disconnect screens only the car reacts, and only when the player can drive back right away
    const bool bEnd = IsEndScreenVisible();
    for (int i = 0; i < 3; i++)
    {
        const bool bLit = IsSettingsOpen() ? false : bEnd ? i == 0 && m_endScreen.type == SMajorRpEndScreen::KICKED : m_bLightOn && i == m_iSelected;
        m_light[i] = Approach(m_light[i], bLit ? 1.0f : 0.0f, fSeconds, 9);
    }
    m_fNight = Approach(m_fNight, bEnd ? END_SCREENS[m_endScreen.type].fNight : 1.0f, fSeconds, 6);

    const bool bLightOn = !IsSettingsOpen() && (bEnd || m_bLightOn);
    const bool bWasOff = m_fPower < 0.02f;
    m_fPower = Approach(m_fPower, bLightOn ? 1.0f : 0.0f, fSeconds, 11);

    // The helicopter hovers and drifts towards the word it is lighting
    const SWord& word = WORDS[GetWord(m_iSelected)];
    const float  fTargetX = bEnd ? END_SCREENS[m_endScreen.type].fBeamX + m_fEndShiftX : word.fAnchorX + m_fShiftX;
    m_fHeliX = Approach(m_fHeliX, std::sin(fNow * 0.55f) * 16 + (bLightOn ? (fTargetX - 1385) * 0.09f : 0), fSeconds, 2.2f);
    m_fHeliY = std::sin(fNow * 0.9f) * 8;

    static const float RADIUS[] = {330, 265, 190};
    static const float TEXT_HALF_HEIGHT[] = {87, 45, 45};
    m_fBeamX = Approach(m_fBeamX, fTargetX + std::sin(fNow * 1.1f) * 7, fSeconds, 6.5f);
    const float fTargetY = bEnd ? END_SCREENS[m_endScreen.type].fBeamY + m_fEndShiftY : BASELINE + m_fShiftY - TEXT_HALF_HEIGHT[m_iSelected];
    m_fBeamY = Approach(m_fBeamY, fTargetY, fSeconds, 6.5f);
    m_fBeamRadius = Approach(m_fBeamRadius, bEnd ? END_SCREENS[m_endScreen.type].fBeamRadius : RADIUS[m_iSelected], fSeconds, 6);
    if (bWasOff)
    {
        // Comes on right at the word instead of travelling there from the last one
        m_fBeamX = fTargetX;
        m_fBeamY = fTargetY;
        m_fBeamRadius = bEnd ? END_SCREENS[m_endScreen.type].fBeamRadius : RADIUS[m_iSelected];
    }
}

void CMajorRpMenuScene::SetBlend(EBlend blend)
{
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, blend != BLEND_NONE);
    DWORD dwSource = D3DBLEND_SRCALPHA;
    DWORD dwDest = D3DBLEND_INVSRCALPHA;
    if (blend == BLEND_PREMULTIPLIED)
        dwSource = D3DBLEND_ONE;
    else if (blend == BLEND_ADD)
        dwDest = D3DBLEND_ONE;
    else if (blend == BLEND_SCREEN)
    {
        dwSource = D3DBLEND_ONE;
        dwDest = D3DBLEND_INVSRCCOLOR;  // light that never burns out to flat white
    }
    m_pDevice->SetRenderState(D3DRS_SRCBLEND, dwSource);
    m_pDevice->SetRenderState(D3DRS_DESTBLEND, dwDest);
}

void CMajorRpMenuScene::Quad(ETexture texture, float x, float y, float w, float h, unsigned long color, float u0, float v0, float u1, float v1)
{
    // Direct3D 9 pixel centres are at whole numbers, so shift by half a pixel to keep the pictures sharp
    x -= 0.5f;
    y -= 0.5f;
    const SVertex vertices[] = {{x, y, 0, 1, color, u0, v0, 0, 0},
                                {x + w, y, 0, 1, color, u1, v0, 0, 0},
                                {x, y + h, 0, 1, color, u0, v1, 0, 0},
                                {x + w, y + h, 0, 1, color, u1, v1, 0, 0}};
    m_pDevice->SetTexture(0, m_textures[texture]);
    m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));
}

void CMajorRpMenuScene::Glow(float x, float y, float fRadius, unsigned long rgb, float fAlpha)
{
    if (fAlpha > 0.003f)
        Quad(TEX_GLOW, x - fRadius, y - fRadius, fRadius * 2, fRadius * 2, Color(rgb, fAlpha));
}

void CMajorRpMenuScene::DrawCity()
{
    SetBlend(BLEND_NONE);
    Quad(TEX_SCENE, 0, 0, WIDTH, HEIGHT, 0xFFFFFFFF);

    // Everything but the logo gets darker...
    SetBlend(BLEND_ALPHA);
    for (float fNight = m_fNight; fNight > 0.003f; fNight -= 1)  // more than 1 = drawn again on top
        Quad(TEX_NIGHT, 0, 0, WIDTH, HEIGHT, Color(0xFFFFFF, fNight));

    // ...and the picture shines through again where the light falls: the picture, faded out by a soft disc
    {
        const DWORD color = Color(0xFFFFFF, m_fPower);
        const float x0 = m_fBeamX - m_fBeamRadius * 1.2f, x1 = m_fBeamX + m_fBeamRadius * 1.2f;
        const float fCentreY = m_fBeamY + m_fBeamRadius * 0.12f;
        const float y0 = fCentreY - m_fBeamRadius * 0.6f, y1 = fCentreY + m_fBeamRadius * 0.6f;
        const auto  vertex = [color](float x, float y, float u2, float v2) { return SVertex{x - 0.5f, y - 0.5f, 0, 1, color, x / WIDTH, y / HEIGHT, u2, v2}; };
        const SVertex vertices[] = {vertex(x0, y0, 0, 0), vertex(x1, y0, 1, 0), vertex(x0, y1, 0, 1), vertex(x1, y1, 1, 1)};

        m_pDevice->SetTexture(0, m_textures[TEX_SCENE]);
        m_pDevice->SetTexture(1, m_textures[TEX_DISC]);
        m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        m_pDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
        m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));
        m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        m_pDevice->SetTexture(1, nullptr);
    }

    // SETTINGS: the city's windows wake up, in three groups that flicker differently
    if (m_light[1] > 0.003f)
    {
        SetBlend(BLEND_ADD);
        for (int i = 0; i < 27; i++)
        {
            const int   k = i % 3;
            const float fAlpha = m_light[1] * (0.62f + 0.38f * std::sin(m_fTime * (1.3f + k) + k * 2)) * 0.75f;
            Quad(TEX_WINDOWS, 860.0f + i * 30, 320, 30, 540, Color(0xFFFFFF, fAlpha), i / 27.0f, 0, (i + 1) / 27.0f, 1);
        }
    }
}

// PLAY: tail lights, red light on the road and exhaust
void CMajorRpMenuScene::DrawCar()
{
    const float fLight = m_light[0];
    if (fLight < 0.003f)
        return;

    const bool  bGo = m_connectState != EConnectState::NONE;
    const float fBrake = fLight * (bGo ? 1.25f : 0.9f + 0.1f * std::sin(m_fTime * 7));
    SetBlend(BLEND_ADD);
    Glow(400, 947, 190, 0xFF260A, fBrake * 0.95f);
    Glow(400, 947, 66, 0xFFBE96, fBrake * 0.8f);
    Glow(718, 951, 150, 0xFF260A, fBrake * 0.95f);
    Glow(718, 951, 52, 0xFFBE96, fBrake * 0.8f);
    Glow(560, 1075, 430, 0xFF1E05, fBrake * 0.2f);

    SetBlend(BLEND_ALPHA);
    for (int k = 0; k < 9; k++)
    {
        const float p = std::fmod(m_fTime * (bGo ? 0.7f : 0.38f) + k / 9.0f, 1.0f);
        Glow(610 + p * 115 + std::sin(k * 9.0f) * 10, 1040 - p * 85, 18 + p * 70, 0xCDBEB4, fLight * 0.24f * (1 - p) * std::min(1.0f, p * 6));
    }
}

// QUIT: the bridge lamps go on one after another and cars leave the city
void CMajorRpMenuScene::DrawBridge()
{
    const float fLight = m_light[2];
    if (fLight < 0.003f)
        return;

    SetBlend(BLEND_ADD);
    for (int k = 0; k < 17; k++)
    {
        const float p = k / 16.0f;
        Glow(1120 + p * 540, 722 - p * 298 + std::sin(p * HALF_TURN) * 62, 20, 0xFFD696, Clamp01(fLight * 17 - k) * 0.95f);
    }
    for (int k = 0; k < 9; k++)
    {
        const float p = k / 8.0f;
        Glow(1762 + p * 150, 367 + std::sin(p * 1.4f) * 62 - p * 20, 18, 0xFFD696, Clamp01(fLight * 9 - k) * 0.95f);
    }
    for (int k = 0; k < 7; k++)
    {
        const float p = std::fmod(m_fTime * 0.05f + k / 7.0f, 1.0f);
        Glow(1190 + p * 730, 688 - p * 143, 13, 0xFF3C1E, fLight * 0.95f);
    }
}

void CMajorRpMenuScene::DrawBeam()
{
    float fPower = 1;
    if (m_connectState != EConnectState::NONE)
        fPower = 1.25f + 0.25f * std::sin(m_fTime * 14);
    else if (m_bQuitting)
        fPower = Clamp01(1 - std::chrono::duration<float>(std::chrono::steady_clock::now() - m_quitTime).count() * 1.8f);

    else if (m_endScreen.type == SMajorRpEndScreen::BANNED)
        fPower = 0.75f;
    else if (m_endScreen.type == SMajorRpEndScreen::OFFLINE)
        fPower = 0.28f;
    else if (m_endScreen.type == SMajorRpEndScreen::LOST)
        fPower = std::sin(m_fTime * 9) + std::sin(m_fTime * 23.7f) > 0.4f ? 0.9f : 0.12f;  // a bad contact

    fPower *= m_fPower;
    if (fPower < 0.003f)
        return;

    const float fLampX = 1318 + m_fHeliX;
    const float fLampY = 287 + m_fHeliY;
    const float fBaseY = m_fBeamY + m_fBeamRadius * 0.1f;

    // A strip of rows from the lamp to the word, closed by half an ellipse on the ground. The strip gets wider, so
    // rhw = 1 / width lets the texture spread evenly; without it the edges are jagged where triangles meet.
    constexpr int CONE_ROWS = 28;
    constexpr int GROUND_ROWS = 14;
    SVertex       vertices[(CONE_ROWS + GROUND_ROWS + 1) * 2];
    int           iCount = 0;
    const auto    addRow = [&](float x, float y, float fHalfWidth, float fBrightness)
    {
        const unsigned long color = Scale(255, 228, 188, fBrightness * fPower);
        const float         fRhw = 1 / std::max(fHalfWidth, 1.0f);
        vertices[iCount++] = SVertex{x - fHalfWidth, y, 0, fRhw, color, 0, 0.5f, 0, 0};
        vertices[iCount++] = SVertex{x + fHalfWidth, y, 0, fRhw, color, 1, 0.5f, 0, 0};
    };
    for (int i = 0; i <= CONE_ROWS; i++)
    {
        const float t = static_cast<float>(i) / CONE_ROWS;
        const float fBrightness = t < 0.35f ? 1.43f + (0.525f - 1.43f) * t / 0.35f : 0.525f + (0.294f - 0.525f) * (t - 0.35f) / 0.65f;
        addRow(fLampX + (m_fBeamX - fLampX) * t, fLampY + (fBaseY - fLampY) * t, 5 + (m_fBeamRadius * 1.04f - 5) * t, fBrightness);
    }
    for (int i = 1; i <= GROUND_ROWS; i++)
    {
        const float fAngle = HALF_TURN / 2 * i / GROUND_ROWS;
        addRow(m_fBeamX, fBaseY + std::sin(fAngle) * m_fBeamRadius * 0.46f, std::cos(fAngle) * m_fBeamRadius * 1.04f, 0.294f * std::cos(fAngle));
    }

    SetBlend(BLEND_SCREEN);
    m_pDevice->SetTexture(0, m_textures[TEX_BEAM]);
    m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, iCount - 2, vertices, sizeof(SVertex));
}

void CMajorRpMenuScene::DrawWord(int iItem, float fLight)
{
    const int    iWord = GetWord(iItem);
    const SWord& word = WORDS[iWord];
    const float  fScale = (1 + 0.06f * fLight) / 1.06f;  // the pictures have the size of the lit word
    const float  x = word.fAnchorX + m_fShiftX + (word.x - word.fAnchorX) * fScale;
    const float  y = BASELINE + m_fShiftY + (word.y - BASELINE) * fScale;
    const auto   texture = static_cast<ETexture>(TEX_WORDS + iWord * 2);
    SetBlend(BLEND_PREMULTIPLIED);
    Quad(texture, x, y, word.w * fScale, word.h * fScale, 0xFFFFFFFF);
    if (fLight > 0.003f)
        Quad(static_cast<ETexture>(texture + 1), x, y, word.w * fScale, word.h * fScale, Grey(fLight));
}

void CMajorRpMenuScene::DrawHelicopter()
{
    const float fCentreX = 1400 + m_fHeliX;
    const float fCentreY = 220 + m_fHeliY;
    const float fAngle = m_fHeliX * 0.0022f + std::sin(m_fTime * 0.7f) * 0.012f;
    const float fSin = std::sin(fAngle);
    const float fCos = std::cos(fAngle);
    const auto  corner = [&](float x, float y, float u, float v)
    { return SVertex{fCentreX + x * fCos - y * fSin - 0.5f, fCentreY + x * fSin + y * fCos - 0.5f, 0, 1, 0xFFFFFFFF, u, v, 0, 0}; };
    const SVertex vertices[] = {corner(-190, -90, 0, 0), corner(190, -90, 1, 0), corner(-190, 90, 0, 1), corner(190, 90, 1, 1)};
    SetBlend(BLEND_PREMULTIPLIED);
    m_pDevice->SetTexture(0, m_textures[TEX_HELICOPTER]);
    m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));

    // Spinning rotor: a thin flickering disc over the painted blades
    SetBlend(BLEND_ALPHA);
    const float fRotor = 9 + 3 * std::sin(m_fTime * 60);
    Quad(TEX_DISC, fCentreX + 42 * fSin - 172 * 1.2f, fCentreY - 42 * fCos - fRotor * 1.2f, 344 * 1.2f, fRotor * 2.4f, Color(0x140C08, 0.26f));

    // Position lights
    SetBlend(BLEND_ADD);
    if (std::fmod(m_fTime, 1.2f) < 0.13f)
        Glow(fCentreX + 8 * fCos - 40 * fSin, fCentreY + 8 * fSin + 40 * fCos, 46, 0xFF321E, 1);
    if (std::fmod(m_fTime + 0.6f, 1.2f) < 0.09f)
        Glow(fCentreX + 155 * fCos + 18 * fSin, fCentreY + 155 * fSin - 18 * fCos, 40, 0xFFFFFF, 0.9f);

    if (!m_bQuitting)
        Glow(1318 + m_fHeliX, 287 + m_fHeliY, 62, 0xFFF4DE, m_fPower);
}

void CMajorRpMenuScene::Render(IDirect3DDevice9* pDevice, IDirect3DTexture9* pTarget)
{
    if (!pDevice || !pTarget || !m_textures[TEX_COUNT - 1])
        return;

    if (m_pSettingsView)
        m_pSettingsView->Update(pDevice);

    IDirect3DSurface9* pSurface = nullptr;
    if (FAILED(pTarget->GetSurfaceLevel(0, &pSurface)))
        return;

    IDirect3DStateBlock9* pState = nullptr;
    if (FAILED(pDevice->CreateStateBlock(D3DSBT_ALL, &pState)))
    {
        pSurface->Release();
        return;
    }

    IDirect3DSurface9* pOldTarget = nullptr;
    IDirect3DSurface9* pOldDepth = nullptr;
    pDevice->GetRenderTarget(0, &pOldTarget);
    pDevice->GetDepthStencilSurface(&pOldDepth);

    // The depth buffer has the size and anti-aliasing of the screen and must not be used with our texture
    pDevice->SetDepthStencilSurface(nullptr);
    if (SUCCEEDED(pDevice->SetRenderTarget(0, pSurface)))
    {
        m_pDevice = pDevice;
        Advance();

        // Start from a known state: the game leaves its shaders and render states behind
        pDevice->SetVertexShader(nullptr);
        pDevice->SetPixelShader(nullptr);
        pDevice->SetFVF(VERTEX_FORMAT);
        const std::pair<D3DRENDERSTATETYPE, DWORD> renderStates[] = {
            {D3DRS_ZENABLE, D3DZB_FALSE},
            {D3DRS_ZWRITEENABLE, FALSE},
            {D3DRS_ALPHATESTENABLE, FALSE},
            {D3DRS_CULLMODE, D3DCULL_NONE},
            {D3DRS_FILLMODE, D3DFILL_SOLID},
            {D3DRS_SHADEMODE, D3DSHADE_GOURAUD},
            {D3DRS_LIGHTING, FALSE},
            {D3DRS_FOGENABLE, FALSE},
            {D3DRS_STENCILENABLE, FALSE},
            {D3DRS_SCISSORTESTENABLE, FALSE},
            {D3DRS_SRGBWRITEENABLE, FALSE},
            {D3DRS_BLENDOP, D3DBLENDOP_ADD},
            {D3DRS_SEPARATEALPHABLENDENABLE, FALSE},
            {D3DRS_CLIPPLANEENABLE, 0},
            {D3DRS_WRAP0, 0},
            {D3DRS_WRAP1, 0},
        };
        for (const auto& [state, dwValue] : renderStates)
            pDevice->SetRenderState(state, dwValue);
        for (DWORD i = 0; i < 2; i++)
        {
            pDevice->SetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            pDevice->SetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            pDevice->SetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            pDevice->SetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            pDevice->SetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            pDevice->SetSamplerState(i, D3DSAMP_SRGBTEXTURE, FALSE);
            pDevice->SetTextureStageState(i, D3DTSS_TEXCOORDINDEX, i);
            pDevice->SetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            pDevice->SetTextureStageState(i, D3DTSS_RESULTARG, D3DTA_CURRENT);
        }
        pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

        // The GUI uses the alpha channel of the finished picture, so make it solid once and don't touch it after
        pDevice->SetRenderState(D3DRS_COLORWRITEENABLE,
                                D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
        pDevice->Clear(0, nullptr, D3DCLEAR_TARGET, 0xFF000000, 1, 0);
        pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);

        const float fQuit = m_bQuitting ? std::chrono::duration<float>(std::chrono::steady_clock::now() - m_quitTime).count() : 0;

        DrawCity();
        DrawCar();
        DrawBridge();
        if (!IsSettingsOpen())
            DrawBeam();
        if (IsEndScreenVisible() && !IsSettingsOpen())
            DrawEndScreen();
        else if (!IsSettingsOpen())
        {
            if (m_connectState == EConnectState::NONE)
            {
                for (int i = 0; i < 3; i++)
                    if (i != m_iSelected)
                        DrawWord(i, m_light[i]);
            }
            DrawWord(m_iSelected, m_light[m_iSelected] * (m_bQuitting ? Clamp01(1 - fQuit * 1.5f) : 1));
        }
        DrawHelicopter();
        if (IsSettingsOpen())
            DrawSettings();

        if (m_bQuitting)
        {
            SetBlend(BLEND_ALPHA);
            // Plain black: take the alpha from the vertex colour instead of the picture
            pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            Quad(TEX_NIGHT, 0, 0, WIDTH, HEIGHT, Color(0x000000, (fQuit - 0.15f) / (QUIT_FADE_SECONDS - 0.15f)));
        }
        m_pDevice = nullptr;
    }

    // The state block doesn't cover the render target. Restore that first, because it resets the viewport.
    pDevice->SetRenderTarget(0, pOldTarget);
    pDevice->SetDepthStencilSurface(pOldDepth);
    pState->Apply();

    pState->Release();
    if (pOldTarget)
        pOldTarget->Release();
    if (pOldDepth)
        pOldDepth->Release();
    pSurface->Release();
}

void CMajorRpMenuScene::PlayHoverSound(float fVolume)
{
    PlaySoundFile("hover.wav", fVolume);
}

void CMajorRpMenuScene::PlayClickSound(int iItem, float fVolume)
{
    // Clicking CONNECTING... cancels it, that is not the engine starting again
    const bool bCancel = m_connectState != EConnectState::NONE;
    if (IsEndScreenVisible())
    {
        const EButton button = GetButton(iItem);
        PlaySoundFile(button == EButton::QUIT ? "quit.wav" : button == EButton::RECONNECT ? "play.wav" : "settings.wav", fVolume);
        return;
    }
    PlaySoundFile(iItem == 2 ? "quit.wav" : iItem == 1 || bCancel ? "settings.wav" : "play.wav", fVolume);
}

// GTA's own sound system can only play GTA's sounds, so these go straight to Windows. PlaySound has no volume,
// so the samples are scaled first.
void CMajorRpMenuScene::PlaySoundFile(const char* szName, float fVolume)
{
    std::vector<char> data = ReadFile(m_strSoundDir + szName);
    constexpr size_t  HEADER_SIZE = 44;  // our files: 16-bit PCM with the plain 44 byte header
    if (data.size() <= HEADER_SIZE || memcmp(data.data(), "RIFF", 4) != 0 || memcmp(&data[36], "data", 4) != 0)
        return;

    fVolume = Clamp01(fVolume);
    for (size_t i = HEADER_SIZE; i + 1 < data.size(); i += 2)
    {
        short sSample;
        memcpy(&sSample, &data[i], 2);
        sSample = static_cast<short>(sSample * fVolume);
        memcpy(&data[i], &sSample, 2);
    }

    PlaySoundW(nullptr, nullptr, 0);  // stop the previous sound before its memory goes away
    m_sound = std::move(data);
    if (fVolume > 0)
        PlaySoundW(reinterpret_cast<LPCWSTR>(m_sound.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
