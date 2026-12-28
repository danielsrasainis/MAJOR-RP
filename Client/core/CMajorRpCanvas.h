/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpCanvas.h
 *  PURPOSE:     Paints the shapes and texts of the Portland RP windows
 *
 *****************************************************************************/

#pragma once

#include <string>
#include <vector>

struct HDC__;
struct HBITMAP__;
struct HFONT__;

namespace MajorRpLook
{
    constexpr float SKEW = 0.105f;  // tan(6 degrees): the lettering of the logo leans this much

    constexpr unsigned long COLOR_PANEL = 0x120D0A;
    constexpr unsigned long COLOR_TEXT = 0xEFE6DA;
    constexpr unsigned long COLOR_WHITE = 0xFFFAF2;
    constexpr unsigned long COLOR_DIM = 0x8B7B6D;
    constexpr unsigned long COLOR_HEADER = 0xFF9A57;
    constexpr unsigned long COLOR_LINE = 0x2A2019;
    constexpr unsigned long COLOR_CONTROL = 0x33281F;
    constexpr unsigned long COLOR_BUTTON = 0x2B211A;
    constexpr unsigned long COLOR_BUTTON_HOVER = 0x4A392C;
    constexpr unsigned long COLOR_ORANGE = 0xFF6A13;
    constexpr unsigned long COLOR_ORANGE_HOVER = 0xFF8A3D;
    constexpr unsigned long COLOR_ON_ORANGE = 0x170B03;
    constexpr int           PANEL_ALPHA = 0xF2;
    constexpr int           PANEL_CORNER = 6;

    std::wstring ToWide(const std::string& str);
    std::string  ToUpper(const std::string& str);
    // How much of a pixel lies inside a rounded box. x, y: distance from the middle of the box
    float Coverage(float x, float y, float fHalfWidth, float fHalfHeight, float fRadius);
}  // namespace MajorRpLook

struct SMajorRpRect
{
    float x, y, w, h;
    bool  Contains(float fX, float fY) const { return fX >= x && fX < x + w && fY >= y && fY < y + h; }
};

// A picture in memory. Windows draws the letters (names can be in any language), the shapes are done here because GDI
// has no smooth edges. All positions and sizes are multiplied by the scale; the pixels have no alpha.
class CMajorRpCanvas
{
public:
    enum EFont
    {
        FONT_TAB,
        FONT_BUTTON,
        FONT_NORMAL,
        FONT_STRONG,
        FONT_HEADER,
        FONT_COUNT,
    };
    enum EAlign
    {
        ALIGN_LEFT,
        ALIGN_CENTER,
        ALIGN_RIGHT,
        ALIGN_WRAP,  // more than one line
    };

    CMajorRpCanvas() = default;
    ~CMajorRpCanvas() { Release(); }
    CMajorRpCanvas(const CMajorRpCanvas&) = delete;
    CMajorRpCanvas& operator=(const CMajorRpCanvas&) = delete;

    // iWidth, iHeight: real pixels. strFontDir ends with a backslash
    bool Create(int iWidth, int iHeight, const std::string& strFontDir, float fScale = 1);
    void Release();
    bool IsReady() const { return m_pPixels != nullptr; }

    int            GetWidth() const { return m_iWidth; }
    int            GetHeight() const { return m_iHeight; }
    unsigned long* GetPixels();  // rows from top to bottom, without gaps

    void Fill(unsigned long rgb);
    void Shape(const SMajorRpRect& rect, float fRadius, float fSkew, unsigned long rgb, float fAlpha = 1);
    // Returns the width of the text on one line
    float Text(const std::string& str, EFont font, unsigned long rgb, const SMajorRpRect& rect, EAlign align, float fSkew = 0);
    float GetTextWidth(const std::string& str, EFont font);
    float GetTextHeight(const std::string& str, EFont font, float fWidth);  // with line breaks
    void  SetClip(const SMajorRpRect* pRect);                               // nullptr = everything

    // Title like the lettering of the logo: tilted, white, thick black edge, orange shadow. A new picture with
    // premultiplied alpha. iLeft, iTop: where the text itself starts in that picture. fSize shrinks until it fits.
    struct SSticker
    {
        std::vector<unsigned long> pixels;
        int                        iWidth = 0;
        int                        iHeight = 0;
        int                        iLeft = 0;
        int                        iTop = 0;
    };
    static SSticker MakeSticker(const std::string& strText, float fSize, float fMaxWidth, const std::string& strFontDir);

    // The canvas as a see-through dark box with the title over its upper edge. Pixels with normal alpha, as wide as the
    // canvas and iBoxY higher.
    static std::vector<unsigned long> Compose(CMajorRpCanvas& canvas, const SSticker& title, int iTitleX, int iBoxY, float fCorner);

private:
    int            m_iWidth = 0;
    int            m_iHeight = 0;
    float          m_fScale = 1;
    std::string    m_strFontDir;
    HDC__*         m_hDC = nullptr;
    HBITMAP__*     m_hBitmap = nullptr;
    void*          m_hOldBitmap = nullptr;
    unsigned long* m_pPixels = nullptr;
    HFONT__*       m_fonts[FONT_COUNT]{};
    int            m_clip[4]{};  // left, top, right, bottom
};
