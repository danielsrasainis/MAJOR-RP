/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpCanvas.cpp
 *  PURPOSE:     Paints the shapes and texts of the Portland RP windows
 *
 *****************************************************************************/

// No StdInc.h: the launcher uses this file too
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <windows.h>
#include "CMajorRpCanvas.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* const FONT_FILES[] = {"PRP-Roboto-Regular.ttf", "PRP-Roboto-Medium.ttf", "Anton.ttf"};

    float Clamp01(float f)
    {
        return std::min(1.0f, std::max(0.0f, f));
    }

    void AddFonts(const std::string& strFontDir)
    {
        for (const char* szFile : FONT_FILES)
            AddFontResourceExW(MajorRpLook::ToWide(strFontDir + szFile).c_str(), FR_PRIVATE, nullptr);
    }

    void RemoveFonts(const std::string& strFontDir)
    {
        for (const char* szFile : FONT_FILES)
            RemoveFontResourceExW(MajorRpLook::ToWide(strFontDir + szFile).c_str(), FR_PRIVATE, nullptr);
    }

    HFONT MakeFont(float fSize, int iWeight, const wchar_t* szFace)
    {
        return CreateFontW(-static_cast<int>(std::lround(fSize)), 0, 0, 0, iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, szFace);
    }

    HBITMAP MakeBitmap(HDC hDC, int iWidth, int iHeight, void*& pBits)
    {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = iWidth;
        info.bmiHeader.biHeight = -iHeight;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        return CreateDIBSection(hDC, &info, DIB_RGB_COLORS, &pBits, nullptr, 0);
    }

    // Squared distance to the nearest zero, one row or column (Felzenszwalb and Huttenlocher)
    void DistanceLine(float* pValues, int iCount, int iStep, std::vector<float>& f, std::vector<int>& v, std::vector<float>& z)
    {
        constexpr float FAR_AWAY = 1e12f;
        for (int i = 0; i < iCount; i++)
            f[i] = pValues[i * iStep];
        int k = 0;
        v[0] = 0;
        z[0] = -FAR_AWAY;
        z[1] = FAR_AWAY;
        for (int q = 1; q < iCount; q++)
        {
            float s;
            for (;;)
            {
                const int p = v[k];
                s = ((f[q] + static_cast<float>(q) * q) - (f[p] + static_cast<float>(p) * p)) / (2.0f * (q - p));
                if (s > z[k] || k == 0)
                    break;
                k--;
            }
            if (s <= z[k])
                k = -1;
            k++;
            v[k] = q;
            z[k] = k ? s : -FAR_AWAY;
            z[k + 1] = FAR_AWAY;
        }
        k = 0;
        for (int q = 0; q < iCount; q++)
        {
            while (z[k + 1] < q)
                k++;
            const float d = static_cast<float>(q - v[k]);
            pValues[q * iStep] = d * d + f[v[k]];
        }
    }
}  // namespace

std::wstring MajorRpLook::ToWide(const std::string& str)
{
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), wide.data(), static_cast<int>(wide.size()));
    return wide;
}

std::string MajorRpLook::ToUpper(const std::string& str)
{
    std::wstring wide = ToWide(str);
    CharUpperBuffW(wide.data(), static_cast<DWORD>(wide.size()));
    std::string result(WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

float MajorRpLook::Coverage(float x, float y, float fHalfWidth, float fHalfHeight, float fRadius)
{
    const float qx = std::fabs(x) - fHalfWidth + fRadius;
    const float qy = std::fabs(y) - fHalfHeight + fRadius;
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    const float fDistance = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - fRadius;
    return Clamp01(0.5f - fDistance);
}

bool CMajorRpCanvas::Create(int iWidth, int iHeight, const std::string& strFontDir, float fScale)
{
    Release();
    m_iWidth = iWidth;
    m_iHeight = iHeight;
    m_fScale = fScale;
    m_strFontDir = strFontDir;
    AddFonts(m_strFontDir);

    void* pBits = nullptr;
    m_hDC = CreateCompatibleDC(nullptr);
    m_hBitmap = m_hDC ? MakeBitmap(m_hDC, iWidth, iHeight, pBits) : nullptr;
    if (!m_hBitmap || !pBits)
    {
        Release();
        return false;
    }
    m_hOldBitmap = SelectObject(m_hDC, m_hBitmap);
    m_pPixels = static_cast<unsigned long*>(pBits);
    SetBkMode(m_hDC, TRANSPARENT);
    SetGraphicsMode(m_hDC, GM_ADVANCED);  // for the leaning letters
    m_fonts[FONT_TAB] = MakeFont(38 * fScale, FW_NORMAL, L"Anton");
    m_fonts[FONT_BUTTON] = MakeFont(32 * fScale, FW_NORMAL, L"Anton");
    m_fonts[FONT_NORMAL] = MakeFont(26 * fScale, FW_NORMAL, L"PRP Roboto");
    m_fonts[FONT_STRONG] = MakeFont(26 * fScale, FW_MEDIUM, L"PRP Roboto Medium");
    m_fonts[FONT_HEADER] = MakeFont(22 * fScale, FW_MEDIUM, L"PRP Roboto Medium");
    SetClip(nullptr);
    return true;
}

void CMajorRpCanvas::Release()
{
    if (m_strFontDir.empty())
        return;
    if (m_hOldBitmap)
        SelectObject(m_hDC, m_hOldBitmap);
    if (m_hBitmap)
        DeleteObject(m_hBitmap);
    if (m_hDC)
        DeleteDC(m_hDC);
    for (HFONT& hFont : m_fonts)
    {
        if (hFont)
            DeleteObject(hFont);
        hFont = nullptr;
    }
    m_hDC = nullptr;
    m_hBitmap = nullptr;
    m_hOldBitmap = nullptr;
    m_pPixels = nullptr;
    RemoveFonts(m_strFontDir);
    m_strFontDir.clear();
}

unsigned long* CMajorRpCanvas::GetPixels()
{
    GdiFlush();  // Windows may still be busy with the last text
    return m_pPixels;
}

void CMajorRpCanvas::Fill(unsigned long rgb)
{
    unsigned long* pPixels = GetPixels();
    std::fill(pPixels, pPixels + static_cast<size_t>(m_iWidth) * m_iHeight, rgb);
}

void CMajorRpCanvas::SetClip(const SMajorRpRect* pRect)
{
    m_clip[0] = pRect ? static_cast<int>(pRect->x * m_fScale) : 0;
    m_clip[1] = pRect ? static_cast<int>(pRect->y * m_fScale) : 0;
    m_clip[2] = pRect ? static_cast<int>((pRect->x + pRect->w) * m_fScale) : m_iWidth;
    m_clip[3] = pRect ? static_cast<int>((pRect->y + pRect->h) * m_fScale) : m_iHeight;
    SelectClipRgn(m_hDC, nullptr);
    if (pRect)
        IntersectClipRect(m_hDC, m_clip[0], m_clip[1], m_clip[2], m_clip[3]);
}

void CMajorRpCanvas::Shape(const SMajorRpRect& area, float fRadius, float fSkew, unsigned long rgb, float fAlpha)
{
    unsigned long*     pPixels = GetPixels();
    const SMajorRpRect rect{area.x * m_fScale, area.y * m_fScale, area.w * m_fScale, area.h * m_fScale};
    fRadius *= m_fScale;
    const float fMiddleX = rect.x + rect.w / 2;
    const float fMiddleY = rect.y + rect.h / 2;
    const float fLean = std::fabs(fSkew) * rect.h / 2;
    const int   iLeft = std::max(m_clip[0], static_cast<int>(std::floor(rect.x - fLean)) - 1);
    const int   iTop = std::max(m_clip[1], static_cast<int>(std::floor(rect.y)) - 1);
    const int   iRight = std::min(m_clip[2], static_cast<int>(std::ceil(rect.x + rect.w + fLean)) + 1);
    const int   iBottom = std::min(m_clip[3], static_cast<int>(std::ceil(rect.y + rect.h)) + 1);
    for (int y = iTop; y < iBottom; y++)
    {
        unsigned long* pRow = pPixels + static_cast<size_t>(y) * m_iWidth;
        const float    dy = y + 0.5f - fMiddleY;
        for (int x = iLeft; x < iRight; x++)
        {
            const float f = MajorRpLook::Coverage(x + 0.5f - fMiddleX + dy * fSkew, dy, rect.w / 2, rect.h / 2, fRadius) * fAlpha;
            if (f <= 0)
                continue;
            unsigned long result = 0;
            for (int iShift = 0; iShift < 24; iShift += 8)
            {
                const float fOld = static_cast<float>((pRow[x] >> iShift) & 0xFF);
                const float fNew = static_cast<float>((rgb >> iShift) & 0xFF);
                result |= static_cast<unsigned long>(fOld + (fNew - fOld) * f + 0.5f) << iShift;
            }
            pRow[x] = result;
        }
    }
}

float CMajorRpCanvas::Text(const std::string& str, EFont font, unsigned long rgb, const SMajorRpRect& area, EAlign align, float fSkew)
{
    const std::wstring strText = MajorRpLook::ToWide(str);
    const SMajorRpRect rect{area.x * m_fScale, area.y * m_fScale, area.w * m_fScale, area.h * m_fScale};
    SelectObject(m_hDC, m_fonts[font]);
    SetTextColor(m_hDC, RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF));

    const float fMiddleY = rect.y + rect.h / 2;
    XFORM       transform{1, 0, -fSkew, 1, fSkew * fMiddleY, 0};
    SetWorldTransform(m_hDC, &transform);

    RECT area2{static_cast<LONG>(rect.x), static_cast<LONG>(rect.y), static_cast<LONG>(rect.x + rect.w), static_cast<LONG>(rect.y + rect.h)};
    // DT_NOPREFIX: a player's "&" is a letter, not an underline
    UINT uiFormat = DT_NOPREFIX | DT_END_ELLIPSIS;
    if (align == ALIGN_WRAP)
        uiFormat |= DT_WORDBREAK | DT_EDITCONTROL;
    else
        uiFormat |= DT_SINGLELINE | DT_VCENTER | (align == ALIGN_CENTER ? DT_CENTER : align == ALIGN_RIGHT ? DT_RIGHT : DT_LEFT);
    DrawTextW(m_hDC, strText.c_str(), static_cast<int>(strText.size()), &area2, uiFormat);

    transform = XFORM{1, 0, 0, 1, 0, 0};
    SetWorldTransform(m_hDC, &transform);
    return GetTextWidth(str, font);
}

float CMajorRpCanvas::GetTextWidth(const std::string& str, EFont font)
{
    const std::wstring strText = MajorRpLook::ToWide(str);
    SIZE               size{};
    SelectObject(m_hDC, m_fonts[font]);
    GetTextExtentPoint32W(m_hDC, strText.c_str(), static_cast<int>(strText.size()), &size);
    return size.cx / m_fScale;
}

float CMajorRpCanvas::GetTextHeight(const std::string& str, EFont font, float fWidth)
{
    const std::wstring strText = MajorRpLook::ToWide(str);
    RECT               rect{0, 0, static_cast<LONG>(fWidth * m_fScale), 0};
    SelectObject(m_hDC, m_fonts[font]);
    DrawTextW(m_hDC, strText.c_str(), static_cast<int>(strText.size()), &rect, DT_NOPREFIX | DT_WORDBREAK | DT_EDITCONTROL | DT_CALCRECT);
    return rect.bottom / m_fScale;
}

CMajorRpCanvas::SSticker CMajorRpCanvas::MakeSticker(const std::string& strText, float fSize, float fMaxWidth, const std::string& strFontDir)
{
    using namespace MajorRpLook;
    SSticker sticker;
    if (strText.empty())
        return sticker;

    const std::wstring strWide = ToWide(ToUpper(strText));
    AddFonts(strFontDir);

    // Painted twice as big and then made smaller, for smooth edges
    constexpr int SAMPLES = 2;
    HDC           hDC = CreateCompatibleDC(nullptr);
    HFONT         hFont = MakeFont(fSize * SAMPLES, FW_NORMAL, L"Anton");
    HGDIOBJ       hOldFont = SelectObject(hDC, hFont);
    SIZE          size{};
    GetTextExtentPoint32W(hDC, strWide.c_str(), static_cast<int>(strWide.size()), &size);
    if (size.cx > fMaxWidth * SAMPLES)
    {
        fSize *= fMaxWidth * SAMPLES / size.cx;
        SelectObject(hDC, hOldFont);
        DeleteObject(hFont);
        hFont = MakeFont(fSize * SAMPLES, FW_NORMAL, L"Anton");
        hOldFont = SelectObject(hDC, hFont);
        GetTextExtentPoint32W(hDC, strWide.c_str(), static_cast<int>(strWide.size()), &size);
    }

    constexpr float TURN = 0.0279f;  // 1.6 degrees
    const float     fEdge = 0.075f * fSize * SAMPLES;
    const int       iShadow = std::max(1, static_cast<int>(std::lround(0.025f * fSize * SAMPLES)));
    const int       iMargin = static_cast<int>(fEdge) + 2 * iShadow + 4;
    const int       iRise = static_cast<int>(size.cx * TURN) + 1;
    const int       iLean = static_cast<int>(size.cy * SKEW) + 1;
    const int       iWidth = (size.cx + iLean + 2 * iMargin + SAMPLES - 1) / SAMPLES * SAMPLES;
    const int       iHeight = (size.cy + iRise + 2 * iMargin + SAMPLES - 1) / SAMPLES * SAMPLES;

    void*   pBits = nullptr;
    HBITMAP hBitmap = MakeBitmap(hDC, iWidth, iHeight, pBits);
    if (hBitmap && pBits)
    {
        HGDIOBJ hOldBitmap = SelectObject(hDC, hBitmap);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(255, 255, 255));
        SetGraphicsMode(hDC, GM_ADVANCED);
        // Leaning to the right and climbing: the left end of the bottom line stays where it is
        const float fBottom = static_cast<float>(iMargin + iRise + size.cy);
        const XFORM transform{1, -TURN, -SKEW, 1, static_cast<float>(iMargin), fBottom};
        SetWorldTransform(hDC, &transform);
        TextOutW(hDC, 0, -size.cy, strWide.c_str(), static_cast<int>(strWide.size()));
        GdiFlush();

        const unsigned long* pMask = static_cast<const unsigned long*>(pBits);
        const size_t         uiPixels = static_cast<size_t>(iWidth) * iHeight;
        std::vector<float>   distance(uiPixels);
        for (size_t i = 0; i < uiPixels; i++)
            distance[i] = (pMask[i] & 0xFF) > 127 ? 0.0f : 1e10f;
        const size_t       uiLongest = std::max(iWidth, iHeight) + 1;
        std::vector<float> f(uiLongest), z(uiLongest + 1);
        std::vector<int>   v(uiLongest);
        for (int x = 0; x < iWidth; x++)
            DistanceLine(&distance[x], iHeight, iWidth, f, v, z);
        for (int y = 0; y < iHeight; y++)
            DistanceLine(&distance[static_cast<size_t>(y) * iWidth], iWidth, 1, f, v, z);

        const auto edge = [&](int x, int y)
        { return x < 0 || y < 0 ? 0.0f : Clamp01(fEdge + 0.5f - std::sqrt(distance[static_cast<size_t>(y) * iWidth + x])); };

        sticker.iWidth = iWidth / SAMPLES;
        sticker.iHeight = iHeight / SAMPLES;
        sticker.iLeft = iMargin / SAMPLES;
        sticker.iTop = (iMargin + iRise) / SAMPLES;
        sticker.pixels.resize(static_cast<size_t>(sticker.iWidth) * sticker.iHeight);
        for (int y = 0; y < sticker.iHeight; y++)
        {
            for (int x = 0; x < sticker.iWidth; x++)
            {
                float sum[4]{};  // blue, green, red, alpha
                for (int iSample = 0; iSample < SAMPLES * SAMPLES; iSample++)
                {
                    const int   sx = x * SAMPLES + iSample % SAMPLES;
                    const int   sy = y * SAMPLES + iSample / SAMPLES;
                    const float fShadow = std::max(edge(sx - iShadow, sy - iShadow), edge(sx - 2 * iShadow, sy - 2 * iShadow));
                    const float fBlack = edge(sx, sy);
                    const float fWhite = (pMask[static_cast<size_t>(sy) * iWidth + sx] & 0xFF) / 255.0f;
                    for (int c = 0; c < 4; c++)
                    {
                        const auto channel = [c](unsigned long rgb) { return c == 3 ? 255.0f : static_cast<float>((rgb >> (c * 8)) & 0xFF); };
                        float      fValue = channel(COLOR_ORANGE) * fShadow;
                        fValue += (channel(0x0B0706) - fValue) * fBlack;
                        fValue += (channel(COLOR_WHITE) - fValue) * fWhite;
                        sum[c] += fValue;
                    }
                }
                unsigned long pixel = 0;
                for (int c = 0; c < 4; c++)
                    pixel |= static_cast<unsigned long>(sum[c] / (SAMPLES * SAMPLES) + 0.5f) << (c * 8);
                sticker.pixels[static_cast<size_t>(y) * sticker.iWidth + x] = pixel;
            }
        }
        SelectObject(hDC, hOldBitmap);
    }
    if (hBitmap)
        DeleteObject(hBitmap);
    SelectObject(hDC, hOldFont);
    DeleteObject(hFont);
    DeleteDC(hDC);
    RemoveFonts(strFontDir);
    return sticker;
}

std::vector<unsigned long> CMajorRpCanvas::Compose(CMajorRpCanvas& canvas, const SSticker& title, int iTitleX, int iBoxY, float fCorner)
{
    using namespace MajorRpLook;

    // The box...
    const unsigned long*       pBox = canvas.GetPixels();
    const int                  iBoxWidth = canvas.GetWidth();
    const int                  iBoxHeight = canvas.GetHeight();
    const int                  iWidth = iBoxWidth;
    const int                  iHeight = iBoxY + iBoxHeight;
    std::vector<unsigned long> picture(static_cast<size_t>(iWidth) * iHeight);
    for (int y = 0; y < iBoxHeight; y++)
    {
        for (int x = 0; x < iBoxWidth; x++)
        {
            const float         f = Coverage(x + 0.5f - iBoxWidth / 2.0f, y + 0.5f - iBoxHeight / 2.0f, iBoxWidth / 2.0f, iBoxHeight / 2.0f, fCorner);
            const unsigned long alpha = static_cast<unsigned long>(PANEL_ALPHA * f + 0.5f);
            picture[static_cast<size_t>(y + iBoxY) * iWidth + x] = (alpha << 24) | (pBox[static_cast<size_t>(y) * iBoxWidth + x] & 0xFFFFFF);
        }
    }

    // ... and the title over its upper edge
    iTitleX -= title.iLeft;
    for (int y = 0; y < title.iHeight && y < iHeight; y++)
    {
        for (int x = std::max(0, -iTitleX); x < title.iWidth && x + iTitleX < iWidth; x++)
        {
            const unsigned long over = title.pixels[static_cast<size_t>(y) * title.iWidth + x];  // premultiplied
            unsigned long&      pixel = picture[static_cast<size_t>(y) * iWidth + x + iTitleX];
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
