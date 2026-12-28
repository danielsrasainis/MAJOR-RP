/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpSettingsView.h
 *  PURPOSE:     Settings window of the living main menu
 *
 *****************************************************************************/

#pragma once

#include <chrono>
#include <string>
#include <vector>

struct IDirect3DDevice9;
struct IDirect3DTexture9;
struct HDC__;
struct HBITMAP__;
struct HFONT__;

struct SMajorRpSettingsRow
{
    enum EType
    {
        HEADER,
        TOGGLE,
        SLIDER,
        CHOICE,
        TEXT,  // text field with a button that makes a new text
        KEYS,  // one or two keys to bind
    };

    EType       type = HEADER;
    int         iId = 0;  // means something to the model only
    std::string strLabel;
    std::string strValue;   // slider: number at the right, choice / text: the text, keys: first key
    std::string strValue2;  // keys: second key
    float       fValue = 0;
    int         iSteps = 0;  // slider: number of steps, 0 = smooth
    bool        bOn = false;
    bool        bEnabled = true;
    bool        bSecondKey = false;

    bool operator==(const SMajorRpSettingsRow&) const = default;
};

// Where the values come from and go to. The window itself knows no options.
class IMajorRpSettingsModel
{
public:
    virtual ~IMajorRpSettingsModel() = default;

    virtual std::vector<std::string>         MajorRpGetPages() = 0;
    virtual std::vector<SMajorRpSettingsRow> MajorRpGetRows(int iPage) = 0;
    virtual void                             MajorRpSetToggle(int iId, bool bOn) = 0;
    virtual void                             MajorRpSetSlider(int iId, float fValue) = 0;
    virtual void                             MajorRpStepChoice(int iId, int iDirection) = 0;
    virtual void                             MajorRpSetText(int iId, const std::string& strText) = 0;
    virtual void                             MajorRpNewText(int iId) = 0;
    virtual void                             MajorRpBindKey(int iId, int iColumn) = 0;
    virtual void                             MajorRpLoadDefaults(int iPage) = 0;
    virtual void                             MajorRpSave() = 0;
    virtual void                             MajorRpCancel() = 0;
    virtual void                             MajorRpSound(bool bClick) = 0;
};

// Positions are "scene pixels" (see CMajorRpMenuScene). Text and shapes are painted into one picture by the CPU, and
// only when something changed: names can hold any letters, and nothing has to be restored after a device reset.
class CMajorRpSettingsView
{
public:
    // Both directories end with a backslash
    CMajorRpSettingsView(IMajorRpSettingsModel& model, std::string strFontDir, std::string strImageDir);
    ~CMajorRpSettingsView();
    CMajorRpSettingsView(const CMajorRpSettingsView&) = delete;
    CMajorRpSettingsView& operator=(const CMajorRpSettingsView&) = delete;

    void SetVisibleArea(float fLeft, float fTop, float fRight, float fBottom);
    void Open();
    void Close();
    bool IsOpen() const { return m_bOpen; }

    // Shows "PRESS A KEY" over the window. An empty name takes it away.
    void ShowKeyQuestion(const std::string& strFor, bool bAxis);
    bool IsKeyQuestionVisible() const { return !m_strKeyFor.empty(); }

    void MouseMove(float fX, float fY);
    void MouseDown(float fX, float fY);
    void MouseUp();
    void MouseWheel(int iDirection);
    void Character(wchar_t c);
    void SelectPage(int iPage);
    bool IsOverButton() const { return m_hover.part != PART_NONE; }

    // Reads the values again. Cheap enough to call a few times a second.
    void Refresh();

    // Paints the picture if needed. Call it before drawing starts.
    void Update(IDirect3DDevice9* pDevice);

    struct SQuad
    {
        IDirect3DTexture9* pTexture;
        float              x, y, w, h;
        bool               bPremultiplied;
    };
    // What to draw, bottom to top
    std::vector<SQuad> GetQuads() const;

private:
    enum EPart
    {
        PART_NONE,
        PART_TAB,
        PART_DEFAULTS,
        PART_CANCEL,
        PART_SAVE,
        PART_TOGGLE,
        PART_SLIDER,
        PART_PREVIOUS,
        PART_NEXT,
        PART_TEXT,
        PART_NEW_TEXT,
        PART_KEY,
        PART_KEY2,
        PART_SCROLLBAR,
    };
    struct SHit
    {
        EPart part = PART_NONE;
        int   iIndex = 0;  // tab or row
        bool  operator==(const SHit&) const = default;
    };
    struct SRect
    {
        float x, y, w, h;
        bool  Contains(float fX, float fY) const { return fX >= x && fX < x + w && fY >= y && fY < y + h; }
    };
    struct SRowRects
    {
        SRect control;   // toggle, slider track, text field or first key
        SRect second;    // next button, new text button or second key
        SRect previous;  // choice only: previous button
    };

    SHit      HitTest(float fX, float fY) const;
    SRowRects GetRowRects(size_t uiRow) const;
    float     GetRowTop(size_t uiRow) const;
    float     GetContentHeight() const;
    float     GetMaxScroll() const;
    SRect     GetTabRect(int iTab) const;
    SRect     GetFooterRect(EPart part) const;
    SRect     GetScrollThumb() const;
    float     GetListBottom() const { return m_iHeight - 124.0f; }
    void      DragSlider(float fX);
    void      ScrollTo(float fScroll);

    bool CreateSurface();
    void ReleaseSurface();
    void LoadTitle(IDirect3DDevice9* pDevice, const char* szFile, IDirect3DTexture9*& pTexture);
    void Paint();
    void PaintRow(size_t uiRow);
    void PaintKeyQuestion();
    void Shape(const SRect& rect, float fRadius, float fSkew, unsigned long rgb, float fAlpha = 1);
    int  Text(const std::string& str, HFONT__* hFont, unsigned long rgb, const SRect& rect, int iAlign, float fSkew = 0);

    IMajorRpSettingsModel&           m_model;
    std::string                      m_strFontDir;
    std::string                      m_strImageDir;
    std::vector<std::string>         m_pages;
    std::vector<SMajorRpSettingsRow> m_rows;
    int                              m_iPage = 0;
    float                            m_fScroll = 0;
    bool                             m_bOpen = false;

    SHit  m_hover;
    SHit  m_drag;
    float m_fMouseX = -1;
    float m_fMouseY = -1;
    float m_fDragOffset = 0;

    int                                   m_iTextRow = -1;  // row of the text field that takes the keyboard
    bool                                  m_bCaret = false;
    std::chrono::steady_clock::time_point m_caretTime;
    std::chrono::steady_clock::time_point m_refreshTime;

    std::string m_strKeyFor;
    bool        m_bKeyIsAxis = false;

    // Place of the window in the scene
    float m_fX = 110;
    float m_fY = 130;
    int   m_iWidth = 1700;
    int   m_iHeight = 880;

    bool               m_bDirty = true;
    IDirect3DTexture9* m_pTexture = nullptr;
    IDirect3DTexture9* m_pTitle = nullptr;
    IDirect3DTexture9* m_pKeyTitle = nullptr;
    HDC__*             m_hDC = nullptr;
    HBITMAP__*         m_hBitmap = nullptr;
    void*              m_hOldBitmap = nullptr;
    unsigned long*     m_pPixels = nullptr;
    SRect              m_clip{};
    HFONT__*           m_hTabFont = nullptr;
    HFONT__*           m_hButtonFont = nullptr;
    HFONT__*           m_hFont = nullptr;
    HFONT__*           m_hStrongFont = nullptr;
    HFONT__*           m_hHeaderFont = nullptr;
};
