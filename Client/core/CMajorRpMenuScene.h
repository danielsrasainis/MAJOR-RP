/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpMenuScene.h
 *  PURPOSE:     Living main menu: the menu picture itself is the menu and the
 *               helicopter's searchlight points at the selected word
 *
 *****************************************************************************/

#pragma once

#include <array>
#include <chrono>
#include <string>
#include <vector>
#include "CMajorRpEndScreen.h"

class CMajorRpSettingsView;

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// All coordinates are "scene pixels": the menu picture is 1920x1080, whatever the screen resolution is.
// The class draws into a texture of that size and knows nothing about the GUI, so it can be tested on its own.
class CMajorRpMenuScene
{
public:
    static constexpr int WIDTH = 1920;
    static constexpr int HEIGHT = 1080;

    enum class EConnectState
    {
        NONE,
        CONNECTING,
        ENTERING,
    };

    // strImageDir / strSoundDir end with a backslash
    CMajorRpMenuScene(std::string strImageDir, std::string strSoundDir);
    ~CMajorRpMenuScene();
    CMajorRpMenuScene(const CMajorRpMenuScene&) = delete;
    CMajorRpMenuScene& operator=(const CMajorRpMenuScene&) = delete;

    bool LoadTextures(IDirect3DDevice9* pDevice);

    // The part of the scene that is on the screen (it is cropped on screens that are not 16:9). The words move
    // so they are never cut off.
    void SetVisibleArea(float fLeft, float fTop, float fRight, float fBottom);

    // iHovered: 0 = PLAY / CONTINUE, 1 = SETTINGS, 2 = QUIT, -1 = nothing (the searchlight goes out)
    void SetState(bool bInGame, EConnectState connectState, int iHovered);

    // Item at a scene position, or -1. Besides the words, the car, the skyscraper and the bridge can be clicked.
    int HitTest(float fX, float fY) const;

    // Disconnect screen (banned, kicked, ...) instead of the words. While it is shown, HitTest returns the number of
    // the button and SetState's iHovered means that too.
    enum class EButton
    {
        NONE,
        RECONNECT,
        MAIN_MENU,
        QUIT,
        DISCORD,
    };
    // strFontDir ends with a backslash
    void    ShowEndScreen(const SMajorRpEndScreen& screen, const std::string& strFontDir);
    void    CloseEndScreen();
    int     GetEndScreen() const { return m_endScreen.type; }
    bool    IsEndScreenVisible() const { return m_endScreen.type != SMajorRpEndScreen::NONE; }
    EButton GetButton(int iItem) const;

    // The settings window. While it is open the words are gone and HitTest finds nothing. nullptr = none
    void SetSettingsView(CMajorRpSettingsView* pView) { m_pSettingsView = pView; }

    // Centre of the free line below PLAY, for the status text
    void GetStatusPosition(float& fX, float& fY) const;

    void BeginQuit();
    bool IsQuitting() const { return m_bQuitting; }
    bool IsQuitFinished() const;

    void Render(IDirect3DDevice9* pDevice, IDirect3DTexture9* pTarget);

    // Sounds. fVolume 0..1
    void PlayHoverSound(float fVolume);
    void PlayClickSound(int iItem, float fVolume);

private:
    enum ETexture
    {
        TEX_SCENE,
        TEX_NIGHT,
        TEX_WINDOWS,
        TEX_HELICOPTER,
        TEX_GLOW,
        TEX_DISC,
        TEX_BEAM,
        TEX_WORDS,  // for every word: normal, lit
        TEX_TITLES = TEX_WORDS + 12,
        TEX_BUTTONS = TEX_TITLES + 6,  // for every button: normal, hovered
        TEX_COUNT = TEX_BUTTONS + 12,
    };

    enum EBlend
    {
        BLEND_NONE,
        BLEND_ALPHA,
        BLEND_PREMULTIPLIED,
        BLEND_ADD,
        BLEND_SCREEN,
    };

    struct SVertex
    {
        float         x, y, z, rhw;
        unsigned long color;
        float         u, v;    // picture
        float         u2, v2;  // mask (only used for the lit spot)
    };

    int  GetWord(int iItem) const;
    void GetButtonRect(int iItem, float& x, float& y, float& w, float& h) const;
    void DrawEndScreen();
    void DrawSettings();
    bool IsSettingsOpen() const;
    bool CreatePanel();
    void Advance();
    void SetBlend(EBlend blend);
    void Quad(ETexture texture, float x, float y, float w, float h, unsigned long color, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
    void Glow(float x, float y, float fRadius, unsigned long rgb, float fAlpha);
    void DrawCity();
    void DrawCar();
    void DrawBridge();
    void DrawBeam();
    void DrawWord(int iItem, float fLight);
    void DrawHelicopter();
    void PlaySoundFile(const char* szName, float fVolume);

    std::string                               m_strImageDir;
    std::string                               m_strSoundDir;
    std::array<IDirect3DTexture9*, TEX_COUNT> m_textures{};
    IDirect3DDevice9*                         m_pDevice = nullptr;  // only valid while rendering

    bool          m_bInGame = false;
    EConnectState m_connectState = EConnectState::NONE;
    int           m_iSelected = 0;
    bool          m_bLightOn = false;  // something is hovered or happening
    float         m_fShiftX = 0;
    float         m_fShiftY = 0;

    CMajorRpSettingsView*                 m_pSettingsView = nullptr;
    SMajorRpEndScreen                     m_endScreen;
    std::string                           m_strFontDir;
    std::chrono::steady_clock::time_point m_endScreenTime;
    IDirect3DTexture9*                    m_pPanel = nullptr;  // the dark box with the text
    bool                                  m_bPanelDirty = false;
    int                                   m_iPanelHeight = 0;
    int                                   m_iHoveredButton = -1;
    float                                 m_fEndShiftX = 0;
    float                                 m_fEndShiftY = 0;
    float                                 m_fNight = 1;

    std::chrono::steady_clock::time_point m_startTime;
    std::chrono::steady_clock::time_point m_quitTime;
    bool                                  m_bQuitting = false;
    float                                 m_fTime = 0;

    // Animated values
    std::array<float, 3> m_light{};
    float                m_fPower = 0;  // of the searchlight
    float                m_fBeamX = 1400;
    float                m_fBeamY = 900;
    float                m_fBeamRadius = 300;
    float                m_fHeliX = 0;
    float                m_fHeliY = 0;

    std::vector<char> m_sound;  // the playing sound; Windows reads from it while it plays
};
