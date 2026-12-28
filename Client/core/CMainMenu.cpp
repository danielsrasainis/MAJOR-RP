/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMainMenu.cpp
 *  PURPOSE:     2D Main menu graphical user interface
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include "majorrp_config.h"
#include <game/CAudioEngine.h>
#include <game/CGame.h>
#include "CNewsBrowser.h"
#include "CLanguageSelector.h"
#include "CDiscordRichPresence.h"
#if MAJORRP_MENU_SCENE
    #include "CMajorRpMenuScene.h"
#endif

#define NATIVE_RES_X 1280.0f
#define NATIVE_RES_Y 1024.0f

#define NATIVE_BG_X 1280.0f
#define NATIVE_BG_Y 649.0f

#define NATIVE_LOGO_X 1058.0f
#define NATIVE_LOGO_Y 540.0f

#define CORE_MTA_MENUITEMS_START_X 0.168
#define MAJORRP_MENU_CENTER_X      0.5f  // MAJOR RP: menu items centred under the logo

#define CORE_MTA_BG_MAX_ALPHA \
    1.00f  // ACHTUNG: Set to 1 for now due to GTA main menu showing through (no delay inserted between Entering game... and loading screen)
#define CORE_MTA_BG_INGAME_ALPHA 1.00f  // MAJOR RP: was 0.90; fully cover the game and server GUI behind the ESC menu
#define CORE_MTA_FADER           0.05f  // 1/20
#define CORE_MTA_FADER_CREDITS   0.01f

#if MAJORRP_MENU_V2
// MAJOR RP: pill buttons, subtle grow + highlight fade on hover
#define CORE_MTA_HOVER_SCALE  1.0f
#define CORE_MTA_NORMAL_SCALE 0.94f
#define CORE_MTA_HOVER_ALPHA  1.0f
#define CORE_MTA_NORMAL_ALPHA 0.92f
#define MAJORRP_MENU_IMAGE_SCALE 0.5f  // button images are drawn at 2x for sharpness
#define MAJORRP_UNHOVER_SPEED    0.5f
    #define MAJORRP_MENU_ICON_SLIDE 0.018f  // icon moves left by this part of the button width on hover
    #define MAJORRP_SOUND_HOVER     3       // GTA frontend "highlight"
    #define MAJORRP_SOUND_CLICK     1       // GTA frontend "select"
#else
#define CORE_MTA_HOVER_SCALE  1.0f
#define CORE_MTA_NORMAL_SCALE 0.6f
#define CORE_MTA_HOVER_ALPHA  1.0f
#define CORE_MTA_NORMAL_ALPHA 0.6f
#endif

#if MAJORRP_MENU_TILES
// Portland RP: tile row geometry (fractions of the 1280x1024 menu canvas; the tile images come from
// project-files portland-ui/menu-buttons/build-tools/make_tiles.py). At 1080p: tiles 210x190 px, 26 px apart,
// row centred 830 px from the top, so the row sits low over the water and leaves the painted logo free.
    #define MAJORRP_TILE_PITCH_X 0.17481f  // centre-to-centre distance, part of the canvas width
    #define MAJORRP_TILE_ROW_Y   0.7685f   // row centre, part of the canvas height
    #define MAJORRP_TILE_BODY_X  0.905f    // visible tile inside the image (the rest is shadow room)
    #define MAJORRP_TILE_BODY_Y  0.900f
    #define MAJORRP_TILE_ICON_LIFT 0.025f  // icon moves up by this part of the tile height on hover
    // Spinner spot (the dark circle) inside menu_connecting.png / menu_entering.png
    #define MAJORRP_SPINNER_X 0.3708f
    #define MAJORRP_SPINNER_Y 0.2254f
    #define MAJORRP_SPINNER_W 0.2584f
    #define MAJORRP_SPINNER_H 0.2843f
#endif

#define CORE_MTA_HIDDEN_ALPHA   0.0f
#define CORE_MTA_DISABLED_ALPHA 0.4f
#define CORE_MTA_ENABLED_ALPHA  1.0f

#define CORE_MTA_ANIMATION_TIME_IN  200
#define CORE_MTA_ANIMATION_TIME_OUT 100
#define CORE_MTA_MOVE_ANIM_TIME     600

#if MAJORRP_MENU_SCENE
    // Portland RP: still picture of the living menu, only seen if the graphics card can't draw the scene
    #define CORE_MTA_STATIC_BG "cgui\\images\\menu\\still.jpg"
#else
    #define CORE_MTA_STATIC_BG "cgui\\images\\background.jpg"  // Portland RP: the one menu picture
#endif
#define CORE_MTA_LOGO      "cgui\\images\\background_logo.png"
#define CORE_MTA_FILLER    "cgui\\images\\mta_filler.png"
#define CORE_MTA_VERSION   "cgui\\images\\version.png"

static const SColor headlineColors[] = {SColorRGBA(233, 234, 106, 255), SColorRGBA(233 / 6 * 4, 234 / 6 * 4, 106 / 6 * 4, 255),
                                        SColorRGBA(233 / 7 * 3, 234 / 7 * 3, 106 / 7 * 3, 255)};

// Improve alignment with magical mystery values!
static const int       BODGE_FACTOR_1 = -5;
static const int       BODGE_FACTOR_2 = 5;
static const int       BODGE_FACTOR_3 = -5;
static const int       BODGE_FACTOR_4 = 5;
static const CVector2D BODGE_FACTOR_5(0, -50);
static const CVector2D BODGE_FACTOR_6(0, 100);

CMainMenu::CMainMenu(CGUI* pManager)
{
    m_pNewsBrowser = new CNewsBrowser();

    ulPreviousTick = GetTickCount32();
    m_pHoveredItem = NULL;
    m_iMoveStartPos = 0;

    // Initialize
    m_pManager = pManager;
    m_bIsVisible = true;
    m_bIsFullyVisible = false;
    m_bIsIngame = true;
    //    m_bIsInSubWindow = false;
    m_fFader = 0;
    m_ucFade = FADE_INVISIBLE;
    m_bCursorAlphaReset = false;

    // Adjust window size to resolution
    CVector2D ScreenSize = m_pManager->GetResolution();
    m_ScreenSize = ScreenSize;

    int iBackgroundX = 0;
    int iBackgroundY = 0;
    int iBackgroundSizeX = ScreenSize.fX;
    int iBackgroundSizeY;
    int iBgImageX = 0;  // MAJOR RP: background image position (may be negative when cropped)
    int iBgImageY = 0;

    // First let's work out our x and y offsets
    if (ScreenSize.fX > ScreenSize.fY)  // If the monitor is a normal landscape one
    {
        float iRatioSizeY = ScreenSize.fY / NATIVE_RES_Y;
        m_iMenuSizeX = NATIVE_RES_X * iRatioSizeY;
        m_iMenuSizeY = ScreenSize.fY;
        m_iXOff = (ScreenSize.fX - m_iMenuSizeX) * 0.5f;
        m_iYOff = 0;

        // MAJOR RP: the 16:9 background covers the whole screen at any resolution (cropped, never stretched)
        const float fImageAspect = 1920.0f / 1080.0f;
        if (ScreenSize.fX / ScreenSize.fY > fImageAspect)
        {
            iBackgroundSizeX = ScreenSize.fX;
            iBackgroundSizeY = ScreenSize.fX / fImageAspect;
            iBgImageY = (ScreenSize.fY - iBackgroundSizeY) / 2;
        }
        else
        {
            iBackgroundSizeY = ScreenSize.fY;
            iBackgroundSizeX = ScreenSize.fY * fImageAspect;
            iBgImageX = (ScreenSize.fX - iBackgroundSizeX) / 2;
        }
    }
    else  // Otherwise our monitor is in a portrait resolution, so we cant fill the background by y
    {
        float iRatioSizeX = ScreenSize.fX / NATIVE_RES_X;
        m_iMenuSizeY = NATIVE_RES_Y * iRatioSizeX;
        m_iMenuSizeX = ScreenSize.fX;
        m_iXOff = 0;
        m_iYOff = (ScreenSize.fY - m_iMenuSizeY) * 0.5f;

        iBackgroundY = m_iYOff;
        iBgImageY = m_iYOff;
        iBackgroundSizeX = m_iMenuSizeX;
        iBackgroundSizeY = NATIVE_BG_Y * iRatioSizeX;
    }
    // First create our filler black background image, which covers the whole screen
    m_pFiller = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
    m_pFiller->LoadFromFile(CORE_MTA_FILLER);
    m_pFiller->SetVisible(false);
    m_pFiller->MoveToBack();
    m_pFiller->SetZOrderingEnabled(false);
    m_pFiller->SetAlwaysOnTop(true);
    m_pFiller->MoveToBack();
    m_pFiller->SetSize(CVector2D(ScreenSize.fX, iBackgroundY), false);

    // Background image
    m_pBackground = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
#if MAJORRP_MENU_RANDOM_BG
    {
        // Portland RP: one of the menu pictures at random each time the game starts (falls back to background.png)
        std::vector<SString> backgrounds;
        for (int i = 1; i <= 9; i++)
        {
            const SString strFile("cgui\\images\\UI\\bg\\bg%d.jpg", i);
            if (FileExists(CalcMTASAPath(PathJoin("MTA", strFile))))
                backgrounds.push_back(strFile);
        }
        std::srand(static_cast<unsigned int>(GetTickCount64_()));
        if (backgrounds.empty() || !m_pBackground->LoadFromFile(backgrounds[std::rand() % backgrounds.size()]))
            m_pBackground->LoadFromFile(CORE_MTA_STATIC_BG);
    }
#else
    m_pBackground->LoadFromFile(CORE_MTA_STATIC_BG);
#endif
    m_pBackground->SetProperty("InheritsAlpha", "False");
    m_pBackground->SetPosition(CVector2D(iBackgroundX + iBgImageX, iBgImageY), false);
    m_vecBgBasePos = CVector2D(iBackgroundX + iBgImageX, iBgImageY);  // MAJOR RP: for the slow background pan
    m_vecBgBaseSize = CVector2D(iBackgroundSizeX, iBackgroundSizeY);
    m_pBackground->SetSize(CVector2D(iBackgroundSizeX, iBackgroundSizeY), false);
    m_pBackground->SetZOrderingEnabled(false);
    m_pBackground->SetAlwaysOnTop(true);
    m_pBackground->MoveToBack();
    m_pBackground->SetAlpha(0);
    m_pBackground->SetVisible(false);
#if MAJORRP_MENU_SCENE
    MajorRpCreateScene();
#endif

    m_pFiller2 = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
    m_pFiller2->LoadFromFile(CORE_MTA_FILLER);
    m_pFiller2->SetVisible(false);
    m_pFiller2->SetZOrderingEnabled(false);
    m_pFiller2->SetAlwaysOnTop(true);
    m_pFiller2->MoveToBack();
    m_pFiller2->SetPosition(CVector2D(0, iBackgroundY + iBackgroundSizeY));
    m_pFiller2->SetSize(ScreenSize, false);

    m_pCanvas = reinterpret_cast<CGUIScrollPane*>(pManager->CreateScrollPane());
    m_pCanvas->SetProperty("ContentPaneAutoSized", "False");
    m_pCanvas->SetPosition(CVector2D(m_iXOff, m_iYOff), false);
    m_pCanvas->SetSize(CVector2D(m_iMenuSizeX, m_iMenuSizeY), false);
    m_pCanvas->SetZOrderingEnabled(false);
    m_pCanvas->SetAlwaysOnTop(true);
    m_pCanvas->MoveToBack();
    m_pCanvas->SetVisible(false);

    // Create our MTA logo
    CVector2D logoSize = CVector2D((NATIVE_LOGO_X / NATIVE_RES_X) * m_iMenuSizeX, (NATIVE_LOGO_Y / NATIVE_RES_Y) * m_iMenuSizeY);
#if MAJORRP_MENU_V2
    logoSize = logoSize * 0.86f;  // MAJOR RP: a bit smaller, leaves room for the pill buttons
    const float fLogoCentreY = 0.335f;
#else
    const float fLogoCentreY = 0.365f;
#endif
    m_pLogo = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pCanvas));
#if !MAJORRP_MENU_HIDE_LOGO
    m_pLogo->LoadFromFile(CORE_MTA_LOGO);  // Portland RP: logo is painted into background.jpg, file not shipped
#endif
    m_pLogo->SetProperty("InheritsAlpha", "False");
    m_pLogo->SetSize(logoSize, false);
    m_pLogo->SetPosition(CVector2D(0.5f * m_iMenuSizeX - logoSize.fX / 2, fLogoCentreY * m_iMenuSizeY - logoSize.fY / 2), false);
    m_pLogo->SetZOrderingEnabled(false);
#if MAJORRP_MENU_HIDE_LOGO
    // Portland RP: the menu picture already has the logo painted in; a second logo on top would clash
    m_pLogo->SetVisible(false);
#endif

    // Create the image showing the version number
    m_pVersion = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
#if !MAJORRP_MENU_V2
    m_pVersion->LoadFromFile(CORE_MTA_VERSION);  // MAJOR RP: badge hidden, image not shipped
#endif
    m_pVersion->SetParent(m_pCanvas);
    m_pVersion->SetPosition(CVector2D(0.855f, 0.512f), true);
    m_pVersion->SetSize(CVector2D((32 / NATIVE_RES_X) * m_iMenuSizeX, (32 / NATIVE_RES_Y) * m_iMenuSizeY), false);
    m_pVersion->SetProperty("InheritsAlpha", "False");
    m_pVersion->SetVisible(false);  // MAJOR RP: hide the "1.7" badge next to the logo

#if MAJORRP_MENU_V2
    #if MAJORRP_HIDE_ABOUT
    float fBase = 0.675f;  // MAJOR RP: three pills, a little lower to stay centred in the space under the logo
    #else
    float fBase = 0.655f;  // MAJOR RP: pill buttons under the logo
    #endif
    float fGap = 0.066f;
#else
    float fBase = 0.685f;  // MAJOR RP: between the logo and the orange line
    float fGap = 0.043f;
#endif
    // Our disconnect item is shown/hidden dynamically, so we store it separately
#if MAJORRP_NO_DISCONNECT
    m_pDisconnect = nullptr;  // Portland RP: no DISCONNECT item at all
#else
    m_pDisconnect = CreateItem(MENU_ITEM_DISCONNECT, "menu_disconnect.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * 0));
    m_pDisconnect->image->SetVisible(false);
#endif

    // Create the menu items
    // Filepath, Relative position, absolute native size
    // And the font for the graphics is ?
    int iMenuItemIndex = 0;
    // MAJOR RP: a single "Connect to Major" button. No server browser, Host Game or Map Editor.
    m_menuItems.push_back(CreateItem(MENU_ITEM_QUICK_CONNECT, "menu_connect_major.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * iMenuItemIndex++)));
    m_pMajorRpPlay = m_menuItems.back();
#if MAJORRP_PLAY_CONNECTING_STATE
    {
    #if !MAJORRP_MENU_SCENE  // the scene draws its own CONNECTING / ENTERING
        // "CONNECTING..." version of the PLAY pill laid over it, with a spinner in the icon spot
        const SString strLangDir = g_pCore->GetLocalization()->GetLanguageDirectory(g_pLocalization->GetLanguage("en_US"));
        m_pMajorRpConnecting = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pMajorRpPlay->image));
        if (m_pMajorRpConnecting->LoadFromFile(PathJoin(strLangDir, "menu_connecting.png")))
        {
            m_pMajorRpConnecting->SetPosition(CVector2D(0, 0), true);
            m_pMajorRpConnecting->SetSize(CVector2D(1, 1), true);
            m_pMajorRpConnecting->SetProperty("MousePassThroughEnabled", "True");
            m_pMajorRpConnecting->SetVisible(false);
            // "ENTERING..." (server answered, game is loading in) covers the CONNECTING text; spinner stays on top
            m_pMajorRpEntering = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pMajorRpConnecting));
            if (m_pMajorRpEntering->LoadFromFile(PathJoin(strLangDir, "menu_entering.png")))
            {
                m_pMajorRpEntering->SetPosition(CVector2D(0, 0), true);
                m_pMajorRpEntering->SetSize(CVector2D(1, 1), true);
                m_pMajorRpEntering->SetProperty("MousePassThroughEnabled", "True");
                m_pMajorRpEntering->SetVisible(false);
            }
            else
            {
                m_pManager->DestroyElementRecursive(m_pMajorRpEntering);
                m_pMajorRpEntering = nullptr;
            }
            for (int i = 0; i < 12; i++)
            {
                CGUIStaticImage* pFrame = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pMajorRpConnecting));
                if (!pFrame->LoadFromFile(PathJoin(strLangDir, SString("menu_spinner_%02d.png", i))))
                {
                    m_pManager->DestroyElementRecursive(pFrame);
                    continue;
                }
                // Icon spot inside menu_connecting.png (from the image generator)
#if MAJORRP_MENU_TILES
                pFrame->SetPosition(CVector2D(MAJORRP_SPINNER_X, MAJORRP_SPINNER_Y), true);
                pFrame->SetSize(CVector2D(MAJORRP_SPINNER_W, MAJORRP_SPINNER_H), true);
#else
                pFrame->SetPosition(CVector2D(0.2747f, 0.3598f), true);
                pFrame->SetSize(CVector2D(0.0599f, 0.2805f), true);
#endif
                pFrame->SetProperty("MousePassThroughEnabled", "True");
                pFrame->SetVisible(i == 0);
                m_majorRpSpinner.push_back(pFrame);
            }
        }
        else
        {
            m_pManager->DestroyElementRecursive(m_pMajorRpConnecting);
            m_pMajorRpConnecting = nullptr;
        }
    #endif

        // Hint / error line above PLAY (scene: below PLAY, and on the picture because the canvas is hidden)
        m_pMajorRpStatus = reinterpret_cast<CGUILabel*>(pManager->CreateLabel(MAJORRP_MENU_SCENE ? static_cast<CGUIElement*>(m_pBackground) : m_pCanvas, ""));
        m_pMajorRpStatus->SetFont("majorrp-menu");
        m_pMajorRpStatus->SetHorizontalAlign(CGUI_ALIGN_HORIZONTALCENTER);
        m_pMajorRpStatus->SetVerticalAlign(CGUI_ALIGN_VERTICALCENTER);
        m_pMajorRpStatus->SetProperty("InheritsAlpha", "False");
        m_pMajorRpStatus->SetProperty("MousePassThroughEnabled", "True");
        m_pMajorRpStatus->SetVisible(false);
    }
#endif
#if MAJORRP_MENU_MAP
    // Portland RP: MAP tile right after PLAY (MajorRpLayoutItems puts every tile in its final place)
    m_menuItems.push_back(CreateItem(MENU_ITEM_MAP, "menu_map.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * iMenuItemIndex++)));
    m_pMajorRpMap = m_menuItems.back();
#endif
#if MAJORRP_INGAME_HIDE_PLAY
    // Shown instead of PLAY while connected; closes the ESC menu
    m_pMajorRpContinue = CreateItem(MENU_ITEM_CONTINUE, "menu_continue.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase));
    m_pMajorRpContinue->image->SetVisible(false);
    m_fMajorRpBase = fBase;
    m_fMajorRpGap = fGap;
#endif

    m_menuItems.push_back(CreateItem(MENU_ITEM_SETTINGS, "menu_settings.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * iMenuItemIndex++)));
#if !MAJORRP_HIDE_ABOUT  // MAJOR RP: no ABOUT button (menu is PLAY / SETTINGS / QUIT)
    m_menuItems.push_back(CreateItem(MENU_ITEM_ABOUT, "menu_about.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * iMenuItemIndex++)));
#endif
    m_menuItems.push_back(CreateItem(MENU_ITEM_QUIT, "menu_quit.png", CVector2D(MAJORRP_MENU_CENTER_X, fBase + fGap * iMenuItemIndex++)));

    // We store the position of the top item, and the second item.  These will be useful later
    float fFirstItemSize = m_menuItems.front()->image->GetSize(false).fY;
    float fSecondItemSize = m_menuItems[1]->image->GetSize(false).fY;

    m_iFirstItemCentre = (m_menuItems.front()->image)->GetPosition().fY + fFirstItemSize * 0.5f;
    m_iSecondItemCentre = (m_menuItems[1]->image)->GetPosition().fY + fSecondItemSize * 0.5f;

    // Store some mouse over bounding box positions
    m_menuAX = ((MAJORRP_MENU_CENTER_X - 195 / NATIVE_RES_X) * m_iMenuSizeX) + m_iXOff;                                                           // Left side of the items
    m_menuAY = m_iFirstItemCentre - fFirstItemSize * (CORE_MTA_HOVER_SCALE / CORE_MTA_NORMAL_SCALE) * 0.5f;  // Top side of the items
    m_menuBX = m_menuAX + ((390 / NATIVE_RES_X) * m_iMenuSizeX);  // Right side of the items. We add the longest picture (browse_servers)
    m_menuAY += BODGE_FACTOR_1;

#if MAJORRP_MENU_SCENE
    // The whole picture takes clicks; MajorRpTileAt finds out what is under the cursor
    m_pMenuArea = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pBackground));
    m_pMenuArea->LoadFromFile(CORE_MTA_FILLER);
    m_pMenuArea->SetPosition(CVector2D(0, 0), true);
    m_pMenuArea->SetSize(CVector2D(1, 1), true);
#else
    m_pMenuArea = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pCanvas));
    m_pMenuArea->LoadFromFile(CORE_MTA_FILLER);
    m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
    m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
#endif
    m_pMenuArea->SetAlpha(0);
    m_pMenuArea->SetZOrderingEnabled(false);
    m_pMenuArea->SetClickHandler(GUI_CALLBACK_MOUSE(&CMainMenu::OnMenuClick, this));
    m_pMenuArea->SetMouseEnterHandler(GUI_CALLBACK(&CMainMenu::OnMenuEnter, this));
    m_pMenuArea->SetMouseLeaveHandler(GUI_CALLBACK(&CMainMenu::OnMenuExit, this));

#if MAJORRP_MENU_VIGNETTE && !MAJORRP_MENU_SCENE  // the scene is darkened already
    {
        // Dark edges over the background (child, so it fades in and out with it)
        CGUIStaticImage* pVignette = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pBackground));
        if (pVignette->LoadFromFile("cgui\\images\\UI\\menu_vignette.png"))
        {
            pVignette->SetPosition(CVector2D(0, 0), true);
            pVignette->SetSize(CVector2D(1, 1), true);
            pVignette->SetProperty("MousePassThroughEnabled", "True");
        }
        else
            m_pManager->DestroyElementRecursive(pVignette);
    }
#endif
#if MAJORRP_MENU_CORNER_INFO
    MajorRpCreateCornerInfo();
#endif
#if MAJORRP_MENU_MAP
    {
        // Portland RP: offline map view. A dark cover over the whole screen with the Liberty City picture
        // in the middle; nothing else on it (Danex: "if not connected, just image with map").
        // Clicking anywhere (or ESC) closes it.
        m_pMajorRpMapView = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
        m_pMajorRpMapView->LoadFromFile(CORE_MTA_FILLER);
        m_pMajorRpMapView->SetPosition(CVector2D(0, 0), false);
        m_pMajorRpMapView->SetSize(ScreenSize, false);
        m_pMajorRpMapView->SetProperty("InheritsAlpha", "False");
        m_pMajorRpMapView->SetAlwaysOnTop(true);
        m_pMajorRpMapView->SetClickHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpMapViewClick, this));
        m_pMajorRpMapView->SetVisible(false);

        CGUIStaticImage* pMapPicture = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pMajorRpMapView));
        if (pMapPicture->LoadFromFile("cgui\\images\\UI\\menu_map.jpg"))
        {
            // Square picture, as big as the screen height allows
            const float fSide = std::min(ScreenSize.fX, ScreenSize.fY) * 0.94f;
            pMapPicture->SetSize(CVector2D(fSide, fSide), false);
            pMapPicture->SetPosition(CVector2D((ScreenSize.fX - fSide) / 2, (ScreenSize.fY - fSide) / 2), false);
            pMapPicture->SetProperty("MousePassThroughEnabled", "True");
        }
        else
            m_pManager->DestroyElementRecursive(pMapPicture);
    }
#endif

    m_pLatestNews = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage());
#if !MAJORRP_MENU_V2  // MAJOR RP: news button hidden, image not shipped
    if (!m_pLatestNews->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(), "latest_news.png")))
    {
        // Load en_US if no localization is available
        auto pLanguage = g_pLocalization->GetLanguage("en_US");
        m_pLatestNews->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(pLanguage), "latest_news.png"));
    }
#endif
    m_pLatestNews->SetParent(m_pCanvas);
    m_pLatestNews->SetProperty("InheritsAlpha", "False");
    CVector2D vecNativeSize;
    m_pLatestNews->GetNativeSize(vecNativeSize);
    float fDrawSizeX = (vecNativeSize.fX / NATIVE_RES_X) * m_iMenuSizeX;
    float fDrawSizeY = (vecNativeSize.fY / NATIVE_RES_Y) * m_iMenuSizeY;
    m_pLatestNews->SetSize(CVector2D(fDrawSizeX, fDrawSizeY), false);
    float fDrawPosX = 0.83f * m_iMenuSizeX - fDrawSizeX;  // Right aligned
    float fDrawPosY = 0.61f * m_iMenuSizeY;
    m_pLatestNews->SetPosition(CVector2D(fDrawPosX, fDrawPosY), false);
    m_pLatestNews->SetVisible(false);

    // Create news item stuff
    fDrawPosX -= 25;
    fDrawPosY += fDrawSizeY + 3;
    for (uint i = 0; i < CORE_MTA_NEWS_ITEMS; i++)
    {
        fDrawPosY += 20;
        // Create our shadow and item
        CGUILabel* pItemShadow = reinterpret_cast<CGUILabel*>(m_pManager->CreateLabel(m_pCanvas, " "));
        CGUILabel* pItem = reinterpret_cast<CGUILabel*>(m_pManager->CreateLabel(m_pCanvas, " "));

        pItem->SetFont("sans");
        pItemShadow->SetFont("sans");
        pItem->SetHorizontalAlign(CGUI_ALIGN_RIGHT);
        pItemShadow->SetHorizontalAlign(CGUI_ALIGN_RIGHT);

        pItem->SetSize(CVector2D(fDrawSizeX, 14), false);
        pItemShadow->SetSize(CVector2D(fDrawSizeX, 15), false);

        pItem->SetPosition(CVector2D(fDrawPosX, fDrawPosY), false);
        pItemShadow->SetPosition(CVector2D(fDrawPosX + 1, fDrawPosY + 1), false);

        pItemShadow->SetTextColor(112, 112, 112);

        // Set the handlers
        pItem->SetClickHandler(GUI_CALLBACK(&CMainMenu::OnNewsButtonClick, this));

        // Store the item in the array
        m_pNewsItemLabels[i] = pItem;
        m_pNewsItemShadowLabels[i] = pItemShadow;

        // Create our date label
        fDrawPosY += 15;
        CGUILabel* pItemDate = reinterpret_cast<CGUILabel*>(m_pManager->CreateLabel(m_pCanvas, " "));

        pItemDate->SetFont("default-small");
        pItemDate->SetHorizontalAlign(CGUI_ALIGN_RIGHT);

        pItemDate->SetSize(CVector2D(fDrawSizeX, 13), false);
        pItemDate->SetPosition(CVector2D(fDrawPosX, fDrawPosY), false);

        m_pNewsItemDateLabels[i] = pItemDate;

        // Create 'NEW' sticker
        CGUILabel*& pLabel = m_pNewsItemNEWLabels[i];
        pLabel = reinterpret_cast<CGUILabel*>(pManager->CreateLabel(m_pCanvas, "NEW"));
        pLabel->SetFont("default-small");
        pLabel->SetTextColor(255, 0, 0);
        pLabel->AutoSize(pLabel->GetText().c_str());
        pLabel->SetAlpha(0.7f);
        pLabel->SetVisible(false);
    }

    m_pLogo->MoveToBack();

    // Submenus
    m_ServerBrowser.SetVisible(false);
    m_ServerInfo.Hide();
    m_Settings.SetVisible(false);
    m_Credits.SetVisible(false);
    m_pNewsBrowser->SetVisible(false);
#if !MAJORRP_ENGLISH_ONLY
    m_pLanguageSelector = new CLanguageSelector(m_pCanvas);
#else
    m_pLanguageSelector = nullptr;  // MAJOR RP: English only, no language button
#endif

    // We're not ingame
    SetIsIngame(false);

    // Discord
    if (g_pCore->GetCVars()->GetValue("allow_discord_rpc", false))
    {
        auto discord = g_pCore->GetDiscord();
        if (!discord->IsDiscordRPCEnabled())
            discord->SetDiscordRPCEnabled(true);

        discord->SetPresenceState(_("Main menu"), false);
        discord->SetPresenceStartTimestamp(0);
    }
    // Store the pointer to the graphics subsystem
    m_pGraphics = CGraphics::GetSingletonPtr();

    // Load the server lists
    CXMLNode* pConfig = CCore::GetSingletonPtr()->GetConfig();
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_FAV), CONFIG_FAVOURITE_LIST_TAG, m_ServerBrowser.GetFavouritesList());
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_REC), CONFIG_RECENT_LIST_TAG, m_ServerBrowser.GetRecentList());
    m_ServerBrowser.LoadServerList(pConfig->FindSubNode(CONFIG_NODE_SERVER_HISTORY), CONFIG_HISTORY_LIST_TAG, m_ServerBrowser.GetHistoryList());

    // Remove unused node
    if (CXMLNode* pOldNode = pConfig->FindSubNode(CONFIG_NODE_SERVER_INT))
        pConfig->DeleteSubNode(pOldNode);

#if defined(CI_BUILD) && !MAJORRP_HIDE_TEST_BUILD_BANNER  // MAJOR RP: red "feature-branch build" bar at the top
    // Add feature branch alert
    m_pFeatureBranchAlertTexture.reset(reinterpret_cast<CGUITexture*>(m_pManager->CreateTexture()));
    std::int32_t buffer = 0xFFFF0000;
    m_pFeatureBranchAlertTexture->LoadFromMemory(&buffer, 1, 1);  // HACK: Load red dot

    m_pFeatureBranchAlertImage.reset(reinterpret_cast<CGUIStaticImage*>(m_pManager->CreateStaticImage(m_pBackground)));
    m_pFeatureBranchAlertImage->LoadFromTexture(m_pFeatureBranchAlertTexture.get());
    m_pFeatureBranchAlertImage->SetPosition({0.0f, 0.0f}, false);
    m_pFeatureBranchAlertImage->SetSize({ScreenSize.fX, 35.0f});

    m_pFeatureBranchAlertLabel.reset(reinterpret_cast<CGUILabel*>(m_pManager->CreateLabel(m_pFeatureBranchAlertImage.get())));
    m_pFeatureBranchAlertLabel->SetText(
        _("You are using a feature-branch build! This is a test build only which cannot be used to connect to public servers!"));
    m_pFeatureBranchAlertLabel->SetPosition({0.0f, 0.0f}, false);
    m_pFeatureBranchAlertLabel->SetSize({ScreenSize.fX, 35.0f});
    m_pFeatureBranchAlertLabel->SetFont("clear-normal");
    m_pFeatureBranchAlertLabel->SetHorizontalAlign(CGUI_ALIGN_HORIZONTALCENTER);
    m_pFeatureBranchAlertLabel->SetVerticalAlign(CGUI_ALIGN_VERTICALCENTER);
#endif
}

CMainMenu::~CMainMenu()
{
    auto destroyElement = [this](auto*& element)
    {
        if (!element)
            return;
        m_pManager->DestroyElementRecursive(element);
        element = nullptr;
    };

    for (uint i = 0; i < CORE_MTA_NEWS_ITEMS; ++i)
    {
        destroyElement(m_pNewsItemLabels[i]);
        destroyElement(m_pNewsItemShadowLabels[i]);
        destroyElement(m_pNewsItemDateLabels[i]);
        destroyElement(m_pNewsItemNEWLabels[i]);
    }

#if MAJORRP_INGAME_HIDE_PLAY
    // PLAY or CONTINUE is out of the list depending on the state; free it with the others
    for (sMenuItem* pExtra : {m_pMajorRpPlay, m_pMajorRpContinue})
        if (pExtra && std::find(m_menuItems.begin(), m_menuItems.end(), pExtra) == m_menuItems.end())
            m_menuItems.push_back(pExtra);
#endif
    for (sMenuItem* pItem : m_menuItems)
    {
        if (!pItem || pItem == m_pDisconnect)
            continue;

        if (pItem->image)
        {
            m_pManager->DestroyElementRecursive(pItem->image);
            pItem->image = nullptr;
        }

        delete pItem;
    }
    m_menuItems.clear();
    m_unhoveredItems.clear();
    m_pHoveredItem = nullptr;

    if (m_pDisconnect)
    {
        if (m_pDisconnect->image)
        {
            m_pManager->DestroyElementRecursive(m_pDisconnect->image);
            m_pDisconnect->image = nullptr;
        }

        delete m_pDisconnect;
        m_pDisconnect = nullptr;
    }

    delete m_pLanguageSelector;
    m_pLanguageSelector = nullptr;

    delete m_pNewsBrowser;
    m_pNewsBrowser = nullptr;

    destroyElement(m_pMenuArea);
#if MAJORRP_MENU_MAP
    destroyElement(m_pMajorRpMapView);
#endif
    destroyElement(m_pLogo);
    destroyElement(m_pLatestNews);
    destroyElement(m_pVersion);
#if MAJORRP_MENU_CORNER_INFO
    for (CGUIStaticImage*& pLink : m_pMajorRpLinks)
        destroyElement(pLink);
    for (CGUIStaticImage*& pDot : m_pMajorRpDots)
        destroyElement(pDot);
    destroyElement(m_pMajorRpServerText);
    SAFE_DELETE(m_pMajorRpServerQuery);
#endif
#if MAJORRP_PLAY_CONNECTING_STATE
    destroyElement(m_pMajorRpStatus);
    m_pMajorRpConnecting = nullptr;  // child of the PLAY image, freed with it
    m_pMajorRpEntering = nullptr;
    m_majorRpSpinner.clear();
#endif

    destroyElement(m_pCanvas);
    destroyElement(m_pBackground);
#if MAJORRP_MENU_SCENE
    // After the background, which shows this texture
    m_pMajorRpScene.reset();
    m_pMajorRpSceneTexture.reset();
#endif
    destroyElement(m_pFiller);
    destroyElement(m_pFiller2);
}

void CMainMenu::SetMenuVerticalPosition(int iPosY)
{
    if (m_pHoveredItem)
    {
        m_unhoveredItems.insert(m_pHoveredItem);
        m_pHoveredItem = NULL;
    }

    float fFirstItemSize = m_menuItems.front()->image->GetSize(false).fY;
    int   iMoveY = iPosY - m_menuItems.front()->image->GetPosition(false).fY - fFirstItemSize * 0.5f;

    std::deque<sMenuItem*>::iterator it = m_menuItems.begin();
    for (it; it != m_menuItems.end(); it++)
    {
        CVector2D vOrigPos = (*it)->image->GetPosition(false);
        (*it)->drawPositionY = (*it)->drawPositionY + iMoveY;
        (*it)->image->SetPosition(CVector2D(vOrigPos.fX, vOrigPos.fY + iMoveY), false);
    }

    m_menuAY = m_menuAY + iMoveY;
    m_menuBY = m_menuBY + iMoveY;
    m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
    m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
}

void CMainMenu::SetMenuUnhovered()  // Dehighlight all our items
{
    if (m_bIsIngame && m_pDisconnect)  // CEGUI hack
    {
        float fAlpha = m_pDisconnect->image->GetAlpha();
        m_pDisconnect->image->SetAlpha(0.35f);
        m_pDisconnect->image->SetAlpha(fAlpha);
        SetItemHoverProgress(m_pDisconnect, 0, false);
    }
    m_pHoveredItem = NULL;
    std::deque<sMenuItem*>::iterator it = m_menuItems.begin();
    for (it; it != m_menuItems.end(); it++)
    {
        SetItemHoverProgress((*it), 0, false);
    }
}

#if MAJORRP_MENU_V2
// MAJOR RP: GTA frontend sound for menu hover/click (ignored if game audio isn't ready)
void CMainMenu::MajorRpPlaySound(unsigned int uiSound)
{
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene)
    {
        // Same volume sliders as the rest of the client's own sounds
        const float fVolume = CVARS_GET_VALUE<float>("mastervolume") * CVARS_GET_VALUE<float>("mtavolume");
        if (uiSound == MAJORRP_SOUND_HOVER)
            m_pMajorRpScene->PlayHoverSound(fVolume);
        else
            m_pMajorRpScene->PlayClickSound(MajorRpGetItemIndex(m_pHoveredItem), fVolume);
        return;
    }
#endif
    if (CGame* pGame = CCore::GetSingleton().GetGame())
        if (CAudioEngine* pAudio = pGame->GetAudioEngine())
            pAudio->PlayFrontEndSound(uiSound);
}

// MAJOR RP: slow "Ken Burns" pan of the background and a logo fade-in
void CMainMenu::MajorRpAnimate()
{
    const unsigned long ulNow = GetTickCount32();
    if (m_ulMajorRpStartTick == 0)
        m_ulMajorRpStartTick = ulNow;
    const float fSeconds = (ulNow - m_ulMajorRpStartTick) / 1000.0f;

#if MAJORRP_MENU_BG_PAN
    if (m_pBackground && m_vecBgBaseSize.fX > 0)
    {
        const float     fZoom = 1.07f;
        const CVector2D size = m_vecBgBaseSize * fZoom;
        const CVector2D extra = size - m_vecBgBaseSize;
        const float     fx = sinf(fSeconds * 6.2831853f / 48.0f);
        const float     fy = cosf(fSeconds * 6.2831853f / 64.0f);
        m_pBackground->SetSize(size, false);
        m_pBackground->SetPosition(CVector2D(m_vecBgBasePos.fX - extra.fX * (0.5f + 0.5f * fx), m_vecBgBasePos.fY - extra.fY * (0.5f + 0.5f * fy)), false);
    }
#endif

    if (m_pLogo && fSeconds < 2.0f)
    {
        const float t = Clamp(0.0f, (fSeconds - 0.2f) / 1.2f, 1.0f);
        m_pLogo->SetAlpha(t * t * (3 - 2 * t));  // smoothstep
    }
    else if (m_pLogo && !m_bMajorRpLogoDone)
    {
        m_pLogo->SetAlpha(1.0f);
        m_bMajorRpLogoDone = true;
    }
}
#endif

#if MAJORRP_MENU_SCENE
// Portland RP: the living menu. It is drawn into a texture that takes the place of the background picture.
void CMainMenu::MajorRpCreateScene()
{
    auto pScene = std::make_unique<CMajorRpMenuScene>(CalcMTASAPath("MTA\\cgui\\images\\menu\\"), CalcMTASAPath("MTA\\sounds\\menu\\"));
    if (!pScene->LoadTextures(CGraphics::GetSingleton().GetDevice()))
    {
        WriteDebugEvent("MainMenu scene: can't load the pictures, using the still picture");
        return;
    }

    std::unique_ptr<CGUITexture> pTexture(m_pManager->CreateTexture());
    try
    {
        // A render target; the GUI recreates it by itself after a device reset
        pTexture->CreateTexture(CMajorRpMenuScene::WIDTH, CMajorRpMenuScene::HEIGHT);
    }
    catch (...)
    {
        WriteDebugEvent("MainMenu scene: can't create the render target, using the still picture");
        return;
    }
    if (!m_pBackground->LoadFromTexture(pTexture.get()))
    {
        m_pBackground->LoadFromFile(CORE_MTA_STATIC_BG);
        return;
    }

    // On screens that aren't 16:9 a part of the picture is cut off: tell the scene which part can be seen
    float fLeft, fTop, fRight, fBottom;
    MajorRpGetVisibleArea(fLeft, fTop, fRight, fBottom);
    pScene->SetVisibleArea(fLeft, fTop, fRight, fBottom);

    m_pMajorRpSceneTexture = std::move(pTexture);
    m_pMajorRpScene = std::move(pScene);
}

void CMainMenu::MajorRpGetVisibleArea(float& fLeft, float& fTop, float& fRight, float& fBottom) const
{
    const CVector2D vecTopLeft = MajorRpScreenToScene(0, 0);
    const CVector2D vecBottomRight = MajorRpScreenToScene(m_ScreenSize.fX, m_ScreenSize.fY);
    fLeft = std::max(0.0f, vecTopLeft.fX);
    fTop = std::max(0.0f, vecTopLeft.fY);
    fRight = std::min(static_cast<float>(CMajorRpMenuScene::WIDTH), vecBottomRight.fX);
    fBottom = std::min(static_cast<float>(CMajorRpMenuScene::HEIGHT), vecBottomRight.fY);
}

CVector2D CMainMenu::MajorRpScreenToScene(float fX, float fY) const
{
    const float fScale = m_vecBgBaseSize.fX / CMajorRpMenuScene::WIDTH;
    return CVector2D((fX - m_vecBgBasePos.fX) / fScale, (fY - m_vecBgBasePos.fY) / fScale);
}

bool CMainMenu::MajorRpShowEndScreen(const SString& strTitle, const SString& strMessage)
{
    if (!m_pMajorRpScene)
        return false;
    const SMajorRpEndScreen screen = MajorRpParseDisconnect(strTitle, strMessage);
    if (screen.type == SMajorRpEndScreen::NONE)
        return false;

    m_Settings.SetVisible(false);
    AddReportLog(9101, SString("MainMenu - Disconnect screen [%s] %s", *strTitle, *strMessage.Left(200).Replace("\n", "|")));
    m_pMajorRpScene->ShowEndScreen(screen, CalcMTASAPath("MTA\\cgui\\fonts\\"));
    m_bMajorRpWasOnServer = true;
    m_bMajorRpServerWentDown = false;
    m_ulMajorRpEndScreenTick = GetTickCount32();
    return true;
}

void CMainMenu::MajorRpClickEndScreen(int iItem)
{
    switch (m_pMajorRpScene->GetButton(iItem))
    {
        case CMajorRpMenuScene::EButton::RECONNECT:
            CCommands::GetSingleton().Execute("reconnect", "");  // restarts the game and joins again
            break;
        case CMajorRpMenuScene::EButton::MAIN_MENU:
            m_pMajorRpScene->CloseEndScreen();
            SetMenuUnhovered();
            break;
        case CMajorRpMenuScene::EButton::QUIT:
            m_pMajorRpScene->BeginQuit();
            break;
        case CMajorRpMenuScene::EButton::DISCORD:
            MajorRpLinkClick(0);
            break;
        default:
            break;
    }
}

int CMainMenu::MajorRpGetItemIndex(const sMenuItem* pItem) const
{
    for (size_t i = 0; i < m_menuItems.size(); i++)
        if (m_menuItems[i] == pItem)
            return static_cast<int>(i);
    return -1;
}

void CMainMenu::MajorRpUpdateScene()
{
    // Nothing to draw while the menu is hidden, so it costs nothing in the game
    if (!m_pMajorRpScene || m_ucFade == FADE_INVISIBLE)
        return;

    CConnectManager* pConnect = CCore::GetSingleton().GetConnectManager();
    auto             connectState = CMajorRpMenuScene::EConnectState::NONE;
    if (pConnect && pConnect->IsConnecting())
        m_pMajorRpScene->CloseEndScreen();  // on the way to the server again
    // The mod is still being unloaded when a disconnect screen comes up; that must not look like joining
    if (!m_bIsIngame && !m_pMajorRpScene->IsEndScreenVisible())
    {
        if (pConnect && pConnect->IsConnecting())
            connectState = CMajorRpMenuScene::EConnectState::CONNECTING;
        else if (CModManager::GetSingleton().IsLoaded())
            connectState = CMajorRpMenuScene::EConnectState::ENTERING;
    }

    m_pMajorRpScene->SetState(m_bIsIngame, connectState, MajorRpGetItemIndex(m_pHoveredItem));
    m_pMajorRpScene->Render(CGraphics::GetSingleton().GetDevice(), m_pMajorRpSceneTexture->GetD3DTexture());

    if (m_pMajorRpScene->IsQuitFinished() && !m_bMajorRpExitSent)
    {
        m_bMajorRpExitSent = true;
        CCommands::GetSingleton().Execute("exit", "");
    }
}
#endif

void CMainMenu::Update()
{
#if MAJORRP_MENU_V2
    MajorRpAnimate();
#endif
#if MAJORRP_PLAY_CONNECTING_STATE
    MajorRpUpdateConnectState();
#endif
#if MAJORRP_MENU_SCENE
    MajorRpUpdateScene();
#endif
#if MAJORRP_MENU_CORNER_INFO
    if (m_bIsVisible)
        MajorRpUpdateServerStatus();
#endif
#if MAJORRP_HAND_CURSOR
    // Hand cursor while a menu pill is hovered (the pills sit under one invisible click area)
    const bool bOverButton = m_pHoveredItem != nullptr || (m_Settings.MajorRpTakesInput() && m_Settings.MajorRpGetView()->IsOverButton());
    if (m_pMenuArea && bOverButton != m_bMajorRpHandCursor)
    {
        m_bMajorRpHandCursor = bOverButton;
        const char* szImage = m_bMajorRpHandCursor ? "MouseHand" : "MouseArrow";
        m_pMenuArea->SetProperty("MouseCursorImage", SString("set:CGUI-Images image:%s", szImage));
        g_pCore->GetGUI()->SetMouseCursorImage(szImage);
    }
#endif
    if (g_pCore->GetDiagnosticDebug() == EDiagnosticDebug::JOYSTICK_0000)
    {
        m_pFiller->SetVisible(false);
        m_pFiller2->SetVisible(false);
        m_pBackground->SetVisible(false);
        m_bHideGame = false;
    }

    if (m_bFrameDelay)
    {
        m_bFrameDelay = false;
        return;
    }

    // Get the game interface and the system state
    CGame*            pGame = CCore::GetSingleton().GetGame();
    SystemState::Enum systemState = pGame->GetSystemState();

    m_Credits.Update();
    m_Settings.Update();

    unsigned long ulCurrentTick = GetTickCount32();
    unsigned long ulTimePassed = ulCurrentTick - ulPreviousTick;

    if (m_bHideGame)
        m_pGraphics->DrawRectangle(0, 0, m_ScreenSize.fX, m_ScreenSize.fY, 0xFF000000);

    if (m_bIsIngame && m_pDisconnect)  // CEGUI hack
    {
        float fAlpha = m_pDisconnect->image->GetAlpha();
        m_pDisconnect->image->SetAlpha(0.35f);
        m_pDisconnect->image->SetAlpha(fAlpha);
    }

    if (m_bIsFullyVisible)
    {
        // Grab our cursor position
        tagPOINT cursor;
        GetCursorPos(&cursor);

        HWND hookedWindow = CCore::GetSingleton().GetHookedWindow();

        tagPOINT windowPos = {0};
        ClientToScreen(hookedWindow, &windowPos);

        CVector2D vecResolution = CCore::GetSingleton().GetGUI()->GetResolution();
        cursor.x -= windowPos.x;
        cursor.y -= windowPos.y;
        if (cursor.x < 0)
            cursor.x = 0;
        else if (cursor.x > (long)vecResolution.fX)
            cursor.x = (long)vecResolution.fX;
        if (cursor.y < 0)
            cursor.y = 0;
        else if (cursor.y > (long)vecResolution.fY)
            cursor.y = (long)vecResolution.fY;

#if MAJORRP_MENU_TILES
        // Portland RP: tiles sit side by side, so find the tile under the cursor by its own box
        // (the stock code below picks the item from the cursor's height in a vertical list)
        sMenuItem* pTile = nullptr;
    #if MAJORRP_MENU_MAP
        if (!(m_pMajorRpMapView && m_pMajorRpMapView->IsVisible()))
    #endif
            pTile = MajorRpTileAt(cursor.x, cursor.y);
        if (pTile)
        {
            if (m_pHoveredItem != pTile)
            {
                MajorRpPlaySound(MAJORRP_SOUND_HOVER);
                if (m_pHoveredItem)
                    m_unhoveredItems.insert(m_pHoveredItem);
            }
            m_pHoveredItem = pTile;
            float progress = m_pHoveredItem->animProgress + ((float)ulTimePassed / CORE_MTA_ANIMATION_TIME_IN);
            MapRemove(m_unhoveredItems, m_pHoveredItem);
            SetItemHoverProgress(m_pHoveredItem, progress, true);
        }
        else if (m_pHoveredItem)
        {
            m_unhoveredItems.insert(m_pHoveredItem);
            m_pHoveredItem = NULL;
        }
#else
        // If we're within our highlight bounding box
        if (m_bMouseOverMenu && (cursor.x > m_menuAX) && (cursor.y > m_menuAY + BODGE_FACTOR_3) && (cursor.x < m_menuBX) &&
            (cursor.y < m_menuBY + BODGE_FACTOR_4))
        {
            float fHoveredIndex = ((cursor.y - m_menuAY) / (float)(m_menuBY - m_menuAY) * m_menuItems.size());
            fHoveredIndex = Clamp<float>(0, fHoveredIndex, m_menuItems.size() - 1);
            sMenuItem* pItem = m_menuItems[(int)floor(fHoveredIndex)];
            int        iSizeX = (pItem->nativeSizeX / NATIVE_RES_X) * m_iMenuSizeX;

            const int iCenterX = pItem->drawPositionX + m_iXOff;  // MAJOR RP: items are centred
            if (cursor.x > iCenterX - iSizeX / 2 && cursor.x < iCenterX + iSizeX / 2)
            {
#if MAJORRP_MENU_V2
                if (m_pHoveredItem != pItem)
                    MajorRpPlaySound(MAJORRP_SOUND_HOVER);
#endif
                if ((m_pHoveredItem) && (m_pHoveredItem != pItem))
                {
                    m_unhoveredItems.insert(m_pHoveredItem);
                    m_pHoveredItem = pItem;
                }
                else
                {
                    m_pHoveredItem = NULL;
                }
                m_pHoveredItem = pItem;
            }
            else if (m_pHoveredItem)
            {
                m_unhoveredItems.insert(m_pHoveredItem);
                m_pHoveredItem = NULL;
            }

            if (m_pHoveredItem)
            {
                float progress = m_pHoveredItem->animProgress + ((float)ulTimePassed / CORE_MTA_ANIMATION_TIME_IN);
                MapRemove(m_unhoveredItems, m_pHoveredItem);
                SetItemHoverProgress(m_pHoveredItem, progress, true);
            }
        }
        else if (m_pHoveredItem)
        {
            m_unhoveredItems.insert(m_pHoveredItem);
            m_pHoveredItem = NULL;
        }

#endif

        // Let's unhover our recently un-moused over items
        std::set<sMenuItem*>::iterator it = m_unhoveredItems.begin();
        while (it != m_unhoveredItems.end())
        {
            // Let's work out what the target progress should be by working out the time passed
            // Min of 0.5 progress fixes occasional graphical glitches
            float newProgress =
#if MAJORRP_MENU_V2
                (*it)->animProgress - std::min(0.5f, ((float)ulTimePassed / CORE_MTA_ANIMATION_TIME_OUT) * MAJORRP_UNHOVER_SPEED);
#else
                (*it)->animProgress - std::min(0.5f, ((float)ulTimePassed / CORE_MTA_ANIMATION_TIME_OUT) * (CORE_MTA_HOVER_ALPHA - CORE_MTA_NORMAL_ALPHA));
#endif
            if (SetItemHoverProgress((*it), newProgress, false))
            {
                std::set<sMenuItem*>::iterator itToErase = it++;
                m_unhoveredItems.erase(itToErase);
            }
            else
                it++;
        }
    }

    if (m_iMoveStartPos)
    {
        float fTickDifference = ulCurrentTick - m_ulMoveStartTick;
        float fMoveTime = (fTickDifference / CORE_MTA_MOVE_ANIM_TIME);
        fMoveTime = Clamp<float>(0, fMoveTime, 1);
        // Use OutQuad easing to smoothen the movement
        fMoveTime = -fMoveTime * (fMoveTime - 2);

        SetMenuVerticalPosition(fMoveTime * (m_iMoveTargetPos - m_iMoveStartPos) + m_iMoveStartPos);
        if (m_pDisconnect)
            m_pDisconnect->image->SetAlpha(m_bIsIngame ? fMoveTime * CORE_MTA_NORMAL_ALPHA : (1 - fMoveTime) * CORE_MTA_NORMAL_ALPHA);

        if (fMoveTime == 1)
        {
            m_iMoveStartPos = 0;
            if (!m_bIsIngame)
            {
                if (m_pDisconnect)
                    m_pDisconnect->image->SetVisible(false);
            }
            else if (m_pDisconnect)
            {
                m_menuItems.push_front(m_pDisconnect);

                m_pDisconnect->image->SetVisible(true);

                float fTopItemSize = m_pDisconnect->image->GetSize(false).fY;
                float fTopItemCentre = m_pDisconnect->image->GetPosition(false).fY + fTopItemSize * 0.5f;
                m_menuAY = fTopItemCentre - fTopItemSize * (CORE_MTA_HOVER_SCALE / CORE_MTA_NORMAL_SCALE) * 0.5f;  // Top side of the items
                m_menuAY += BODGE_FACTOR_1;

                m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
                m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
            }
        }
    }

    // Fade in
    if (m_ucFade == FADE_IN)
    {
        // Increment the fader (use the other define if we're fading to the credits)
        m_fFader += CORE_MTA_FADER;

        float fFadeTarget = m_bIsIngame ? CORE_MTA_BG_INGAME_ALPHA : CORE_MTA_BG_MAX_ALPHA;

        m_pFiller->SetAlpha(Clamp<float>(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pFiller2->SetAlpha(Clamp<float>(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pCanvas->SetAlpha(Clamp<float>(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pBackground->SetAlpha(Clamp<float>(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));

        if (m_fFader > 0.0f)
        {
            m_bIsVisible = true;  // Make cursor appear faster

            if (!m_bCursorAlphaReset)
            {
                CGUI* pGUI = g_pCore->GetGUI();

                if (pGUI)
                {
                    pGUI->SetCursorAlpha(1.0f);
                    m_bCursorAlphaReset = true;
                }
            }
        }

        // If the fade is complete
        if (m_fFader >= fFadeTarget)
        {
            m_ucFade = FADE_VISIBLE;
            m_bIsVisible = true;
            m_bIsFullyVisible = true;
        }
    }
    // Fade out
    else if (m_ucFade == FADE_OUT)
    {
        m_fFader -= CORE_MTA_FADER;

        m_pFiller->SetAlpha(Clamp(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pFiller2->SetAlpha(Clamp(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pCanvas->SetAlpha(Clamp(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));
        m_pBackground->SetAlpha(Clamp(0.f, m_fFader, CORE_MTA_BG_MAX_ALPHA));

        if (m_fFader < 1.0f)
        {
            m_bIsVisible = false;  // Make cursor disappear faster
            m_bCursorAlphaReset = false;
        }

        // If the fade is complete
        if (m_fFader <= 0)
        {
            m_bIsFullyVisible = false;
            m_ucFade = FADE_INVISIBLE;
            m_bIsVisible = false;

            // Turn the widgets invisible
            m_pFiller->SetVisible(false);
            m_pFiller2->SetVisible(false);
            m_pCanvas->SetVisible(false);
            m_pBackground->SetVisible(false);
        }
    }

    // Force the mainmenu on if we're at GTA's mainmenu or not ingame
    if ((systemState == SystemState::GS_FRONTEND || systemState == SystemState::GS_PLAYING_GAME) && !m_bIsIngame)
    {
        if (!m_bStarted)
        {
            m_bStarted = true;

            m_pNewsBrowser->CreateHeadlines();
            GetVersionUpdater()->EnableChecking(true);

#if MAJORRP_NO_DISCORD_PROMPT
            if (false)  // MAJOR RP: never ask the Discord Rich Presence data-sharing question
#else
            if (!g_pCore->GetCVars()->GetValue("discord_rpc_share_data_firsttime", false) && g_pCore->GetCVars()->GetValue("allow_discord_rpc", false) &&
                !g_pCore->GetCVars()->GetValue("discord_rpc_share_data", false))
#endif
            {
                m_Settings.ShowRichPresenceShareDataQuestionBox();
                CVARS_SET("discord_rpc_share_data_firsttime", true);
                CCore::GetSingleton().SaveConfig();  // MAJOR RP: remember right away, so it is not asked again after a crash or forced close
            }
            else
                CVARS_SET("discord_rpc_share_data_firsttime", true);
        }
    }

    // If we're visible
    if (m_bIsVisible && systemState != SystemState::GS_INIT_PLAYING_GAME)
    {
        // If we're at the game's mainmenu, or ingame when m_bIsIngame is true show the background
        if (systemState == SystemState::GS_FRONTEND || systemState == SystemState::GS_PLAYING_GAME && !m_bIsIngame)
        {
            if (m_ucFade == FADE_INVISIBLE)
                Show(false);
        }
        else
        {
            if (m_ucFade == FADE_INVISIBLE)
                Show(true);
        }
    }
    else
    {
        if (m_ucFade == FADE_VISIBLE)
            Hide();
    }

    ulPreviousTick = GetTickCount32();

    // Call subdialog pulses
    m_ServerBrowser.Update();
    m_ServerInfo.DoPulse();
    if (m_pLanguageSelector)
        m_pLanguageSelector->DoPulse();
}

void CMainMenu::Show(bool bOverlay)
{
    SetVisible(true, bOverlay);
}

void CMainMenu::Hide()
{
    SetVisible(false);
}

// When escape key pressed and not connected, hide these windows
void CMainMenu::OnEscapePressedOffLine()
{
#if MAJORRP_MENU_MAP
    MajorRpShowMapView(false);  // Portland RP: ESC closes the offline map
#endif
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene)
        m_pMajorRpScene->CloseEndScreen();
#endif
    m_ServerBrowser.SetVisible(false);
    m_Credits.SetVisible(false);
    m_pNewsBrowser->SetVisible(false);
}

void CMainMenu::SetVisible(bool bVisible, bool bOverlay, bool bFrameDelay)
{
    CMultiplayer* pMultiplayer = CCore::GetSingleton().GetMultiplayer();
    CQuestionBox* pQuestionBox = CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow();
    pMultiplayer->DisablePadHandler(bVisible);

    if ((m_ucFade == FADE_VISIBLE || m_ucFade == FADE_IN) && bVisible == false)
    {
        m_ucFade = FADE_OUT;
    }
    else if ((m_ucFade == FADE_INVISIBLE || m_ucFade == FADE_OUT) && bVisible == true)
    {
        m_ucFade = FADE_IN;
    }

    // If we're hiding, hide any subwindows we might've had (prevent escaping hiding mousecursor issue)
    if (!bVisible)
    {
        m_bFrameDelay = bFrameDelay;
        SetMenuUnhovered();
#if MAJORRP_MENU_MAP
        MajorRpShowMapView(false);
#endif
        m_ServerBrowser.SetVisible(false);
        m_Settings.SetVisible(false);
        m_Credits.SetVisible(false);
        m_pNewsBrowser->SetVisible(false);

        if (GetIsIngame() && pQuestionBox->IsVisible())
        {
            pQuestionBox->Reset();
            pQuestionBox->Hide();
        }
        //        m_bIsInSubWindow = false;
    }
    else
    {
        m_bFrameDelay = bFrameDelay;
        SetMenuUnhovered();
        m_pFiller->SetVisible(true);
        m_pFiller2->SetVisible(true);
        m_pCanvas->SetVisible(!MAJORRP_MENU_SCENE);  // scene: nothing on it is used, and it would block the mouse
        m_pBackground->SetVisible(true);
    }

    m_bHideGame = !bOverlay;
}

bool CMainMenu::IsVisible()
{
    return m_bIsVisible;
}

void CMainMenu::SetIsIngame(bool bIsIngame)
{
#if MAJORRP_INGAME_HIDE_PLAY
    // MAJOR RP: while connected, DISCONNECT takes PLAY's place (PLAY makes no sense in game).
    // The stock code slid the whole list down a slot to fit DISCONNECT above PLAY instead.
    if (m_bIsIngame != bIsIngame)
    {
        m_bIsIngame = bIsIngame;
#if MAJORRP_MENU_SCENE
        if (bIsIngame)
            m_bMajorRpWasOnServer = true;
#endif
        m_Settings.SetIsModLoaded(bIsIngame);
        CCore::GetSingleton().GetFPSLimiter()->Reset();
        MajorRpLayoutItems(bIsIngame);
    }
    return;
#endif
    // Save some performance by making sure we don't do all this if the new state == old
    if (m_bIsIngame != bIsIngame)
    {
        m_bIsIngame = bIsIngame;
        m_Settings.SetIsModLoaded(bIsIngame);

        // Reset frame rate limit
        CCore::GetSingleton().GetFPSLimiter()->Reset();

        m_ulMoveStartTick = GetTickCount32();
        if (bIsIngame)
        {
            m_iMoveTargetPos = m_iSecondItemCentre;
        }
        else
        {
            if (m_pDisconnect && m_menuItems.front() == m_pDisconnect)
                m_menuItems.pop_front();

            float fTopItemSize = m_menuItems.front()->image->GetSize(false).fY;
            float fTopItemCentre = m_menuItems.front()->image->GetPosition(false).fY + fTopItemSize * 0.5f;
            m_menuAY = fTopItemCentre - fTopItemSize * (CORE_MTA_HOVER_SCALE / CORE_MTA_NORMAL_SCALE) * 0.5f;
            m_menuAY += BODGE_FACTOR_1;

            m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
            m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
            m_iMoveTargetPos = m_iFirstItemCentre;
        }
        m_iMoveStartPos = m_menuAY;
    }
}

#if MAJORRP_MENU_CORNER_INFO
// Bottom-left: Discord and YouTube links. Bottom-right: live server status. No bar behind them.
void CMainMenu::MajorRpCreateCornerInfo()
{
    CGUI*       pManager = g_pCore->GetGUI();
    // Children of the full-screen background (the menu canvas is narrower than the screen), placed in
    // screen corners: background-local = screen - background position
    const float     fScale = m_ScreenSize.fY / 1080.0f;
    const float     fMargin = 30.0f * fScale;
    const CVector2D vecOrigin = CVector2D(0, 0) - m_vecBgBasePos;
    const float     fRowY = vecOrigin.fY + m_ScreenSize.fY - fMargin - 22.0f * fScale;
    const char* szLinks[2] = {"menu_link_discord", "menu_link_youtube"};
    float           fX = vecOrigin.fX + fMargin;
    for (int i = 0; i < 2; i++)
    {
        CGUIStaticImage* pLink = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pBackground));
        if (!pLink->LoadFromFile(SString("cgui\\images\\UI\\%s.png", szLinks[i])))
        {
            m_pManager->DestroyElementRecursive(pLink);
            continue;
        }
        CVector2D vecNative;
        pLink->GetNativeSize(vecNative);
        const CVector2D vecSize = vecNative * (0.5f * fScale);
        pLink->SetPosition(CVector2D(fX, vecOrigin.fY + m_ScreenSize.fY - fMargin - vecSize.fY), false);  // bottom aligned
        pLink->SetSize(vecSize, false);
        pLink->SetProperty("MouseCursorImage", "set:CGUI-Images image:MouseHand");
        if (i == 0)
        {
            pLink->SetClickHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpDiscordClick, this));
            pLink->SetMouseEnterHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpDiscordEnter, this));
            pLink->SetMouseLeaveHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpDiscordLeave, this));
        }
        else
        {
            pLink->SetClickHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpYouTubeClick, this));
            pLink->SetMouseEnterHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpYouTubeEnter, this));
            pLink->SetMouseLeaveHandler(GUI_CALLBACK(&CMainMenu::OnMajorRpYouTubeLeave, this));
        }

        CGUIStaticImage* pHover = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(pLink));
        if (pHover->LoadFromFile(SString("cgui\\images\\UI\\%s_hover.png", szLinks[i])))
        {
            pHover->SetPosition(CVector2D(0, 0), true);
            pHover->SetSize(CVector2D(1, 1), true);
            pHover->SetProperty("MousePassThroughEnabled", "True");
            pHover->SetAlpha(0);
            m_pMajorRpLinkHovers[i] = pHover;
        }
        else
            m_pManager->DestroyElementRecursive(pHover);

        m_pMajorRpLinks[i] = pLink;
        fX += vecSize.fX + 12.0f * fScale;  // Portland RP: square buttons side by side
    }
#if MAJORRP_MENU_LINKS_TOP_RIGHT
    {
        // Portland RP: the bottom row now belongs to the menu tiles, so the links move to the top-right corner
        // (Danex 2026-12-01). Same order (Discord, YouTube), right-aligned, same margin as the status text.
        const float fRowWidth = fX - (vecOrigin.fX + fMargin) - 12.0f * fScale;
        float       fLinkX = vecOrigin.fX + m_ScreenSize.fX - fMargin - fRowWidth;
        for (CGUIStaticImage* pLink : m_pMajorRpLinks)
        {
            if (!pLink)
                continue;
            pLink->SetPosition(CVector2D(fLinkX, vecOrigin.fY + fMargin), false);
            fLinkX += pLink->GetSize(false).fX + 12.0f * fScale;
        }
    }
#endif

    const char* szDots[3] = {"green", "red", "grey"};
    for (int i = 0; i < 3; i++)
    {
        CGUIStaticImage* pDot = reinterpret_cast<CGUIStaticImage*>(pManager->CreateStaticImage(m_pBackground));
        if (!pDot->LoadFromFile(SString("cgui\\images\\UI\\menu_dot_%s.png", szDots[i])))
        {
            m_pManager->DestroyElementRecursive(pDot);
            continue;
        }
        pDot->SetSize(CVector2D(16.0f * fScale, 16.0f * fScale), false);
        pDot->SetProperty("MousePassThroughEnabled", "True");
        pDot->SetVisible(false);
        m_pMajorRpDots[i] = pDot;
    }

    m_pMajorRpServerText = reinterpret_cast<CGUILabel*>(pManager->CreateLabel(m_pBackground, ""));
    m_pMajorRpServerText->SetFont("majorrp-menu");
    m_pMajorRpServerText->SetHorizontalAlign(CGUI_ALIGN_RIGHT);
    m_pMajorRpServerText->SetVerticalAlign(CGUI_ALIGN_VERTICALCENTER);
    m_pMajorRpServerText->SetTextColor(220, 212, 204);
    m_pMajorRpServerText->SetProperty("MousePassThroughEnabled", "True");
    m_pMajorRpServerText->SetSize(CVector2D(500.0f * fScale, 22.0f * fScale), false);
    m_pMajorRpServerText->SetPosition(CVector2D(vecOrigin.fX + m_ScreenSize.fX - fMargin - 500.0f * fScale, fRowY), false);
}

void CMainMenu::MajorRpLinkClick(int iLink)
{
    const char*   szURL = iLink == 0 ? "https://" MAJORRP_DISCORD_URL : MAJORRP_YOUTUBE_URL;
    const SString strURL = SStringX(szURL);
    CCore::GetSingleton().GetConsole()->Printf("Opening %s", *strURL);
    WriteDebugEvent(SString("MAJOR RP menu link: %s", *strURL));
    ShellExecuteNonBlocking("open", strURL);

    // In fullscreen the browser opens behind the game: minimize the game so the page is in front
    if (HWND hWnd = CCore::GetSingleton().GetHookedWindow())
        PostMessage(hWnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
}

void CMainMenu::MajorRpLinkHover(int iLink, bool bHover)
{
    if (m_pMajorRpLinkHovers[iLink])
        m_pMajorRpLinkHovers[iLink]->SetAlpha(bHover ? 1.0f : 0.0f);
}

// Asks the server for its player count (same query the server browser uses), every 30 seconds
void CMainMenu::MajorRpUpdateServerStatus()
{
    if (!m_pMajorRpServerText)
        return;

    const unsigned long ulNow = GetTickCount32();
    if (!m_pMajorRpServerQuery)
    {
        in_addr address;
        if (!CServerListItem::Parse(MAJORRP_SERVER_HOST, address))
            return;
        m_pMajorRpServerQuery = new CServerListItem(address, MAJORRP_SERVER_PORT);
        m_ulMajorRpQueryTick = ulNow;
    }

    // bRemoveNonResponding = true: a server that doesn't answer ends as "skipped" (offline). With false the
    // browser code pretends it answered, which showed ONLINE for a server that was down.
    const std::string strResult = m_pMajorRpServerQuery->Pulse(true, true);

    int iState = m_iMajorRpServerState < 0 ? -1 : m_iMajorRpServerState;  // keep the last result while re-checking
    if (strResult == "ParsedQuery")
    {
        iState = 1;
        m_usMajorRpPlayers = m_pMajorRpServerQuery->nPlayers;
        m_usMajorRpMaxPlayers = m_pMajorRpServerQuery->nMaxPlayers;
    }
    else if (strResult == "NoReply" || m_pMajorRpServerQuery->bSkipped)
        iState = 0;

    unsigned long ulInterval = 30000;
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene && m_pMajorRpScene->GetEndScreen() == SMajorRpEndScreen::OFFLINE)
    {
        // Waiting for the server to come back: ask more often, and join as soon as it answers. Right after the
        // message the old server process may still answer, so it has to be seen offline first (or 20 seconds pass).
        ulInterval = 5000;
        if (iState == 0)
            m_bMajorRpServerWentDown = true;
        if (strResult == "ParsedQuery" && (m_bMajorRpServerWentDown || ulNow - m_ulMajorRpEndScreenTick > 20000))
        {
            m_pMajorRpScene->CloseEndScreen();
            CCommands::GetSingleton().Execute("reconnect", "");
        }
    }
#endif

    if ((m_pMajorRpServerQuery->bScanned || m_pMajorRpServerQuery->bSkipped) && ulNow - m_ulMajorRpQueryTick > ulInterval)
    {
        m_pMajorRpServerQuery->ResetForRefresh();
        m_ulMajorRpQueryTick = ulNow;
    }

    SString strText;
    if (iState == 1)
        strText = SString(_("ONLINE   %u / %u players"), m_usMajorRpPlayers, m_usMajorRpMaxPlayers);
    else if (iState == 0)
        strText = _("SERVER OFFLINE");
    else
        strText = _("CHECKING SERVER...");

    if (iState == m_iMajorRpServerState && m_pMajorRpServerText->GetText() == strText)
        return;
    m_iMajorRpServerState = iState;
    m_pMajorRpServerText->SetText(strText);

    // Dot just left of the right-aligned text
    const int       iDot = iState == 1 ? 0 : (iState == 0 ? 1 : 2);
    const CVector2D vecTextPos = m_pMajorRpServerText->GetPosition(false);
    const CVector2D vecTextSize = m_pMajorRpServerText->GetSize(false);
    const float     fExtent = m_pMajorRpServerText->GetTextExtent();
    for (int i = 0; i < 3; i++)
    {
        if (!m_pMajorRpDots[i])
            continue;
        m_pMajorRpDots[i]->SetVisible(i == iDot);
        const CVector2D vecDot = m_pMajorRpDots[i]->GetSize(false);
        m_pMajorRpDots[i]->SetPosition(CVector2D(vecTextPos.fX + vecTextSize.fX - fExtent - vecDot.fX - 6.0f, vecTextPos.fY + (vecTextSize.fY - vecDot.fY) / 2),
                                       false);
    }
}
#endif

#if MAJORRP_PLAY_CONNECTING_STATE
bool CMainMenu::MajorRpCanShowConnectState()
{
    return m_bIsVisible && m_pMajorRpStatus && !GetIsIngame();
}

void CMainMenu::MajorRpShowConnectError(const SString& strMessage)
{
    m_strMajorRpError = strMessage;
    m_ulMajorRpErrorTick = GetTickCount32();
}

// Keep the status line centred just above the PLAY pill (follows its hover growth)
void CMainMenu::MajorRpPlaceStatusLabel()
{
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene)
    {
        float fX, fY;
        m_pMajorRpScene->GetStatusPosition(fX, fY);
        const CVector2D vecSize(600.0f, 30.0f);
        const float     fScale = m_vecBgBaseSize.fX / CMajorRpMenuScene::WIDTH;
        m_pMajorRpStatus->SetSize(vecSize, false);
        m_pMajorRpStatus->SetPosition(CVector2D(fX * fScale - vecSize.fX / 2, fY * fScale - vecSize.fY / 2), false);
        return;
    }
#endif
    const CVector2D vecPos = m_pMajorRpPlay->image->GetPosition(false);
    const CVector2D vecSize = m_pMajorRpPlay->image->GetSize(false);
    const float     fHeight = 30.0f;
#if MAJORRP_MENU_TILES
    // Portland RP: PLAY is the first tile, not centred on the screen: centre the line over the tile itself
    const float fWidth = 520.0f;
    m_pMajorRpStatus->SetSize(CVector2D(fWidth, fHeight), false);
    m_pMajorRpStatus->SetPosition(CVector2D(vecPos.fX + vecSize.fX / 2 - fWidth / 2, vecPos.fY + vecSize.fY * 0.05f - fHeight - 4.0f), false);
    return;
#endif
    m_pMajorRpStatus->SetSize(CVector2D(m_iMenuSizeX, fHeight), false);
    // The pill image has transparent glow padding top and bottom (24 of 164 px)
    m_pMajorRpStatus->SetPosition(CVector2D(0, vecPos.fY + vecSize.fY * 0.10f - fHeight), false);
}

void CMainMenu::MajorRpUpdateConnectState()
{
    if (!m_pMajorRpStatus)
        return;
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene && (m_pMajorRpScene->IsEndScreenVisible() || m_Settings.MajorRpIsOpen()))
    {
        m_pMajorRpStatus->SetVisible(false);
        return;
    }
#endif

    CConnectManager* pConnect = CCore::GetSingleton().GetConnectManager();
    const bool       bServerConnecting = pConnect && pConnect->IsConnecting();
    // After the server answers, the game loads and joins: still "connecting" until we are in game
    const bool          bEntering = !GetIsIngame() && !bServerConnecting && CModManager::GetSingleton().IsLoaded();
    const bool          bConnecting = (bServerConnecting || bEntering) && !GetIsIngame();
    const unsigned long ulNow = GetTickCount32();

    if (bConnecting != m_bMajorRpConnectingShown)
    {
        m_bMajorRpConnectingShown = bConnecting;
        if (m_pMajorRpConnecting)
            m_pMajorRpConnecting->SetVisible(bConnecting);
        m_bMajorRpEnteringShown = !bEntering;  // force the text/spinner update below
        if (bConnecting)
            m_strMajorRpError.clear();
    }

    if (bEntering != m_bMajorRpEnteringShown)
    {
        m_bMajorRpEnteringShown = bEntering;
        if (m_pMajorRpEntering)
            m_pMajorRpEntering->SetVisible(bEntering);
        // Icon spot inside menu_connecting.png / menu_entering.png (from the image generator)
#if MAJORRP_MENU_TILES
        // Tiles: the spinner sits in the same circle for both texts
        for (CGUIStaticImage* pFrame : m_majorRpSpinner)
            pFrame->SetPosition(CVector2D(MAJORRP_SPINNER_X, MAJORRP_SPINNER_Y), true);
#else
        const float fSpinnerX = (bEntering && m_pMajorRpEntering) ? 0.3112f : 0.2747f;
        for (CGUIStaticImage* pFrame : m_majorRpSpinner)
            pFrame->SetPosition(CVector2D(fSpinnerX, 0.3598f), true);
#endif
    }

    if (bConnecting && !m_majorRpSpinner.empty())
    {
        const unsigned int uiFrame = (ulNow / 70) % m_majorRpSpinner.size();
        if (uiFrame != m_uiMajorRpSpinnerFrame)
        {
            m_majorRpSpinner[m_uiMajorRpSpinnerFrame % m_majorRpSpinner.size()]->SetVisible(false);
            m_majorRpSpinner[uiFrame]->SetVisible(true);
            m_uiMajorRpSpinnerFrame = uiFrame;
        }
    }

    // Status line: hint while connecting, otherwise the last error for a few seconds
    float   fAlpha = 0;
    SString strText;
    if (bConnecting)
    {
        strText = bEntering ? _("Loading the server, please wait") : _("Click again to cancel");
        m_pMajorRpStatus->SetTextColor(200, 192, 184);
        fAlpha = 1;
    }
    else if (!m_strMajorRpError.empty())
    {
        const unsigned long ulAge = ulNow - m_ulMajorRpErrorTick;
        if (ulAge < 6000)
        {
            strText = m_strMajorRpError;
            m_pMajorRpStatus->SetTextColor(255, 140, 26);
            fAlpha = ulAge < 5000 ? 1.0f : 1.0f - (ulAge - 5000) / 1000.0f;
        }
        else
            m_strMajorRpError.clear();
    }

    if (fAlpha <= 0)
    {
        m_pMajorRpStatus->SetVisible(false);
        return;
    }
    if (m_pMajorRpStatus->GetText() != strText)
        m_pMajorRpStatus->SetText(strText);
    MajorRpPlaceStatusLabel();
    m_pMajorRpStatus->SetAlpha(fAlpha);
#if MAJORRP_MENU_SCENE
    m_pMajorRpStatus->SetVisible(!GetIsIngame());  // the PLAY image itself is never shown
#else
    m_pMajorRpStatus->SetVisible(m_pMajorRpPlay->image->IsVisible());
#endif
}
#endif

#if MAJORRP_INGAME_HIDE_PLAY
// MAJOR RP: menu items for each state, one per slot from the top:
//   on the menu:  PLAY, SETTINGS, ABOUT, QUIT
//   in game:      CONTINUE, DISCONNECT, SETTINGS, ABOUT, QUIT
void CMainMenu::MajorRpLayoutItems(bool bIsIngame)
{
    m_iMoveStartPos = 0;  // no slide animation (stock code slid the list down to fit DISCONNECT)
    m_pHoveredItem = nullptr;
    m_unhoveredItems.clear();

    // Settings/About/Quit stay in the list; rebuild the top part
    std::deque<sMenuItem*> rest;
    for (sMenuItem* pItem : m_menuItems)
        if (pItem != m_pMajorRpPlay && pItem != m_pMajorRpContinue && pItem != m_pDisconnect)
            rest.push_back(pItem);

    m_menuItems.clear();
    if (bIsIngame)
    {
        m_menuItems.push_back(m_pMajorRpContinue);
#if MAJORRP_MENU_MAP
        // Portland RP: CONTINUE, MAP, DISCONNECT, SETTINGS, QUIT
        m_menuItems.push_back(m_pMajorRpMap);
#endif
        if (m_pDisconnect)
            m_menuItems.push_back(m_pDisconnect);
    }
    else
    {
        m_menuItems.push_back(m_pMajorRpPlay);
#if MAJORRP_MENU_MAP
        m_menuItems.push_back(m_pMajorRpMap);  // PLAY, MAP, SETTINGS, QUIT
#endif
    }
    for (sMenuItem* pItem : rest)
    {
#if MAJORRP_MENU_MAP
        if (pItem == m_pMajorRpMap)
            continue;  // already placed above
#endif
        m_menuItems.push_back(pItem);
    }

    m_pMajorRpPlay->image->SetVisible(!bIsIngame);
    m_pMajorRpContinue->image->SetVisible(bIsIngame);
    if (m_pDisconnect)
    {
        m_pDisconnect->image->SetVisible(bIsIngame);
        m_pDisconnect->image->SetAlpha(CORE_MTA_NORMAL_ALPHA);
    }

#if MAJORRP_MENU_TILES
    {
        // Portland RP: one row of tiles, centred on the screen (the canvas is centred on the screen)
        m_fMajorRpTilePitch = MAJORRP_TILE_PITCH_X * m_iMenuSizeX;
        const float fCount = static_cast<float>(m_menuItems.size());
        const float fFirstX = 0.5f * m_iMenuSizeX - m_fMajorRpTilePitch * (fCount - 1) / 2;
        const float fRowY = MAJORRP_TILE_ROW_Y * m_iMenuSizeY;
        for (size_t i = 0; i < m_menuItems.size(); i++)
        {
            m_menuItems[i]->drawPositionX = static_cast<int>(fFirstX + m_fMajorRpTilePitch * i);
            m_menuItems[i]->drawPositionY = static_cast<int>(fRowY);
            SetItemHoverProgress(m_menuItems[i], 0, false);
        }
    #if MAJORRP_MENU_SCENE
        return;  // the mouse area always covers the whole picture
    #endif
        // Invisible mouse area over the whole row (MajorRpTileAt does the per-tile test)
        sMenuItem*  pFirst = m_menuItems.front();
        const float fTileY = (pFirst->nativeSizeY / NATIVE_RES_Y) * m_iMenuSizeY * CORE_MTA_HOVER_SCALE;
        m_menuAX = static_cast<int>(fFirstX - m_fMajorRpTilePitch / 2 + m_iXOff);
        m_menuBX = static_cast<int>(fFirstX + m_fMajorRpTilePitch * (fCount - 0.5f) + m_iXOff);
        m_menuAY = static_cast<int>(fRowY + m_iYOff - fTileY / 2);
        m_menuBY = static_cast<int>(fRowY + m_iYOff + fTileY / 2);
        m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
        m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
        return;
    }
#endif
    for (size_t i = 0; i < m_menuItems.size(); i++)
    {
        m_menuItems[i]->drawPositionY = (m_fMajorRpBase + m_fMajorRpGap * i) * m_iMenuSizeY;
        SetItemHoverProgress(m_menuItems[i], 0, false);
    }

    // Mouse-over area from the top of the first item to the bottom of the last (same maths as CreateItem)
    sMenuItem* pTop = m_menuItems.front();
    sMenuItem* pBottom = m_menuItems.back();
    float      fTopSizeY = (pTop->nativeSizeY / NATIVE_RES_Y) * m_iMenuSizeY;
    float      fBottomSizeY = (pBottom->nativeSizeY / NATIVE_RES_Y) * m_iMenuSizeY;
    m_menuAY = pTop->drawPositionY + m_iYOff - fTopSizeY * CORE_MTA_HOVER_SCALE * 0.5f + BODGE_FACTOR_1;
    m_menuBY = pBottom->drawPositionY + m_iYOff + fBottomSizeY * CORE_MTA_HOVER_SCALE * 0.5f + BODGE_FACTOR_2;
    m_pMenuArea->SetPosition(CVector2D(m_menuAX - m_iXOff, m_menuAY - m_iYOff) + BODGE_FACTOR_5, false);
    m_pMenuArea->SetSize(CVector2D(m_menuBX - m_menuAX, m_menuBY - m_menuAY) + BODGE_FACTOR_6, false);
}
#endif

#if MAJORRP_MENU_TILES
// Portland RP: the tile under the cursor (screen coordinates), or nullptr. Only the visible tile body
// counts, not its shadow room, so the gap between two tiles hovers nothing.
sMenuItem* CMainMenu::MajorRpTileAt(int iCursorX, int iCursorY)
{
    if (!m_bMouseOverMenu || CMajorRpDialog::IsAnyWaiting())
        return nullptr;
    #if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene)
    {
        const float fScale = m_vecBgBaseSize.fX / CMajorRpMenuScene::WIDTH;
        const int   iItem = m_pMajorRpScene->HitTest((iCursorX - m_vecBgBasePos.fX) / fScale, (iCursorY - m_vecBgBasePos.fY) / fScale);
        return iItem >= 0 && iItem < static_cast<int>(m_menuItems.size()) ? m_menuItems[iItem] : nullptr;
    }
    #endif
    for (sMenuItem* pItem : m_menuItems)
    {
        if (!pItem || !pItem->image || !pItem->image->IsVisible())
            continue;
        const float fHalfX = (pItem->nativeSizeX / NATIVE_RES_X) * m_iMenuSizeX * MAJORRP_TILE_BODY_X * 0.5f;
        const float fHalfY = (pItem->nativeSizeY / NATIVE_RES_Y) * m_iMenuSizeY * MAJORRP_TILE_BODY_Y * 0.5f;
        const float fDX = static_cast<float>(iCursorX) - (pItem->drawPositionX + m_iXOff);
        const float fDY = static_cast<float>(iCursorY) - (pItem->drawPositionY + m_iYOff);
        if (std::abs(fDX) <= fHalfX && std::abs(fDY) <= fHalfY)
            return pItem;
    }
    return nullptr;
}
#endif

#if MAJORRP_MENU_MAP
// Portland RP: MAP tile. Connected: back to the game with the F11 map open (map + your arrow).
// Not connected: the plain Liberty City picture over the menu.
void CMainMenu::OnMajorRpMapClick()
{
    if (g_pCore->IsConnected())
    {
        CLocalGUI::GetSingleton().SetMainMenuVisible(false);
        g_pCore->GetCommands()->Execute("radar", "1");  // same as pressing F11 (handled by the deathmatch client)
        return;
    }
    MajorRpShowMapView(true);
}

void CMainMenu::MajorRpShowMapView(bool bShow)
{
    if (!m_pMajorRpMapView || m_pMajorRpMapView->IsVisible() == bShow)
        return;
    if (bShow)
    {
        SetMenuUnhovered();
        m_pMajorRpMapView->BringToFront();
    }
    m_pMajorRpMapView->SetVisible(bShow);
}
#endif

bool CMainMenu::GetIsIngame()
{
    return m_bIsIngame;
}

bool CMainMenu::OnMenuEnter(CGUIElement* pElement)
{
    m_bMouseOverMenu = true;
    return true;
}

bool CMainMenu::OnMenuExit(CGUIElement* pElement)
{
    m_bMouseOverMenu = false;
    return true;
}

bool CMainMenu::OnMenuClick(CGUIMouseEventArgs Args)
{
    CGUIElement* pElement = Args.pWindow;

    // Only handle all our clicks to the menu from here
    if (!m_pHoveredItem)
        return true;

    if (Args.button != LeftButton && m_pHoveredItem->menuType != MENU_ITEM_QUICK_CONNECT)
        return true;

    // For detecting startup problems
    WatchDogUserDidInteractWithMenu();

#if MAJORRP_MENU_V2
    MajorRpPlaySound(MAJORRP_SOUND_CLICK);
#endif
#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene && m_pMajorRpScene->IsEndScreenVisible())
    {
        if (Args.button == LeftButton && m_ucFade == FADE_VISIBLE)
            MajorRpClickEndScreen(MajorRpGetItemIndex(m_pHoveredItem));
        return true;
    }
#endif

    // Possible disconnect question for user
    if (g_pCore->IsConnected())
    {
        switch (m_pHoveredItem->menuType)
        {
            case MENU_ITEM_HOST_GAME:
            case MENU_ITEM_MAP_EDITOR:
                AskUserIfHeWantsToDisconnect(m_pHoveredItem->menuType);
                return true;
            case MENU_ITEM_DISCONNECT:
                if (g_pCore->GetCVars()->GetValue("ask_before_disconnect", true))
                {
                    AskUserIfHeWantsToDisconnect(m_pHoveredItem->menuType);
                    return true;
                }

                break;
            case MENU_ITEM_QUICK_CONNECT:
                AskUserIfHeWantsToDisconnect(m_pHoveredItem->menuType);
                return true;
            default:
                break;
        }
    }
    else if (!g_pCore->IsNetworkReady())
    {
        switch (m_pHoveredItem->menuType)
        {
            // case MENU_ITEM_QUICK_CONNECT:  // We only prevent it for left click in OnQuickConnectButtonClick.
            case MENU_ITEM_HOST_GAME:
            case MENU_ITEM_MAP_EDITOR:
                ShowNetworkNotReadyWindow();
                return true;
            default:
                break;
        }
    }

    switch (m_pHoveredItem->menuType)
    {
#if MAJORRP_INGAME_HIDE_PLAY
        case MENU_ITEM_CONTINUE:
            // Same as pressing ESC again: back to the game
            CLocalGUI::GetSingleton().SetMainMenuVisible(false);
            break;
#endif
        case MENU_ITEM_DISCONNECT:
            OnDisconnectButtonClick();
            break;
        case MENU_ITEM_QUICK_CONNECT:
            OnQuickConnectButtonClick(pElement, Args.button == LeftButton);
            break;
        case MENU_ITEM_BROWSE_SERVERS:
            OnBrowseServersButtonClick(pElement);
            break;
        case MENU_ITEM_HOST_GAME:
            OnHostGameButtonClick();
            break;
        case MENU_ITEM_MAP_EDITOR:
            OnEditorButtonClick();
            break;
        case MENU_ITEM_SETTINGS:
            OnSettingsButtonClick(pElement);
            break;
        case MENU_ITEM_ABOUT:
            OnAboutButtonClick(pElement);
            break;
        case MENU_ITEM_QUIT:
            OnQuitButtonClick(pElement);
            break;
#if MAJORRP_MENU_MAP
        case MENU_ITEM_MAP:
            OnMajorRpMapClick();
            break;
#endif
        default:
            break;
    }

    return true;
}

bool CMainMenu::OnQuickConnectButtonClick(CGUIElement* pElement, bool left)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // MAJOR RP: left or right click both connect to the one server
    (void)left;
#if MAJORRP_PLAY_CONNECTING_STATE
    // Clicking "CONNECTING..." cancels the attempt
    if (CConnectManager* pConnect = CCore::GetSingleton().GetConnectManager(); pConnect && pConnect->IsConnecting())
    {
        pConnect->Abort();
        return true;
    }
    if (CModManager::GetSingleton().IsLoaded())
        return true;  // already loading into the server
    m_strMajorRpError.clear();
#endif
    if (!g_pCore->IsNetworkReady())
    {
        ShowNetworkNotReadyWindow();
        return true;
    }

#if MAJORRP_MENU_SCENE
    if (m_bMajorRpWasOnServer)
    {
        // A second join in the same game process hangs, so restart the game and join from there
        CCommands::GetSingleton().Execute("reconnect", "");
        return true;
    }
#endif
    g_pCore->GetCommands()->Execute("connect", SString("%s %u", MAJORRP_SERVER_HOST, MAJORRP_SERVER_PORT));
    return true;
}

bool CMainMenu::OnResumeButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    SetVisible(false);
    return true;
}

bool CMainMenu::OnBrowseServersButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    //    if ( !m_bIsInSubWindow )
    {
        m_ServerBrowser.SetVisible(true);
        //        m_bIsInSubWindow = true;
    }

    return true;
}

void CMainMenu::HideServerInfo()
{
    m_ServerInfo.Hide();
}

bool CMainMenu::OnDisconnectButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Send "disconnect" command to the command handler
    CCommands::GetSingleton().Execute("disconnect", "");

    return true;
}

bool CMainMenu::OnHostGameButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    if (!WarnIfLocalServerUnsupported())
        return false;

    // Load deathmatch, but with local play
    CModManager::GetSingleton().RequestLoad("local");

    return true;
}

bool CMainMenu::OnEditorButtonClick()
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    if (!WarnIfLocalServerUnsupported())
        return false;

    // Load deathmatch, but with local play
    CModManager::GetSingleton().RequestLoad("editor");

    return true;
}

bool CMainMenu::OnSettingsButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    //    if ( !m_bIsInSubWindow )
    {
        m_Settings.SetVisible(true);

        // Jax: not sure why this was commented, need it here if our main-menu is set to AlwaysOnTop
        //        m_bIsInSubWindow = true;
    }

    return true;
}

bool CMainMenu::OnAboutButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    // Determine if we're ingame or if the background is set to static
    // If so, show the old credits dialog
    m_Credits.SetVisible(true);

    return true;
}

bool CMainMenu::OnQuitButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

#if MAJORRP_MENU_SCENE
    if (m_pMajorRpScene)
    {
        m_pMajorRpScene->BeginQuit();  // the lights go out first, MajorRpUpdateScene exits after that
        return true;
    }
#endif
    // Send "exit" command to the command handler
    CCommands::GetSingleton().Execute("exit", "");

    return true;
}

bool CMainMenu::OnNewsButtonClick(CGUIElement* pElement)
{
    // Return if we haven't faded in yet
    if (m_ucFade != FADE_VISIBLE)
        return false;

    int iIndex = 0;
    if (pElement)
    {
        // Calc index from color
        CGUIColor color = dynamic_cast<CGUILabel*>(pElement)->GetTextColor();
        for (uint i = 0; i < NUMELMS(headlineColors); i++)
            if (color.R == headlineColors[i].R)
                iIndex = i;
    }

    m_pNewsBrowser->SetVisible(true);
    m_pNewsBrowser->SwitchToTab(iIndex);

    return true;
}

sMenuItem* CMainMenu::CreateItem(unsigned char menuType, const char* szFilename, CVector2D vecRelPosition)
{
    CGUIStaticImage* pImage = reinterpret_cast<CGUIStaticImage*>(m_pManager->CreateStaticImage());

#if MAJORRP_MENU_SCENE
    // The scene draws the words. The items stay as invisible placeholders, so hover, click and layout code keep working.
    (void)szFilename;
#else
    if (!pImage->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(), szFilename)))
    {
        // Load en_US if no localization is available
        auto pLanguage = g_pLocalization->GetLanguage("en_US");
        pImage->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(pLanguage), szFilename));
    }
#endif

    // Make our positions absolute
    int iPosX = vecRelPosition.fX * m_iMenuSizeX;
    int iPosY = vecRelPosition.fY * m_iMenuSizeY;

    // Make our sizes relative to the size of menu, but in absolute coordinates
    CVector2D vecNativeSize;
#if MAJORRP_MENU_SCENE
    vecNativeSize = CVector2D(440, 400);
#else
    pImage->GetNativeSize(vecNativeSize);
#endif
#if MAJORRP_MENU_V2
    vecNativeSize = vecNativeSize * MAJORRP_MENU_IMAGE_SCALE;
#endif
    int iSizeX = (vecNativeSize.fX / NATIVE_RES_X) * m_iMenuSizeX;
    int iSizeY = (vecNativeSize.fY / NATIVE_RES_Y) * m_iMenuSizeY;

    // Mark our bounding box's bottom value.
    m_menuBY = (iPosY + (iSizeY * CORE_MTA_HOVER_SCALE) / 2) + m_iYOff;
    m_menuBY += BODGE_FACTOR_2;

    // Reduced their size down to unhovered size.
    iSizeX = iSizeX * CORE_MTA_NORMAL_SCALE;
    iSizeY = iSizeY * CORE_MTA_NORMAL_SCALE;
    // Grab our draw position from which we enlarge from
    iPosY = iPosY - (iSizeY / 2);
    iPosX = iPosX - (iSizeX / 2);  // MAJOR RP: vecRelPosition.fX is the item's centre

    pImage->SetParent(m_pCanvas);
    pImage->SetPosition(CVector2D(iPosX, iPosY), false);
    pImage->SetSize(CVector2D(iSizeX, iSizeY), false);
    pImage->SetProperty("InheritsAlpha", "False");
    pImage->SetAlpha(CORE_MTA_NORMAL_ALPHA);

    sMenuItem* s = new sMenuItem();
    s->menuType = menuType;
    s->drawPositionX = vecRelPosition.fX * m_iMenuSizeX;
    s->drawPositionY = vecRelPosition.fY * m_iMenuSizeY;
    s->nativeSizeX = vecNativeSize.fX;
    s->nativeSizeY = vecNativeSize.fY;
    s->image = pImage;
#if MAJORRP_MENU_V2 && !MAJORRP_MENU_SCENE
    // Highlighted version as a child that always covers the button; faded in on hover
    SString strHover = SStringX(szFilename).Replace(".png", "_hover.png");
    CGUIStaticImage* pHover = reinterpret_cast<CGUIStaticImage*>(m_pManager->CreateStaticImage(pImage));
    auto pLanguage = g_pLocalization->GetLanguage("en_US");
    if (pHover->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(pLanguage), strHover)))
    {
        pHover->SetPosition(CVector2D(0, 0), true);
        pHover->SetSize(CVector2D(1, 1), true);
        pHover->SetProperty("MousePassThroughEnabled", "True");
        pHover->SetAlpha(0);
        s->hoverImage = pHover;
    }
    else
        m_pManager->DestroyElementRecursive(pHover);

    // Icon as its own full-size layer on top (the pill pictures have an empty icon spot), so it can slide
    SString          strIcon = SStringX(szFilename).Replace(".png", "_icon.png");
    CGUIStaticImage* pIcon = reinterpret_cast<CGUIStaticImage*>(m_pManager->CreateStaticImage(pImage));
    if (pIcon->LoadFromFile(PathJoin(g_pCore->GetLocalization()->GetLanguageDirectory(pLanguage), strIcon)))
    {
        pIcon->SetPosition(CVector2D(0, 0), true);
        pIcon->SetSize(CVector2D(1, 1), true);
        pIcon->SetProperty("MousePassThroughEnabled", "True");
        s->iconImage = pIcon;
    }
    else
        m_pManager->DestroyElementRecursive(pIcon);
#endif
    return s;
}

bool CMainMenu::SetItemHoverProgress(sMenuItem* pItem, float fProgress, bool bHovering)
{
    fProgress = Clamp<float>(0, fProgress, 1);

    pItem->animProgress = fProgress;

    // Always use OutQuad for both hovering and unhovering, to avoid animation glitches.
    fProgress = -fProgress * (fProgress - 2);

    // Work out the target scale
    float fTargetScale = (CORE_MTA_HOVER_SCALE - CORE_MTA_NORMAL_SCALE) * (fProgress) + CORE_MTA_NORMAL_SCALE;

    // Work out our current progress based upon the alpha value now
    pItem->image->SetAlpha((CORE_MTA_HOVER_ALPHA - CORE_MTA_NORMAL_ALPHA) * (fProgress) + CORE_MTA_NORMAL_ALPHA);
    if (pItem->hoverImage)
        pItem->hoverImage->SetAlpha(fProgress);
    if (pItem->iconImage)
#if MAJORRP_MENU_TILES
        pItem->iconImage->SetPosition(CVector2D(0, -MAJORRP_TILE_ICON_LIFT * fProgress), true);  // Portland RP: icon lifts up
#else
        pItem->iconImage->SetPosition(CVector2D(-MAJORRP_MENU_ICON_SLIDE * fProgress, 0), true);  // MAJOR RP: icon slides left
#endif

    int iSizeX = (pItem->nativeSizeX / NATIVE_RES_X) * m_iMenuSizeX * fTargetScale;
    int iSizeY = (pItem->nativeSizeY / NATIVE_RES_Y) * m_iMenuSizeY * fTargetScale;

    // MAJOR RP: centred horizontally, aligned to the centre vertically
    int iPosX = pItem->drawPositionX - (iSizeX / 2);
    int iPosY = (pItem->drawPositionY) - (iSizeY * 0.5);

    pItem->image->SetPosition(CVector2D(iPosX, iPosY), false);
    pItem->image->SetSize(CVector2D(iSizeX, iSizeY), false);

    // Return whether the hovering has maxed out
    return bHovering ? (pItem->animProgress >= 1.0) : (pItem->animProgress <= 0.0f);
}

void CMainMenu::SetNewsHeadline(int iIndex, const SString& strHeadline, const SString& strDate, bool bIsNew)
{
    if (iIndex < 0 || iIndex > 2)
        return;

#if MAJORRP_HIDE_MENU_NEWS
    m_pLatestNews->SetVisible(false);  // MAJOR RP: no MTA news on the menu
    if (m_pLatestNews)
        return;
#endif
    m_pLatestNews->SetVisible(true);

    // Headline
    CGUILabel* pItem = m_pNewsItemLabels[iIndex];
    CGUILabel* pItemShadow = m_pNewsItemShadowLabels[iIndex];
    SColor     color = headlineColors[iIndex];
    pItem->SetTextColor(color.R, color.G, color.B);
    pItem->SetText(strHeadline);
    pItemShadow->SetText(strHeadline);

    // Switch font if it's too big
    if (pItem->GetSize(false).fX < pItem->GetTextExtent())
    {
        const char* szFontName = "default-bold-small";
        for (char i = 0; i < CORE_MTA_NEWS_ITEMS; i++)
        {
            // Try default-bold-small first, if that's too big use default-small
            m_pNewsItemLabels[i]->SetFont(szFontName);
            m_pNewsItemShadowLabels[i]->SetFont(szFontName);
            if (strcmp(szFontName, "default-small") && (m_pNewsItemLabels[i]->GetSize(false).fX < m_pNewsItemLabels[i]->GetTextExtent()))
            {
                szFontName = "default-small";
                i = -1;
            }
        }
    }

    // Set our Date labels
    CGUILabel* pItemDate = m_pNewsItemDateLabels[iIndex];
    pItemDate->SetText(strDate);

    // 'NEW' sticker
    CGUILabel* pNewLabel = m_pNewsItemNEWLabels[iIndex];
    pNewLabel->SetVisible(bIsNew);
    pNewLabel->SetPosition(CVector2D(pItem->GetPosition().fX + 4, pItem->GetPosition().fY - 4));
}

void CMainMenu::ReloadNews()
{
    delete m_pNewsBrowser;
    m_pNewsBrowser = new CNewsBrowser();
    m_pNewsBrowser->CreateHeadlines();
    m_pNewsBrowser->SetVisible(true);
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::AskUserIfHeWantsToDisconnect
//
// Ask user if he wants to disconnect
//
/////////////////////////////////////////////////////////////
void CMainMenu::AskUserIfHeWantsToDisconnect(uchar menuType)
{
    SStringX strMessage(
        _("This will disconnect you from the current server."
          "\n\nAre you sure you want to disconnect?"));
    CQuestionBox* pQuestionBox = CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow();
    pQuestionBox->Reset();
    pQuestionBox->SetTitle(_("DISCONNECT WARNING"));
    pQuestionBox->SetMessage(strMessage);
    pQuestionBox->SetButton(0, _("No"));
    pQuestionBox->SetButton(1, _("Yes"));
    pQuestionBox->SetCallback(StaticWantsToDisconnectCallBack, (void*)menuType);
    pQuestionBox->Show();
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::ShowNetworkNotReadyWindow
//
// Shows a window with information that the network module is not ready.
//
/////////////////////////////////////////////////////////////
void CMainMenu::ShowNetworkNotReadyWindow()
{
    static auto HideQuestionWindow = [](void* window, uint) { reinterpret_cast<CQuestionBox*>(window)->Hide(); };

    CQuestionBox& window = m_QuestionBox;
    window.Reset();
    window.SetTitle(_("INFORMATION"));
    window.SetMessage("\n\nThe network module is not ready.\nPlease wait a moment and try again.");
    window.SetButton(0, _("OK"));
    window.SetCallback(HideQuestionWindow, &window);
    window.Show();
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::WarnIfLocalServerUnsupported
//
// Returns true if the local server can run on this OS.
// Returns false and shows a dialog if unsupported (e.g. 32-bit OS).
//
/////////////////////////////////////////////////////////////
bool CMainMenu::WarnIfLocalServerUnsupported()
{
    if (!Is64BitOS())
    {
        CCore::GetSingleton().ShowMessageBox(_("Error"), _("Local server is not supported on 32-bit OS, please upgrade"), MB_BUTTON_OK | MB_ICON_ERROR);
        return false;
    }

    return true;
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::StaticWantsToDisconnectCallBack
//
// Callback from disconnect question
//
/////////////////////////////////////////////////////////////
void CMainMenu::StaticWantsToDisconnectCallBack(void* pData, uint uiButton)
{
    CLocalGUI::GetSingleton().GetMainMenu()->WantsToDisconnectCallBack(pData, uiButton);
}

/////////////////////////////////////////////////////////////
//
// CMainMenu::WantsToDisconnectCallBack
//
// Callback from disconnect question.
// If user says it's ok, continue with menu item selection
//
/////////////////////////////////////////////////////////////
void CMainMenu::WantsToDisconnectCallBack(void* pData, uint uiButton)
{
    CCore::GetSingleton().GetLocalGUI()->GetMainMenu()->GetQuestionWindow()->Reset();

    if (uiButton == 1)
    {
        int menuType = (int)pData;
        switch (menuType)
        {
            case MENU_ITEM_HOST_GAME:
                OnHostGameButtonClick();
                break;
            case MENU_ITEM_MAP_EDITOR:
                OnEditorButtonClick();
                break;
            case MENU_ITEM_DISCONNECT:
                OnDisconnectButtonClick();
                break;
            case MENU_ITEM_QUICK_CONNECT:
                OnQuickConnectButtonClick(nullptr, true);
                break;
            default:
                break;
        }
    }
}
