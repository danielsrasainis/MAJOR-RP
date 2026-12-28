/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CSettings_MajorRp.cpp
 *  PURPOSE:     Connects the settings window of the living menu to the options
 *
 *  The controls of the stock settings window still exist, but nobody sees them: they hold the values. A click in the
 *  new window changes the hidden control and calls its stock handler, so LoadData and SaveData know nothing about it.
 *
 *  Danex 2026-12-28: only what players of our one server need. Options that aren't listed here keep their value.
 *
 *****************************************************************************/

#include "StdInc.h"
#include "majorrp_config.h"
#include "CMajorRpMenuScene.h"
#include <game/CGame.h>
#include <game/CSettings.h>
#include <algorithm>
#include <cmath>

namespace
{
    enum EPage
    {
        PAGE_GAME,
        PAGE_VIDEO,
        PAGE_AUDIO,
        PAGE_BINDS,
        PAGE_CONTROLS,
        PAGE_GAMEPAD,
    };

    enum EOption
    {
        OPTION_NICK,
        OPTION_SCREEN_UPLOAD,
        OPTION_EXTERNAL_SOUNDS,
        OPTION_SAVE_PHOTOS,
        OPTION_DISCORD,
        OPTION_FLASH_WINDOW,
        OPTION_NOTIFICATIONS,

        OPTION_RESOLUTION,
        OPTION_WINDOWED,
        OPTION_FULLSCREEN_MODE,
        OPTION_DEVICE_DIALOG,
        OPTION_VSYNC,
        OPTION_ASPECT_RATIO,
        OPTION_FOV,
        OPTION_DRAW_DISTANCE,
        OPTION_FX_QUALITY,
        OPTION_ANTI_ALIASING,
        OPTION_ANISOTROPIC,
        OPTION_VOLUMETRIC_SHADOWS,
        OPTION_PED_SHADOWS,
        OPTION_GRASS,
        OPTION_HEAT_HAZE,
        OPTION_TYRE_SMOKE,
        OPTION_BLUR,
        OPTION_CORONA_REFLECTIONS,
        OPTION_DETAILED_VEHICLES,
        OPTION_DETAILED_PEDS,
        OPTION_GAME_BRIGHTNESS,
        OPTION_GAMMA,
        OPTION_BRIGHTNESS,
        OPTION_CONTRAST,
        OPTION_SATURATION,

        OPTION_MASTER_VOLUME,
        OPTION_RADIO_VOLUME,
        OPTION_SFX_VOLUME,
        OPTION_SERVER_VOLUME,
        OPTION_VOICE_VOLUME,
        OPTION_MUTE_MINIMIZED,

        OPTION_MOUSE_SENSITIVITY,
        OPTION_AIM_SAME_AS_MOUSE,
        OPTION_AIM_SENSITIVITY,
        OPTION_INVERT_MOUSE,
        OPTION_STEER_WITH_MOUSE,
        OPTION_FLY_WITH_MOUSE,

        OPTION_CLASSIC_CONTROLS,
        OPTION_GAMEPAD,
        OPTION_VIBRATION,
        OPTION_STICK_DEAD_ZONE,
        OPTION_STICK_SATURATION,
        OPTION_TRIGGER_DEAD_ZONE,
        OPTION_TRIGGER_SATURATION,

        OPTION_AXES = 100,   // + number of the axis
        OPTION_BINDS = 200,  // + row in the list of binds
    };

    constexpr int DEAD_ZONE_MAX = 49;  // same limits as in CJoystickManager
    constexpr int SATURATION_MAX = 200;
    constexpr int FOV_STEPS = 4;  // 70, 75, 80, 85, 90

    // The four picture adjustments go from 0.5 to 2, 1 = unchanged
    constexpr float PICTURE_MIN = 0.5f;
    constexpr float PICTURE_MAX = 2.0f;
    constexpr float PICTURE_NEUTRAL = (1 - PICTURE_MIN) / (PICTURE_MAX - PICTURE_MIN);

    using Row = SMajorRpSettingsRow;

    Row Header(const char* szText)
    {
        Row row;
        row.strLabel = szText;
        return row;
    }

    Row Toggle(int iId, const char* szLabel, CGUICheckBox* pCheckBox)
    {
        Row row;
        row.type = Row::TOGGLE;
        row.iId = iId;
        row.strLabel = szLabel;
        row.bOn = pCheckBox->GetSelected();
        row.bEnabled = pCheckBox->IsEnabled();
        return row;
    }

    Row Slider(int iId, const char* szLabel, float fValue)
    {
        Row row;
        row.type = Row::SLIDER;
        row.iId = iId;
        row.strLabel = szLabel;
        row.fValue = std::min(1.0f, std::max(0.0f, fValue));
        row.strValue = SString("%d%%", static_cast<int>(std::lround(row.fValue * 100)));
        return row;
    }

    Row Number(int iId, const char* szLabel, CGUIEdit* pEdit, int iMax, int iSteps)
    {
        const int iValue = std::min(iMax, std::max(0, atoi(pEdit->GetText().c_str())));
        Row       row = Slider(iId, szLabel, static_cast<float>(iValue) / iMax);
        row.iSteps = iSteps;
        row.strValue = SString("%d", iValue);
        return row;
    }

    // Some places select an item of a combo box, others only set the text, so go by the text
    int GetComboIndex(CGUIComboBox* pCombo)
    {
        const std::string strText = pCombo->GetText();
        for (int i = 0; i < static_cast<int>(pCombo->GetItemCount()); i++)
            if (strText == pCombo->GetItemText(i))
                return i;
        return -1;
    }

    Row Choice(int iId, const char* szLabel, CGUIComboBox* pCombo)
    {
        Row row;
        row.type = Row::CHOICE;
        row.iId = iId;
        row.strLabel = szLabel;
        row.strValue = pCombo->GetText();
        row.bEnabled = pCombo->GetItemCount() > 1;
        return row;
    }

    // Names of keys as the bind system writes them -> what players call them
    std::string GetKeyLabel(const char* szKey)
    {
        const std::string strKey = szKey ? szKey : "";
        if (strKey.empty() || strKey == " ")
            return "";
        static const std::pair<const char*, const char*> NAMES[] = {
            {"mouse1", "Left mouse"},
            {"mouse2", "Right mouse"},
            {"mouse3", "Middle mouse"},
            {"mouse4", "Mouse 4"},
            {"mouse5", "Mouse 5"},
            {"mouse_wheel_up", "Wheel up"},
            {"mouse_wheel_down", "Wheel down"},
            {"arrow_l", "Left arrow"},
            {"arrow_u", "Up arrow"},
            {"arrow_r", "Right arrow"},
            {"arrow_d", "Down arrow"},
            {"lshift", "Left Shift"},
            {"rshift", "Right Shift"},
            {"lctrl", "Left Ctrl"},
            {"rctrl", "Right Ctrl"},
            {"lalt", "Left Alt"},
            {"ralt", "Right Alt"},
            {"pgup", "Page Up"},
            {"pgdn", "Page Down"},
            {"capslock", "Caps Lock"},
            {"num_mul", "Num *"},
            {"num_add", "Num +"},
            {"num_sub", "Num -"},
            {"num_div", "Num /"},
            {"num_dec", "Num ."},
            {"num_enter", "Num Enter"},
        };
        for (const auto& [szName, szLabel] : NAMES)
            if (strKey == szName)
                return szLabel;
        if (strKey.compare(0, 4, "num_") == 0)
            return "Num " + strKey.substr(4);
        std::string strLabel = strKey;
        std::replace(strLabel.begin(), strLabel.end(), '_', ' ');
        strLabel[0] = static_cast<char>(toupper(static_cast<unsigned char>(strLabel[0])));
        return strLabel;
    }

    std::string GetClipboardLine()
    {
        std::string strText;
        if (!IsClipboardFormatAvailable(CF_TEXT) || !OpenClipboard(nullptr))
            return strText;
        if (HANDLE hData = GetClipboardData(CF_TEXT))
        {
            if (const char* szData = static_cast<const char*>(GlobalLock(hData)))
            {
                for (; *szData && strText.size() < MAX_PLAYER_NICK_LENGTH; szData++)
                    strText += *szData;
                GlobalUnlock(hData);
            }
        }
        CloseClipboard();
        return strText;
    }
}  // namespace

CMajorRpSettingsView* CSettings::MajorRpGetView()
{
    CMainMenu*         pMainMenu = CLocalGUI::GetSingleton().GetMainMenu();
    CMajorRpMenuScene* pScene = pMainMenu ? pMainMenu->MajorRpGetScene() : nullptr;
    if (!pScene)
        return nullptr;  // the menu is only a still picture: use the stock window
    if (!m_pMajorRpView)
    {
        m_pMajorRpView = std::make_unique<CMajorRpSettingsView>(*this, CalcMTASAPath("MTA\\cgui\\fonts\\"), CalcMTASAPath("MTA\\cgui\\images\\menu\\"));
        float fLeft, fTop, fRight, fBottom;
        pMainMenu->MajorRpGetVisibleArea(fLeft, fTop, fRight, fBottom);
        m_pMajorRpView->SetVisibleArea(fLeft, fTop, fRight, fBottom);
        pScene->SetSettingsView(m_pMajorRpView.get());
    }
    return m_pMajorRpView.get();
}

bool CSettings::MajorRpTakesInput() const
{
    if (!MajorRpIsOpen())
        return false;
    CLocalGUI& localGUI = CLocalGUI::GetSingleton();
    return !CCore::GetSingleton().MajorRpIsMessageBoxOpen() && !localGUI.IsConsoleVisible() && !localGUI.GetMainMenu()->GetQuestionWindow()->IsVisible();
}

bool CSettings::MajorRpProcessMessage(UINT uMsg, WPARAM wParam, float fX, float fY)
{
    switch (uMsg)
    {
        case WM_MOUSEMOVE:
            if (!(wParam & MK_LBUTTON))
                m_pMajorRpView->MouseUp();  // the button was released outside the game window
            m_pMajorRpView->MouseMove(fX, fY);
            return false;  // the GUI library moves the cursor

        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            m_pMajorRpView->MouseDown(fX, fY);
            return true;

        case WM_LBUTTONUP:
            m_pMajorRpView->MouseUp();
            return true;

        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            return true;

        case WM_MOUSEWHEEL:
            m_pMajorRpView->MouseWheel(static_cast<short>(HIWORD(wParam)) > 0 ? 1 : -1);
            return true;

        case WM_CHAR:
            if (wParam == 22)  // Ctrl+V
            {
                for (const char c : GetClipboardLine())
                    if (c > 32)
                        m_pMajorRpView->Character(c);
            }
            else
                m_pMajorRpView->Character(static_cast<wchar_t>(wParam));
            return true;

        case WM_KEYDOWN:
            return true;

        default:
            return false;
    }
}

std::vector<std::string> CSettings::MajorRpGetPages()
{
    return {"GAME", "VIDEO", "AUDIO", "BINDS", "CONTROLS", "GAMEPAD"};
}

std::vector<SMajorRpSettingsRow> CSettings::MajorRpGetRows(int iPage)
{
    std::vector<Row> rows;
    switch (iPage)
    {
        case PAGE_GAME:
        {
            Row nick;
            nick.type = Row::TEXT;
            nick.iId = OPTION_NICK;
            nick.strLabel = "Nick";
            nick.strValue = m_pEditNick->GetText();
            rows = {
                nick,
                Header("Server"),
                Toggle(OPTION_SCREEN_UPLOAD, "Allow screenshots for the server", m_pCheckBoxAllowScreenUpload),
                Toggle(OPTION_EXTERNAL_SOUNDS, "Sounds from the internet (radio)", m_pCheckBoxAllowExternalSounds),
                Toggle(OPTION_SAVE_PHOTOS, "Save photos taken with the camera", m_pPhotoSavingCheckbox),
                Header("Windows"),
                Toggle(OPTION_DISCORD, "Show on Discord that you play Portland RP", m_pCheckBoxAllowDiscordRPC),
                Toggle(OPTION_FLASH_WINDOW, "Flash the window when something needs you", m_pFlashWindow),
                Toggle(OPTION_NOTIFICATIONS, "Notifications while the game is minimized", m_pTrayBalloon),
            };
            break;
        }

        case PAGE_VIDEO:
        {
            rows.push_back(Header("Screen"));
            Row resolution = Choice(OPTION_RESOLUTION, "Resolution", m_pComboResolution);
            // "1920 x 1080 x 32": every mode has 32 bit colours, so that number says nothing
            const size_t uiDepth = resolution.strValue.rfind(" x 32");
            if (uiDepth != std::string::npos)
                resolution.strValue.resize(uiDepth);
            rows.push_back(resolution);
            rows.push_back(Toggle(OPTION_WINDOWED, "Windowed", m_pCheckBoxWindowed));
            if (!m_pCheckBoxWindowed->GetSelected())
                rows.push_back(Choice(OPTION_FULLSCREEN_MODE, "Fullscreen mode", m_pFullscreenStyleCombo));
            if (GetVideoModeManager()->IsMultiMonitor())
                rows.push_back(Toggle(OPTION_DEVICE_DIALOG, "Ask which monitor to use at the start", m_pCheckBoxDeviceSelectionDialog));
            rows.push_back(Toggle(OPTION_VSYNC, "V-Sync", m_pCheckBoxVSync));
            rows.push_back(Choice(OPTION_ASPECT_RATIO, "Aspect ratio", m_pComboAspectRatio));
            Row fov = Slider(OPTION_FOV, "Field of view", m_pFieldOfView->GetScrollPosition());
            fov.iSteps = FOV_STEPS;
            fov.strValue = SString("%d", 70 + 5 * static_cast<int>(std::lround(fov.fValue * FOV_STEPS)));
            rows.push_back(fov);
            rows.push_back(Slider(OPTION_DRAW_DISTANCE, "Draw distance", m_pDrawDistance->GetScrollPosition()));

            rows.push_back(Header("Quality"));
            rows.push_back(Choice(OPTION_FX_QUALITY, "FX quality", m_pComboFxQuality));
            rows.push_back(Choice(OPTION_ANTI_ALIASING, "Anti-aliasing", m_pComboAntiAliasing));
            if (m_iMaxAnisotropic > 0)
            {
                Row anisotropic = Slider(OPTION_ANISOTROPIC, "Anisotropic filtering", m_pAnisotropic->GetScrollPosition());
                anisotropic.iSteps = m_iMaxAnisotropic;
                const int iLevel = static_cast<int>(std::lround(anisotropic.fValue * m_iMaxAnisotropic));
                anisotropic.strValue = iLevel > 0 ? std::string(SString("%dx", 1 << iLevel)) : std::string("Off");
                rows.push_back(anisotropic);
            }
            rows.push_back(Toggle(OPTION_VOLUMETRIC_SHADOWS, "Volumetric shadows", m_pCheckBoxVolumetricShadows));
            rows.push_back(Toggle(OPTION_PED_SHADOWS, "Dynamic ped shadows", m_pCheckBoxDynamicPedShadows));
            rows.push_back(Toggle(OPTION_GRASS, "Grass", m_pCheckBoxGrass));
            rows.push_back(Toggle(OPTION_HEAT_HAZE, "Heat haze", m_pCheckBoxHeatHaze));
            rows.push_back(Toggle(OPTION_TYRE_SMOKE, "Tyre smoke", m_pCheckBoxTyreSmokeParticles));
            rows.push_back(Toggle(OPTION_BLUR, "Motion blur", m_pCheckBoxBlur));
            rows.push_back(Toggle(OPTION_CORONA_REFLECTIONS, "Light reflections on wet roads", m_pCheckBoxCoronaReflections));
            rows.push_back(Toggle(OPTION_DETAILED_VEHICLES, "Vehicles always in high detail", m_pCheckBoxHighDetailVehicles));
            rows.push_back(Toggle(OPTION_DETAILED_PEDS, "Peds always in high detail", m_pCheckBoxHighDetailPeds));

            rows.push_back(Header("Picture"));
            rows.push_back(Slider(OPTION_GAME_BRIGHTNESS, "Game brightness", m_pBrightness->GetScrollPosition()));
            const std::tuple<int, const char*, CGUICheckBox*, CGUIScrollBar*> picture[] = {
                {OPTION_BRIGHTNESS, "Brightness", m_pBorderlessBrightnessToggle, m_pBorderlessBrightness},
                {OPTION_CONTRAST, "Contrast", m_pBorderlessContrastToggle, m_pBorderlessContrast},
                {OPTION_SATURATION, "Saturation", m_pBorderlessSaturationToggle, m_pBorderlessSaturation},
                {OPTION_GAMMA, "Gamma", m_pBorderlessGammaToggle, m_pBorderlessGamma},
            };
            for (const auto& [iId, szLabel, pToggle, pScrollBar] : picture)
            {
                // Switched off is the same as "unchanged"
                Row row = Slider(iId, szLabel, pToggle->GetSelected() ? pScrollBar->GetScrollPosition() : PICTURE_NEUTRAL);
                row.strValue = SString("%d%%", static_cast<int>(std::lround((PICTURE_MIN + row.fValue * (PICTURE_MAX - PICTURE_MIN)) * 100)));
                row.iSteps = 30;  // 5% each, so 100% can be hit
                rows.push_back(row);
            }
            break;
        }

        case PAGE_AUDIO:
            rows = {
                Header("Volume"),
                Slider(OPTION_MASTER_VOLUME, "Master volume", m_pAudioMasterVolume->GetScrollPosition()),
                Slider(OPTION_SFX_VOLUME, "Game sounds", m_pAudioSFXVolume->GetScrollPosition()),
                Slider(OPTION_SERVER_VOLUME, "Server sounds", m_pAudioMTAVolume->GetScrollPosition()),
                Slider(OPTION_RADIO_VOLUME, "GTA radio", m_pAudioRadioVolume->GetScrollPosition()),
                Slider(OPTION_VOICE_VOLUME, "Voice chat", m_pAudioVoiceVolume->GetScrollPosition()),
                Header("Windows"),
                Toggle(OPTION_MUTE_MINIMIZED, "Mute while the game is minimized", m_pCheckBoxMuteMaster),
            };
            break;

        case PAGE_BINDS:
            for (int i = 0; i < m_pBindsList->GetRowCount(); i++)
            {
                Row row;
                row.strLabel = m_pBindsList->GetItemText(i, m_hBind);
                const std::string strKey = m_pBindsList->GetItemText(i, m_hPriKey);
                if (strKey.empty())
                {
                    // A title. Rows without a key have a space there
                    if (row.strLabel.empty() || row.strLabel == " ")
                        continue;
                    if (!rows.empty() && rows.back().type == Row::HEADER)
                        rows.pop_back();
                    rows.push_back(row);
                    continue;
                }
                row.type = Row::KEYS;
                row.iId = OPTION_BINDS + i;
                row.strValue = GetKeyLabel(strKey.c_str());
                row.strValue2 = GetKeyLabel(m_pBindsList->GetItemText(i, m_hSecKeys[0]));
                row.bSecondKey = true;
                rows.push_back(row);
            }
            if (!rows.empty() && rows.back().type == Row::HEADER)
                rows.pop_back();
            break;

        case PAGE_CONTROLS:
        {
            Row aim = Slider(OPTION_AIM_SENSITIVITY, "Vertical aim sensitivity", m_pVerticalAimSensitivity->GetScrollPosition());
            aim.bEnabled = !m_pCheckboxVerticalAimSensitivity->GetSelected();
            rows = {
                Header("Mouse"),
                Slider(OPTION_MOUSE_SENSITIVITY, "Mouse sensitivity", m_pMouseSensitivity->GetScrollPosition()),
                Toggle(OPTION_AIM_SAME_AS_MOUSE, "Aim with the same sensitivity", m_pCheckboxVerticalAimSensitivity),
                aim,
                Toggle(OPTION_INVERT_MOUSE, "Invert mouse vertically", m_pInvertMouse),
                Toggle(OPTION_STEER_WITH_MOUSE, "Steer with the mouse", m_pSteerWithMouse),
                Toggle(OPTION_FLY_WITH_MOUSE, "Fly with the mouse", m_pFlyWithMouse),
            };
            break;
        }

        case PAGE_GAMEPAD:
        {
            Row classic;
            classic.type = Row::TOGGLE;
            classic.iId = OPTION_CLASSIC_CONTROLS;
            classic.strLabel = "Play with a gamepad (classic controls)";
            classic.bOn = m_pClassicControls->GetSelected();
            Row gamepad = Choice(OPTION_GAMEPAD, "Gamepad", m_pJoypadDeviceCombo);
            if (gamepad.strValue.empty())
                gamepad.strValue = "Not connected";
            rows = {
                classic,
                gamepad,
                Toggle(OPTION_VIBRATION, "Vibration", m_pCheckBoxJoypadVibration),
                Header("Sticks and triggers"),
                Number(OPTION_STICK_DEAD_ZONE, "Stick dead zone", m_pEditDeadzone, DEAD_ZONE_MAX, DEAD_ZONE_MAX),
                Number(OPTION_STICK_SATURATION, "Stick saturation", m_pEditSaturation, SATURATION_MAX, SATURATION_MAX / 2),
                Number(OPTION_TRIGGER_DEAD_ZONE, "Trigger dead zone", m_pEditTriggerDeadzone, DEAD_ZONE_MAX, DEAD_ZONE_MAX),
                Number(OPTION_TRIGGER_SATURATION, "Trigger saturation", m_pEditTriggerSaturation, SATURATION_MAX, SATURATION_MAX / 2),
                Header("Axes"),
            };
            // Same order as the buttons of the stock window
            static const char* const AXES[] = {"Left stick left",   "Left stick right", "Left stick up",    "Left stick down", "Right stick left",
                                               "Right stick right", "Right stick up",   "Right stick down", "Accelerate",      "Brake"};
            for (int i = 0; i < static_cast<int>(std::min(m_pJoypadButtons.size(), std::size(AXES))); i++)
            {
                Row row;
                row.type = Row::KEYS;
                row.iId = OPTION_AXES + i;
                row.strLabel = AXES[i];
                row.strValue = m_pJoypadButtons[i]->GetText();
                rows.push_back(row);
            }
            break;
        }

        default:
            break;
    }
    return rows;
}

void CSettings::MajorRpSetToggle(int iId, bool bOn)
{
    using Handler = bool (CSettings::*)(CGUIElement*);
    const std::tuple<int, CGUICheckBox*, Handler> toggles[] = {
        {OPTION_SCREEN_UPLOAD, m_pCheckBoxAllowScreenUpload, &CSettings::OnAllowScreenUploadClick},
        {OPTION_EXTERNAL_SOUNDS, m_pCheckBoxAllowExternalSounds, &CSettings::OnAllowExternalSoundsClick},
        {OPTION_SAVE_PHOTOS, m_pPhotoSavingCheckbox, nullptr},
        {OPTION_DISCORD, m_pCheckBoxAllowDiscordRPC, &CSettings::OnAllowDiscordRPC},
        {OPTION_FLASH_WINDOW, m_pFlashWindow, nullptr},
        {OPTION_NOTIFICATIONS, m_pTrayBalloon, nullptr},
        {OPTION_WINDOWED, m_pCheckBoxWindowed, &CSettings::OnWindowedClick},
        {OPTION_DEVICE_DIALOG, m_pCheckBoxDeviceSelectionDialog, nullptr},
        {OPTION_VSYNC, m_pCheckBoxVSync, &CSettings::OnVSyncClick},
        {OPTION_VOLUMETRIC_SHADOWS, m_pCheckBoxVolumetricShadows, &CSettings::OnVolumetricShadowsClick},
        {OPTION_PED_SHADOWS, m_pCheckBoxDynamicPedShadows, nullptr},
        {OPTION_GRASS, m_pCheckBoxGrass, nullptr},
        {OPTION_HEAT_HAZE, m_pCheckBoxHeatHaze, nullptr},
        {OPTION_TYRE_SMOKE, m_pCheckBoxTyreSmokeParticles, nullptr},
        {OPTION_BLUR, m_pCheckBoxBlur, nullptr},
        {OPTION_CORONA_REFLECTIONS, m_pCheckBoxCoronaReflections, nullptr},
        {OPTION_DETAILED_VEHICLES, m_pCheckBoxHighDetailVehicles, nullptr},
        {OPTION_DETAILED_PEDS, m_pCheckBoxHighDetailPeds, nullptr},
        {OPTION_MUTE_MINIMIZED, m_pCheckBoxMuteMaster, &CSettings::OnMasterMuteMinimizedChanged},
        {OPTION_AIM_SAME_AS_MOUSE, m_pCheckboxVerticalAimSensitivity, &CSettings::OnMouseAimingClick},
        {OPTION_INVERT_MOUSE, m_pInvertMouse, nullptr},
        {OPTION_STEER_WITH_MOUSE, m_pSteerWithMouse, nullptr},
        {OPTION_FLY_WITH_MOUSE, m_pFlyWithMouse, nullptr},
        {OPTION_VIBRATION, m_pCheckBoxJoypadVibration, &CSettings::OnJoypadVibrationClick},
    };
    for (const auto& [iOption, pCheckBox, pHandler] : toggles)
    {
        if (iOption != iId)
            continue;
        pCheckBox->SetSelected(bOn);
        if (pHandler)
            (this->*pHandler)(pCheckBox);
        return;
    }
    if (iId == OPTION_CLASSIC_CONTROLS)
        (bOn ? m_pClassicControls : m_pStandardControls)->SetSelected(true);  // the other one of the group goes off
}

void CSettings::MajorRpSetSlider(int iId, float fValue)
{
    // Moving a hidden scroll bar calls its stock handler
    const std::pair<int, CGUIScrollBar*> scrollBars[] = {
        {OPTION_FOV, m_pFieldOfView},
        {OPTION_DRAW_DISTANCE, m_pDrawDistance},
        {OPTION_ANISOTROPIC, m_pAnisotropic},
        {OPTION_GAME_BRIGHTNESS, m_pBrightness},
        {OPTION_MASTER_VOLUME, m_pAudioMasterVolume},
        {OPTION_RADIO_VOLUME, m_pAudioRadioVolume},
        {OPTION_SFX_VOLUME, m_pAudioSFXVolume},
        {OPTION_SERVER_VOLUME, m_pAudioMTAVolume},
        {OPTION_VOICE_VOLUME, m_pAudioVoiceVolume},
        {OPTION_MOUSE_SENSITIVITY, m_pMouseSensitivity},
        {OPTION_AIM_SENSITIVITY, m_pVerticalAimSensitivity},
    };
    for (const auto& [iOption, pScrollBar] : scrollBars)
        if (iOption == iId)
            pScrollBar->SetScrollPosition(fValue);

    const std::tuple<int, CGUIScrollBar*, CGUICheckBox*> picture[] = {
        {OPTION_GAMMA, m_pBorderlessGamma, m_pBorderlessGammaToggle},
        {OPTION_BRIGHTNESS, m_pBorderlessBrightness, m_pBorderlessBrightnessToggle},
        {OPTION_CONTRAST, m_pBorderlessContrast, m_pBorderlessContrastToggle},
        {OPTION_SATURATION, m_pBorderlessSaturation, m_pBorderlessSaturationToggle},
    };
    for (const auto& [iOption, pScrollBar, pToggle] : picture)
    {
        if (iOption != iId)
            continue;
        pScrollBar->SetScrollPosition(fValue);
        pToggle->SetSelected(std::fabs(fValue - PICTURE_NEUTRAL) > 0.01f);
        MajorRpUsePictureAdjustments();
    }

    const std::tuple<int, CGUIEdit*, int> numbers[] = {
        {OPTION_STICK_DEAD_ZONE, m_pEditDeadzone, DEAD_ZONE_MAX},
        {OPTION_STICK_SATURATION, m_pEditSaturation, SATURATION_MAX},
        {OPTION_TRIGGER_DEAD_ZONE, m_pEditTriggerDeadzone, DEAD_ZONE_MAX},
        {OPTION_TRIGGER_SATURATION, m_pEditTriggerSaturation, SATURATION_MAX},
    };
    for (const auto& [iOption, pEdit, iMax] : numbers)
        if (iOption == iId)
            pEdit->SetText(SString("%d", static_cast<int>(std::lround(fValue * iMax))));
}

// Stock has a switch for each of the four and two more for windowed and fullscreen. Here a moved slider just works.
void CSettings::MajorRpUsePictureAdjustments()
{
    const bool bUsed = m_pBorderlessGammaToggle->GetSelected() || m_pBorderlessBrightnessToggle->GetSelected() || m_pBorderlessContrastToggle->GetSelected() ||
                       m_pBorderlessSaturationToggle->GetSelected();
    m_pCheckBoxApplyBorderless->SetSelected(bUsed);
    m_pCheckBoxApplyFullscreen->SetSelected(bUsed);
    OnBorderlessApplyBorderlessClicked(nullptr);
    OnBorderlessApplyFullscreenClicked(nullptr);
    OnBorderlessGammaToggleClicked(nullptr);
    OnBorderlessBrightnessToggleClicked(nullptr);
    OnBorderlessContrastToggleClicked(nullptr);
    OnBorderlessSaturationToggleClicked(nullptr);
}

void CSettings::MajorRpStepChoice(int iId, int iDirection)
{
    const std::pair<int, CGUIComboBox*> combos[] = {
        {OPTION_RESOLUTION, m_pComboResolution}, {OPTION_FULLSCREEN_MODE, m_pFullscreenStyleCombo}, {OPTION_ASPECT_RATIO, m_pComboAspectRatio},
        {OPTION_FX_QUALITY, m_pComboFxQuality},  {OPTION_ANTI_ALIASING, m_pComboAntiAliasing},      {OPTION_GAMEPAD, m_pJoypadDeviceCombo},
    };
    for (const auto& [iOption, pCombo] : combos)
    {
        const int iItems = static_cast<int>(pCombo->GetItemCount());
        if (iOption != iId || iItems == 0)
            continue;
        // The list of resolutions starts with the biggest one: the right arrow still means "more"
        const int iStep = iId == OPTION_RESOLUTION ? -iDirection : iDirection;
        const int iOld = GetComboIndex(pCombo);
        const int iNew = iOld < 0 ? 0 : (iOld + iStep + iItems) % iItems;
        pCombo->SetSelectedItemByIndex(iNew);
        if (iId == OPTION_FX_QUALITY)
            OnFxQualityChanged(pCombo);
        else if (iId == OPTION_GAMEPAD)
            OnJoypadDeviceChanged(pCombo);
    }
}

void CSettings::MajorRpSetText(int iId, const std::string& strText)
{
    if (iId == OPTION_NICK && strText.size() <= MAX_PLAYER_NICK_LENGTH)
        m_pEditNick->SetText(strText.c_str());
}

void CSettings::MajorRpNewText(int iId)
{
    if (iId == OPTION_NICK)
        OnNickButtonClick(nullptr);
}

void CSettings::MajorRpBindKey(int iId, int iColumn)
{
    if (iId >= OPTION_BINDS)
    {
        const int     iRow = iId - OPTION_BINDS;
        CGUIListItem* pItem = m_pBindsList->GetItem(iRow, iColumn ? m_hSecKeys[0] : m_hPriKey);
        if (!pItem)
            return;
        // Same as OnBindsListClick, but without its message box
        m_uiCaptureKey = 0;
        m_pSelectedBind = pItem;
        m_bCaptureKey = true;
        m_pMajorRpView->ShowKeyQuestion(m_pBindsList->GetItemText(iRow, m_hBind), false);
    }
    else if (iId >= OPTION_AXES && GetJoystickManager()->BindNextUsedAxisToOutput(iId - OPTION_AXES))
    {
        m_bCaptureAxis = true;
        m_pMajorRpView->ShowKeyQuestion("Gamepad axis", true);
    }
}

void CSettings::MajorRpLoadDefaults(int iPage)
{
    switch (iPage)
    {
        case PAGE_GAME:
            // The nick stays
            for (CGUICheckBox* pCheckBox : {m_pCheckBoxAllowScreenUpload, m_pCheckBoxAllowExternalSounds, m_pPhotoSavingCheckbox, m_pCheckBoxAllowDiscordRPC,
                                            m_pFlashWindow, m_pTrayBalloon})
                pCheckBox->SetSelected(true);
            break;

        case PAGE_VIDEO:
        {
            // The stock button also changes the resolution to the first one in the list, which is the smallest
            int  iVideoMode, iFullscreenStyle;
            bool bWindowed, bMinimize;
            GetVideoModeManager()->GetNextVideoMode(iVideoMode, bWindowed, bMinimize, iFullscreenStyle);
            OnPostFXDefaultClick(nullptr);
            OnVideoDefaultClick(nullptr);
            GetVideoModeManager()->SetVideoMode(iVideoMode, false, false, FULLSCREEN_STANDARD);
            UpdateVideoTab();
            break;
        }

        case PAGE_AUDIO:
            OnAudioDefaultClick(nullptr);
            break;

        case PAGE_BINDS:
            OnBindsDefaultClick(nullptr);
            break;

        case PAGE_CONTROLS:
            m_pMouseSensitivity->SetScrollPosition(0.5f);
            m_pVerticalAimSensitivity->SetScrollPosition(0.5f);
            for (CGUICheckBox* pCheckBox : {m_pInvertMouse, m_pSteerWithMouse, m_pFlyWithMouse, m_pCheckboxVerticalAimSensitivity})
                pCheckBox->SetSelected(false);
            OnMouseAimingClick(nullptr);
            break;

        case PAGE_GAMEPAD:
            GetJoystickManager()->SetDefaults();
            m_pStandardControls->SetSelected(true);
            m_JoypadSettingsRevision = -1;
            UpdateJoypadTab();
            break;

        default:
            break;
    }
}

void CSettings::MajorRpSave()
{
    OnOKButtonClick(nullptr);  // stays open if the nick is not valid
}

void CSettings::MajorRpCancel()
{
    for (const auto& [szName, strValue] : m_majorRpOldValues)
        CVARS_SET(szName, strValue);
    RefreshBorderlessDisplayCalibration();
    OnCancelButtonClick(nullptr);
}

void CSettings::MajorRpSound(bool bClick)
{
    CMajorRpMenuScene* pScene = CLocalGUI::GetSingleton().GetMainMenu()->MajorRpGetScene();
    if (!pScene)
        return;
    const float fVolume = CVARS_GET_VALUE<float>("mastervolume") * CVARS_GET_VALUE<float>("mtavolume");
    if (bClick)
        pScene->PlayClickSound(1, fVolume);
    else
        pScene->PlayHoverSound(fVolume);
}
