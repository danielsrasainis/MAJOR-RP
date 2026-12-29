/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CPlayerMap.cpp
 *  PURPOSE:     Full screen player map renderer
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include "majorrp_config.h"

using SharedUtil::CalcMTASAPath;
using std::list;

enum
{
    MARKER_SQUARE_INDEX = 0,
    MARKER_UP_TRIANGLE_INDEX = 1,
    MARKER_DOWN_TRIANGLE_INDEX = 2,
    MARKER_FIRST_SPRITE_INDEX = 3,
    MARKER_LAST_SPRITE_INDEX = MARKER_FIRST_SPRITE_INDEX + RADAR_MARKER_LIMIT - 1,
};

constexpr std::array<std::uint32_t, 2> MAP_IMAGE_SIZES = {1024, 2048};

// Which part of the world the map picture shows (metres)
#if MAJORRP_PLAYER_MAP_SIMPLE
// Portland RP: liberty.png starts at the upper edge of the northern hills, without the empty sea around the city (Danex 2026-12-29).
// The same numbers are in the server resource gps, c_waypoint.lua
constexpr float MAP_WORLD_LEFT = -2250.000f;
constexpr float MAP_WORLD_BOTTOM = -2204.590f;
constexpr float MAP_WORLD_SIZE = 4199.707f;
#else
constexpr float MAP_WORLD_LEFT = -3000.0f;
constexpr float MAP_WORLD_BOTTOM = -3000.0f;
constexpr float MAP_WORLD_SIZE = 6000.0f;
#endif
constexpr float MAP_WORLD_CENTRE_X = MAP_WORLD_LEFT + MAP_WORLD_SIZE / 2;
constexpr float MAP_WORLD_CENTRE_Y = MAP_WORLD_BOTTOM + MAP_WORLD_SIZE / 2;

CPlayerMap::CPlayerMap(CClientManager* pManager)
{
    m_failedToLoadTextures = false;

    // Setup our managers
    m_pManager = pManager;
    m_pRadarMarkerManager = pManager->GetRadarMarkerManager();
    m_pRadarAreaManager = m_pManager->GetRadarAreaManager();

    // Set the map bools
    m_bIsPlayerMapEnabled = false;
    m_bForcedState = false;
    m_bIsAttachedToLocal = false;
    m_bHideHelpText = false;

    // Set the movement bools
    m_bIsMovingNorth = false;
    m_bIsMovingSouth = false;
    m_bIsMovingEast = false;
    m_bIsMovingWest = false;
    m_bTextVisible = false;

    // Set the update time to the current time
    m_ulUpdateTime = GetTickCount32();

    // Get the window sizes and set the map variables to default zoom/movement
    m_uiHeight = g_pCore->GetGraphics()->GetViewportHeight();
    m_uiWidth = g_pCore->GetGraphics()->GetViewportWidth();
    m_fZoom = 1;
    m_iHorizontalMovement = 0;
    m_iVerticalMovement = 0;

    // Init texture vars
    m_mapImageTexture = nullptr;
    m_playerMarkerTexture = nullptr;

    // Create all map textures
    CreateAllTextures();

    // Create the text displays for the help text
    const SColorRGBA colorWhiteTransparent(255, 255, 255, 200);
    const SColorRGBA colorWhite(255, 255, 255, 255);
    struct
    {
        SColor  color;
        float   fPosY;
        float   fScale;
        SString strMessage;
    } messageList[] = {
        {colorWhiteTransparent, 0.92f, 1.5f, ""},
        {colorWhite, 0.95f, 1.0f, SString(_("Change mode: %s"), *GetBoundKeyName("radar_attach"))},

        {colorWhite, 0.05f, 1.0f,
         SString(_("Zoom: %s/%s     Movement: %s, %s, %s, %s     Opacity: %s/%s"), *GetBoundKeyName("radar_zoom_in"), *GetBoundKeyName("radar_zoom_out"),
                 *GetBoundKeyName("radar_move_north"), *GetBoundKeyName("radar_move_east"), *GetBoundKeyName("radar_move_south"),
                 *GetBoundKeyName("radar_move_west"), *GetBoundKeyName("radar_opacity_down"), *GetBoundKeyName("radar_opacity_up"))},
        {colorWhite, 0.07f, 1.0f, SString(_("Toggle map: %s     Toggle help text: %s"), *GetBoundKeyName("radar"), *GetBoundKeyName("radar_help"))},
    };

    for (uint i = 0; i < NUMELMS(messageList); i++)
    {
        auto pTextDisplay = m_pManager->GetDisplayManager()->CreateTextDisplay();
        pTextDisplay->SetCaption(messageList[i].strMessage);
        pTextDisplay->SetColor(messageList[i].color);
        pTextDisplay->SetPosition(CVector(0.50f, messageList[i].fPosY, 0));
        pTextDisplay->SetFormat(DT_CENTER | DT_VCENTER);
        pTextDisplay->SetScale(messageList[i].fScale);
        pTextDisplay->SetVisible(false);

        m_HelpTextList.push_back(pTextDisplay);
    }

    // Default to attached to player
    SetAttachedToLocalPlayer(true);

    SetupMapVariables();
}

CPlayerMap::~CPlayerMap()
{
    // Delete our images
    SAFE_RELEASE(m_mapImageTexture);
    SAFE_RELEASE(m_playerMarkerTexture);
#if MAJORRP_PLAYER_MAP_SIMPLE
    SAFE_RELEASE(m_pPortlandEyeOn);
    SAFE_RELEASE(m_pPortlandEyeOff);
    SAFE_RELEASE(m_pPortlandBlur);
#endif
    for (uint i = 0; i < m_markerTextureList.size(); i++)
        SAFE_RELEASE(m_markerTextureList[i]);
    m_markerTextureList.clear();
    m_HelpTextList.clear();
}

void CPlayerMap::CreateOrUpdateMapTexture()
{
#if MAJORRP_PLAYER_MAP_SIMPLE
    // Portland RP: one Liberty City picture (4096x4096) instead of the stock map_1024/map_2048 choice
    const std::uint32_t mapSize = 4096;
    const SString       fileName = "MTA\\cgui\\images\\liberty.png";
#else
    const std::uint32_t mapSize = MAP_IMAGE_SIZES[m_playerMapImageIndex];
    const SString       fileName("MTA\\cgui\\images\\map_%d.png", mapSize);
#endif

    auto* newTexture = g_pCore->GetGraphics()->GetRenderItemManager()->CreateTexture(CalcMTASAPath(fileName), nullptr, false, mapSize, mapSize, RFORMAT_DXT1);
    if (!newTexture)
        throw std::runtime_error("Failed to load map image");

    SAFE_RELEASE(m_mapImageTexture);
    m_mapImageTexture = newTexture;
}

void CPlayerMap::UpdateOrRevertMapTexture(std::size_t newImageIndex)
{
    const std::size_t oldImageIndex = m_playerMapImageIndex;
    try
    {
        m_playerMapImageIndex = newImageIndex;
        CreateOrUpdateMapTexture();
    }
    catch (const std::exception& e)
    {
        m_playerMapImageIndex = oldImageIndex;
        g_pCore->GetConsole()->Printf("Problem updating map image: %s", e.what());
    }
}

void CPlayerMap::CreatePlayerBlipTexture()
{
    m_playerMarkerTexture = g_pCore->GetGraphics()->GetRenderItemManager()->CreateTexture(CalcMTASAPath("MTA\\cgui\\images\\blips\\02.png"));
    if (!m_playerMarkerTexture)
        throw std::runtime_error("Failed to load player blip image");
}

void CPlayerMap::CreateAllTextures()
{
    try
    {
        // Create the map texture
        m_playerMapImageIndex = g_pCore->GetCVars()->GetValue<std::size_t>("mapimage");
        CreateOrUpdateMapTexture();

        // Create the player blip texture
        CreatePlayerBlipTexture();

        // Create the other marker textures
        CreateMarkerTextures();
    }
    catch (const std::exception& e)
    {
        m_failedToLoadTextures = true;
        g_pCore->GetConsole()->Printf("Problem initializing player map: %s", e.what());
    }
}

void CPlayerMap::DoPulse()
{
    const uint uiViewportWidth = g_pCore->GetGraphics()->GetViewportWidth();
    const uint uiViewportHeight = g_pCore->GetGraphics()->GetViewportHeight();
    if (uiViewportWidth > 0 && uiViewportHeight > 0 && (m_bPendingViewportRefresh || m_uiWidth != uiViewportWidth || m_uiHeight != uiViewportHeight))
    {
        m_uiWidth = uiViewportWidth;
        m_uiHeight = uiViewportHeight;
        SetupMapVariables();
        m_bPendingViewportRefresh = false;
    }

    // If our map image exists
    if (IsPlayerMapShowing())
    {
        // If we are following the local player blip
        if (m_bIsAttachedToLocal)
        {
            // Get the latest vars for the map
            SetupMapVariables();
        }

        // If the update time is more than 50ms behind
        if (GetTickCount32() >= m_ulUpdateTime + 50)
        {
            // Set the update time
            m_ulUpdateTime = GetTickCount32();

            // If we are set to moving then do a zoom/move level jump
            if (m_bIsMovingNorth)
            {
                MoveNorth();
            }
            else if (m_bIsMovingSouth)
            {
                MoveSouth();
            }
            else if (m_bIsMovingEast)
            {
                MoveEast();
            }
            else if (m_bIsMovingWest)
            {
                MoveWest();
            }
        }
    }
}

void CPlayerMap::MarkViewportRefreshPending()
{
    m_bPendingViewportRefresh = true;
}

void CPlayerMap::ClearMovementFlags()
{
    m_bIsMovingNorth = false;
    m_bIsMovingSouth = false;
    m_bIsMovingEast = false;
    m_bIsMovingWest = false;
}

//
// Precreate all the textures for the player map markers
//
void CPlayerMap::CreateMarkerTextures()
{
    m_markerTextureList.clear();
    SString strRadarSetDirectory = CalcMTASAPath("MTA\\cgui\\images\\blips\\");

    // Load the 3 shapes
    const char* shapeFileNames[] = {"square.png", "up.png", "down.png"};
    for (uint i = 0; i < NUMELMS(shapeFileNames); i++)
    {
        CTextureItem* pTextureItem = g_pCore->GetGraphics()->GetRenderItemManager()->CreateTexture(PathJoin(strRadarSetDirectory, shapeFileNames[i]));
        m_markerTextureList.push_back(pTextureItem);
    }

    if (m_markerTextureList.size() != MARKER_FIRST_SPRITE_INDEX)
        throw std::runtime_error("Failed to load marker textures [1]");

    // Load the icons
    for (uint i = 0; i < RADAR_MARKER_LIMIT; i++)
    {
        CTextureItem* pTextureItem = g_pCore->GetGraphics()->GetRenderItemManager()->CreateTexture(PathJoin(strRadarSetDirectory, SString("%02u.png", i + 1)));
        m_markerTextureList.push_back(pTextureItem);
    }

    if (m_markerTextureList.size() != MARKER_LAST_SPRITE_INDEX + 1)
        throw std::runtime_error("Failed to load marker textures [2]");
}

//
// Get a texture for a marker, including scale and color
//
CTextureItem* CPlayerMap::GetMarkerTexture(CClientRadarMarker* pMarker, float fLocalZ, float* pfScale, SColor* pColor)
{
    float  fScale = pMarker->GetScale();
    ulong  ulSprite = pMarker->GetSprite();
    SColor color = pMarker->GetColor();

    // Make list index
    uint uiListIndex = 0;

    if (ulSprite)
    {
        // ulSprite >= 1 and <= 63
        // Remap to texture list index
        uiListIndex = ulSprite - 1 + MARKER_FIRST_SPRITE_INDEX;
        color = SColorARGB(255, 255, 255, 255);
        fScale = 1;
    }
    else
    {
        // ulSprite == 0 so draw a square or triangle depending on relative z position
        CVector vecMarker;
        pMarker->GetPosition(vecMarker);

        if (fLocalZ > vecMarker.fZ + 4.0f)
            uiListIndex = MARKER_DOWN_TRIANGLE_INDEX;  // We're higher than this marker, so draw the arrow pointing down
        else if (fLocalZ < vecMarker.fZ - 4.0f)
            uiListIndex = MARKER_UP_TRIANGLE_INDEX;  // We're lower than this entity, so draw the arrow pointing up
        else
            uiListIndex = MARKER_SQUARE_INDEX;  // We're at the same level so draw a square

        fScale /= 4;
    }

    *pfScale = fScale;
    *pColor = color;

    if (uiListIndex >= m_markerTextureList.size())
        return NULL;

    return m_markerTextureList[uiListIndex];
}

void CPlayerMap::DoRender()
{
    bool isMapShowing = IsPlayerMapShowing();
    if (isMapShowing)
    {
        g_pCore->GetGraphics()->RefreshViewportIfNeeded();
        if (!g_pCore->GetGraphics()->GetRenderItemManager()->IsUsingDefaultRenderTarget())
        {
            g_pCore->GetGraphics()->GetRenderItemManager()->RestoreDefaultRenderTarget();
        }
        g_pCore->GetGraphics()->ApplyMTARenderViewportIfNeeded();
        const uint uiViewportWidth = g_pCore->GetGraphics()->GetViewportWidth();
        const uint uiViewportHeight = g_pCore->GetGraphics()->GetViewportHeight();
        if (uiViewportWidth > 0 && uiViewportHeight > 0 && (m_bPendingViewportRefresh || m_uiWidth != uiViewportWidth || m_uiHeight != uiViewportHeight))
        {
            m_uiWidth = uiViewportWidth;
            m_uiHeight = uiViewportHeight;
            SetupMapVariables();
            m_bPendingViewportRefresh = false;
        }
    }

#if MAJORRP_PLAYER_MAP_SIMPLE
    PortlandUpdateCursor(isMapShowing && !m_failedToLoadTextures);
#endif

    // Render if showing and textures are all loaded
    if (isMapShowing && !m_failedToLoadTextures)
    {
        IDirect3DDevice9* pDevice = g_pCore->GetGraphics()->GetDevice();
        D3DVIEWPORT9      prevViewport = {};
        RECT              prevScissor = {};
        DWORD             prevScissorEnable = FALSE;
        bool              restoreViewport = false;
        bool              restoreScissor = false;

        if (pDevice && m_uiWidth > 0 && m_uiHeight > 0)
        {
            if (SUCCEEDED(pDevice->GetViewport(&prevViewport)))
                restoreViewport = true;
            if (SUCCEEDED(pDevice->GetScissorRect(&prevScissor)))
                restoreScissor = true;
            pDevice->GetRenderState(D3DRS_SCISSORTESTENABLE, &prevScissorEnable);

            D3DVIEWPORT9 viewport = {};
            viewport.X = 0;
            viewport.Y = 0;
            viewport.Width = m_uiWidth;
            viewport.Height = m_uiHeight;
            viewport.MinZ = 0.0f;
            viewport.MaxZ = 1.0f;
            pDevice->SetViewport(&viewport);

            RECT fullRect = {0, 0, static_cast<LONG>(m_uiWidth), static_cast<LONG>(m_uiHeight)};
            pDevice->SetScissorRect(&fullRect);
            pDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
        }

#if MAJORRP_PLAYER_MAP_SIMPLE
        // Portland RP: no map settings any more, the picture is always fully visible
        const SColorARGB mapColor(255, 255, 255, 255);
#else
        // Get the alpha value from the settings
        int mapAlpha;
        g_pCore->GetCVars()->Get("mapalpha", mapAlpha);
        const SColorARGB mapColor(mapAlpha, 255, 255, 255);

        // Update the image if the user changed it via a setting
        auto mapImageIndex = g_pCore->GetCVars()->GetValue<std::size_t>("mapimage");
        if (mapImageIndex != m_playerMapImageIndex)
        {
            UpdateOrRevertMapTexture(mapImageIndex);
        }
#endif

#if MAJORRP_PLAYER_MAP_SIMPLE
        PortlandDrawBlur();
#endif
        g_pCore->GetGraphics()->DrawTexture(m_mapImageTexture, static_cast<float>(m_iMapMinX), static_cast<float>(m_iMapMinY),
                                            m_fMapSize / m_mapImageTexture->m_uiSizeX, m_fMapSize / m_mapImageTexture->m_uiSizeY, 0.0f, 0.0f, 0.0f, mapColor);

        // Grab the info for the local player blip
        CVector2D vecLocalPos;
        CVector   vecLocal;
        CVector   vecLocalRot;
        if (m_pManager->GetCamera()->IsInFixedMode())
        {
            m_pManager->GetCamera()->GetPosition(vecLocal);
            m_pManager->GetCamera()->GetRotationDegrees(vecLocalRot);
        }
        else
        {
            CClientPlayer* pLocalPlayer = m_pManager->GetPlayerManager()->GetLocalPlayer();
            if (!pLocalPlayer)
                return;
            pLocalPlayer->GetPosition(vecLocal);
            pLocalPlayer->GetRotationDegrees(vecLocalRot);
        }

        CalculateEntityOnScreenPosition(vecLocal, vecLocalPos);

#if MAJORRP_PLAYER_MAP_SIMPLE
        // Portland RP: blips have one size on screen (20 px at 1080p) whatever the size of their picture
        const float fBlipScale = std::max(1.0f, m_uiHeight / 720.0f);
        const float fBlipPixels = 20.0f * m_uiHeight / 1080.0f;
        float       fMouseX = 0, fMouseY = 0;
        const bool  bHasMouse = m_bPortlandCursor && PortlandGetMouse(fMouseX, fMouseY);
#endif
        // Now loop our radar areas
        unsigned short                          usDimension = m_pRadarAreaManager->GetDimension();
        CClientRadarArea*                       pArea = NULL;
        list<CClientRadarArea*>::const_iterator areaIter = m_pRadarAreaManager->IterBegin();
        for (; areaIter != m_pRadarAreaManager->IterEnd(); ++areaIter)
        {
            pArea = *areaIter;

            if (pArea->GetDimension() == usDimension)
            {
                // Grab the area image and calculate the position to put it on the screen
                CVector2D vecPos;
                CalculateEntityOnScreenPosition(pArea, vecPos);

                // Get the area size and work out the ratio
                CVector2D vecSize;
                float     fX = (*areaIter)->GetSize().fX;
                float     fY = (*areaIter)->GetSize().fY;
                float     fRatio = MAP_WORLD_SIZE / m_fMapSize;

                // Calculate the size of the area
                vecSize.fX = static_cast<float>(fX / fRatio);
                vecSize.fY = static_cast<float>(fY / fRatio);

                SColor color = pArea->GetColor();
                if (pArea->IsFlashing())
                {
                    color.A = static_cast<unsigned char>(color.A * pArea->GetAlphaFactor());
                }

                g_pCore->GetGraphics()->DrawRectangle(vecPos.fX, vecPos.fY, vecSize.fX, -vecSize.fY, color);
            }
        }

        // Now loop our radar markers
        usDimension = m_pRadarMarkerManager->GetDimension();
        list<CClientRadarMarker*>::const_iterator markerIter = m_pRadarMarkerManager->IterBegin();
        for (; markerIter != m_pRadarMarkerManager->IterEnd(); ++markerIter)
        {
#if MAJORRP_PLAYER_MAP_SIMPLE
            // Portland RP: types the player hid in the legend are not drawn
            if (PortlandBlipListed(*markerIter) && !m_PortlandHidden.count((*markerIter)->GetSprite()))
#else
            if ((*markerIter)->IsVisible() && (*markerIter)->GetDimension() == usDimension)
#endif
            {
                // Grab the marker image and calculate the position to put it on the screen
                float         fScale = 1;
                SColor        color;
                CTextureItem* pTexture = GetMarkerTexture(*markerIter, vecLocal.fZ, &fScale, &color);

                if (pTexture)
                {
                    CVector2D vecPos;
                    CalculateEntityOnScreenPosition(*markerIter, vecPos);
#if MAJORRP_PLAYER_MAP_SIMPLE
                    if ((*markerIter)->GetSprite() && pTexture->m_uiSizeX > 0)
                        fScale = fBlipPixels / pTexture->m_uiSizeX;
                    else
                        fScale *= fBlipScale;
#endif
                    g_pCore->GetGraphics()->DrawTexture(pTexture, vecPos.fX, vecPos.fY, fScale, fScale, 0.0f, 0.5f, 0.5f, color);
                }
            }
        }

#if MAJORRP_PLAYER_MAP_SIMPLE
        // Portland RP: your arrow a bit bigger than the blips so you find it quickly, then legend and blip name
        const float fArrowScale = m_playerMarkerTexture->m_uiSizeX > 0 ? 26.0f * m_uiHeight / 1080.0f / m_playerMarkerTexture->m_uiSizeX : fBlipScale;
        g_pCore->GetGraphics()->DrawTexture(m_playerMarkerTexture, vecLocalPos.fX, vecLocalPos.fY, fArrowScale, fArrowScale, vecLocalRot.fZ, 0.5f, 0.5f);
        PortlandDrawLegend(fMouseX, fMouseY, bHasMouse);
#else
        g_pCore->GetGraphics()->DrawTexture(m_playerMarkerTexture, vecLocalPos.fX, vecLocalPos.fY, 1.0, 1.0, vecLocalRot.fZ, 0.5f, 0.5f);
#endif

        if (pDevice)
        {
            if (restoreViewport)
                pDevice->SetViewport(&prevViewport);
            if (restoreScissor)
                pDevice->SetScissorRect(&prevScissor);
            pDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, prevScissorEnable);
        }
    }

    // Update visibility of help text
#if MAJORRP_PLAYER_MAP_SIMPLE
    bool bRequiredTextVisible = false;  // Portland RP: no key help text over the map
#else
    bool bRequiredTextVisible = isMapShowing && !m_bHideHelpText;
#endif
    if (bRequiredTextVisible != m_bTextVisible)
    {
        m_bTextVisible = bRequiredTextVisible;
        for (uint i = 0; i < m_HelpTextList.size(); i++)
            m_HelpTextList[i]->SetVisible(m_bTextVisible);

        SetupMapVariables();
    }
}

void CPlayerMap::SetPlayerMapEnabled(bool show)
{
    bool alreadyEnabled = (m_bIsPlayerMapEnabled || m_bForcedState);
    bool definitiveShow = (show || m_bForcedState);
    if (alreadyEnabled != definitiveShow)
    {
        InternalSetPlayerMapEnabled(definitiveShow);
    }
    m_bIsPlayerMapEnabled = show;
}

void CPlayerMap::SetForcedState(bool state)
{
    bool currState = (m_bIsPlayerMapEnabled || m_bForcedState);
    bool definitiveState = (m_bIsPlayerMapEnabled || state);
    if (currState != definitiveState)
    {
        InternalSetPlayerMapEnabled(definitiveState);
    }
    m_bForcedState = state;
}

void CPlayerMap::InternalSetPlayerMapEnabled(bool enable)
{
    if (enable)
    {
        m_bChatVisible = g_pCore->IsChatVisible();
        m_bChatInputBlocked = g_pCore->IsChatInputBlocked();
        m_bDebugVisible = g_pCore->IsDebugVisible();

        g_pGame->GetHud()->Disable(true);
        g_pMultiplayer->HideRadar(true);
        g_pCore->SetChatVisible(false);
        g_pCore->SetDebugVisible(false);
    }
    else
    {
        g_pGame->GetHud()->Disable(false);
        g_pMultiplayer->HideRadar(false);
        g_pCore->SetChatVisible(m_bChatVisible, m_bChatInputBlocked);
        g_pCore->SetDebugVisible(m_bDebugVisible);
    }
}

bool CPlayerMap::CalculateEntityOnScreenPosition(CClientEntity* pEntity, CVector2D& vecLocalPos)
{
    // If the entity exists
    if (pEntity)
    {
        // Get the Entities ingame position
        CVector vecPosition;
        pEntity->GetPosition(vecPosition);

        // Adjust to the map variables and create the map ratio
        float fX = vecPosition.fX - MAP_WORLD_LEFT;
        float fY = vecPosition.fY - MAP_WORLD_BOTTOM;
        float fRatio = MAP_WORLD_SIZE / m_fMapSize;

        // Calculate the screen position for the marker
        vecLocalPos.fX = static_cast<float>(m_iMapMinX) + (fX / fRatio);
        vecLocalPos.fY = static_cast<float>(m_iMapMaxY) - (fY / fRatio);

        // If the position is on the screen
        if (vecLocalPos.fX >= 0.0f && vecLocalPos.fX <= static_cast<float>(m_uiWidth) && vecLocalPos.fY >= 0.0f &&
            vecLocalPos.fY <= static_cast<float>(m_uiHeight))
        {
            // Then return true as it is on the screen
            return true;
        }
    }

    // Return false as it is not on the screen
    return false;
}

bool CPlayerMap::CalculateEntityOnScreenPosition(CVector vecPosition, CVector2D& vecLocalPos)
{
    // Adjust to the map variables and create the map ratio
    float fX = vecPosition.fX - MAP_WORLD_LEFT;
    float fY = vecPosition.fY - MAP_WORLD_BOTTOM;
    float fRatio = MAP_WORLD_SIZE / m_fMapSize;

    // Calculate the screen position for the marker
    vecLocalPos.fX = static_cast<float>(m_iMapMinX) + (fX / fRatio);
    vecLocalPos.fY = static_cast<float>(m_iMapMaxY) - (fY / fRatio);

    // If the position is on the screen
    if (vecLocalPos.fX >= 0.0f && vecLocalPos.fX <= static_cast<float>(m_uiWidth) && vecLocalPos.fY >= 0.0f && vecLocalPos.fY <= static_cast<float>(m_uiHeight))
    {
        // Then return true as it is on the screen
        return true;
    }

    // Return false as it is not on the screen
    return false;
}

void CPlayerMap::SetupMapVariables()
{
    // Calculate the map size and the middle of the screen coords
    m_fMapSize = static_cast<float>(m_uiHeight * m_fZoom);
    int iMiddleX = static_cast<int>(m_uiWidth / 2);
    int iMiddleY = static_cast<int>(m_uiHeight / 2);

    // If we are attached to the local player and zoomed in at all
    if (m_bIsAttachedToLocal && m_fZoom > 1)
    {
        // Get the local player position
        CVector        vec;
        CClientPlayer* pLocalPlayer = m_pManager->GetPlayerManager()->GetLocalPlayer();
        if (pLocalPlayer)
            pLocalPlayer->GetPosition(vec);

        // Calculate the maps min and max vector positions putting the local player in the middle of the map
        m_iMapMinX = static_cast<int>(iMiddleX - (iMiddleY * m_fZoom) - (((vec.fX - MAP_WORLD_CENTRE_X) * m_fMapSize) / MAP_WORLD_SIZE));
        m_iMapMaxX = static_cast<int>(m_iMapMinX + m_fMapSize);
        m_iMapMinY = static_cast<int>(iMiddleY - (iMiddleY * m_fZoom) + (((vec.fY - MAP_WORLD_CENTRE_Y) * m_fMapSize) / MAP_WORLD_SIZE));
        m_iMapMaxY = static_cast<int>(m_iMapMinY + m_fMapSize);

        // If we are moving the map too far then stop centering the local player blip
        if (m_iMapMinX > 0)
        {
            m_iMapMinX = 0;
            m_iMapMaxX = static_cast<int>(m_iMapMinX + m_fMapSize);
        }
        else if (m_iMapMaxX <= static_cast<int>(m_uiWidth))
        {
            m_iMapMaxX = m_uiWidth;
            m_iMapMinX = static_cast<int>(m_iMapMaxX - m_fMapSize);
        }

        if (m_iMapMinY > 0)
        {
            m_iMapMinY = 0;
            m_iMapMaxY = static_cast<int>(m_iMapMinY + m_fMapSize);
        }
        else if (m_iMapMaxY <= static_cast<int>(m_uiHeight))
        {
            m_iMapMaxY = m_uiHeight;
            m_iMapMinY = static_cast<int>(m_iMapMaxY - m_fMapSize);
        }
    }
    // If we are in free roam mode or not zoomed in
    else
    {
        // Set the maps min and max vector positions relative to the movement selected (the whole map is always in the middle)
        const float fMovementX = m_fZoom > 1 ? m_iHorizontalMovement - MAP_WORLD_CENTRE_X : 0.0f;
        const float fMovementY = m_fZoom > 1 ? m_iVerticalMovement - MAP_WORLD_CENTRE_Y : 0.0f;
        m_iMapMinX = static_cast<int>(iMiddleX - (iMiddleY * m_fZoom) - ((fMovementX * m_fMapSize) / MAP_WORLD_SIZE));
        m_iMapMaxX = static_cast<int>(m_iMapMinX + m_fMapSize);
        m_iMapMinY = static_cast<int>(iMiddleY - (iMiddleY * m_fZoom) + ((fMovementY * m_fMapSize) / MAP_WORLD_SIZE));
        m_iMapMaxY = static_cast<int>(m_iMapMinY + m_fMapSize);

        // If we are zoomed in
        if (m_fZoom > 1)
        {
            if (m_iMapMinX >= 0)
            {
                m_iMapMinX = 0;
                m_iMapMaxX = static_cast<int>(m_iMapMinX + m_fMapSize);
            }
            else if (m_iMapMaxX <= static_cast<int>(m_uiWidth))
            {
                m_iMapMaxX = m_uiWidth;
                m_iMapMinX = static_cast<int>(m_iMapMaxX - m_fMapSize);
            }

            if (m_iMapMinY >= 0)
            {
                m_iMapMinY = 0;
                m_iMapMaxY = static_cast<int>(m_iMapMinY + m_fMapSize);
            }
            else if (m_iMapMaxY <= static_cast<int>(m_uiHeight))
            {
                m_iMapMaxY = m_uiHeight;
                m_iMapMinY = static_cast<int>(m_iMapMaxY - m_fMapSize);
            }
        }
        // If we are not zoomed in
        else
        {
            // Set the movement margins to 0
            m_iHorizontalMovement = 0;
            m_iVerticalMovement = 0;
        }
    }

    // Show mode only when zoomed in
    if (!m_HelpTextList.empty())
    {
        m_HelpTextList[0]->SetVisible(m_fZoom > 1 && m_bTextVisible);
        m_HelpTextList[1]->SetVisible(m_fZoom > 1 && m_bTextVisible);
    }
}

void CPlayerMap::ZoomIn()
{
    if (m_fZoom <= 4)
    {
        m_fZoom = m_fZoom * 2;
        SetupMapVariables();
    }
}

void CPlayerMap::ZoomOut()
{
#if MAJORRP_PLAYER_MAP_SIMPLE
    if (m_fZoom > 1)  // Portland RP: never smaller than the whole map (Danex 2026-12-02)
#else
    if (m_fZoom >= 1)
#endif
    {
        m_fZoom = m_fZoom / 2;

        if (m_fZoom > 1)
        {
            m_iVerticalMovement = static_cast<int>(m_iVerticalMovement / 1.7f);
            m_iHorizontalMovement = static_cast<int>(m_iHorizontalMovement / 1.7f);
        }
        else
        {
            m_iVerticalMovement = 0;
            m_iHorizontalMovement = 0;
            // Stop the movement
            m_bIsMovingNorth = false;
            m_bIsMovingSouth = false;
            m_bIsMovingEast = false;
            m_bIsMovingWest = false;
        }

        SetupMapVariables();
    }
}

void CPlayerMap::MoveNorth()
{
    if (!m_bIsAttachedToLocal)
    {
        if (m_fZoom > 1)
        {
            if (m_iMapMinY >= 0)
            {
                m_iMapMinY = 0;
                m_iMapMaxY = static_cast<int>(m_iMapMinY + m_fMapSize);
            }
            else
            {
                m_iVerticalMovement = m_iVerticalMovement + 20;
                SetupMapVariables();
            }
        }
    }
}

void CPlayerMap::MoveSouth()
{
    if (!m_bIsAttachedToLocal)
    {
        if (m_fZoom > 1)
        {
            if (m_iMapMaxY <= static_cast<int>(m_uiHeight))
            {
                m_iMapMaxY = m_uiHeight;
                m_iMapMinY = static_cast<int>(m_iMapMaxY - m_fMapSize);
            }
            else
            {
                m_iVerticalMovement = m_iVerticalMovement - 20;
                SetupMapVariables();
            }
        }
    }
}

void CPlayerMap::MoveEast()
{
    if (!m_bIsAttachedToLocal)
    {
        if (m_fZoom > 1)
        {
            if (m_iMapMaxX <= static_cast<int>(m_uiWidth))
            {
                m_iMapMaxX = m_uiWidth;
                m_iMapMinX = static_cast<int>(m_iMapMaxX - m_fMapSize);
            }
            else
            {
                m_iHorizontalMovement = m_iHorizontalMovement + 20;
                SetupMapVariables();
            }
        }
    }
}

void CPlayerMap::MoveWest()
{
    if (!m_bIsAttachedToLocal)
    {
        if (m_fZoom > 1)
        {
            if (m_iMapMinX >= 0)
            {
                m_iMapMinX = 0;
                m_iMapMaxX = static_cast<int>(m_iMapMinX + m_fMapSize);
            }
            else
            {
                m_iHorizontalMovement = m_iHorizontalMovement - 20;
                SetupMapVariables();
            }
        }
    }
}

void CPlayerMap::SetAttachedToLocalPlayer(bool bIsAttachedToLocal)
{
    m_bIsAttachedToLocal = bIsAttachedToLocal;
    SetupMapVariables();

    if (m_bIsAttachedToLocal)
        m_HelpTextList[0]->SetCaption(_("Following Player"));
    else
        m_HelpTextList[0]->SetCaption(_("Free Movement"));
}

bool CPlayerMap::IsPlayerMapShowing()
{
    return ((m_bIsPlayerMapEnabled || m_bForcedState) && m_mapImageTexture && m_playerMarkerTexture &&
            (!g_pCore->GetConsole()->IsVisible() && !g_pCore->IsMenuVisible()));
}

bool CPlayerMap::GetBoundingBox(CVector& vecMin, CVector& vecMax)
{
    // If our map image exists (Values are not calculated unless map is showing)
    if (IsPlayerMapShowing())
    {
        // Scripts expect the place of the whole world (-3000 to 3000) on the screen
        const float fScale = m_fMapSize / MAP_WORLD_SIZE;
        vecMin.fX = m_iMapMinX + (-3000.0f - MAP_WORLD_LEFT) * fScale;
        vecMax.fX = vecMin.fX + 6000.0f * fScale;

        vecMax.fY = m_iMapMaxY - (-3000.0f - MAP_WORLD_BOTTOM) * fScale;
        vecMin.fY = vecMax.fY - 6000.0f * fScale;

        return true;
    }
    else
    {
        return false;
    }
}

void CPlayerMap::ToggleHelpText()
{
    m_bHideHelpText = !m_bHideHelpText;
}

SString CPlayerMap::GetBoundKeyName(const SString& strCommand)
{
    CCommandBind* pCommandBind = g_pCore->GetKeyBinds()->GetBindFromCommand(strCommand, 0, 0, 0, false, 0);
    if (!pCommandBind)
        return strCommand;
    return pCommandBind->boundKey->szKey;
}

#if MAJORRP_PLAYER_MAP_SIMPLE
/////////////////////////////////////////////////////////////////////////////
//
// Portland RP: F11 map legend (Danex, 2026-12-01)
//
// The server used to draw its own big map (maximap resource) only to get a legend with blip names.
// The client map now does it itself, so every server gets it for free and maximap can go:
//   - legend on the right: one row per blip type on the map, with how many there are
//   - click a row: the map flies to the nearest one (next click: the next nearest)
//   - box on the right of a row: show / hide that type (remembered in MTA\config\map_filters.txt)
//   - < > switch the legend tab (All, Services, Vehicles, Shops & Fun, Property, Other)
//   - mouse wheel zooms at the cursor, left drag moves the map, hovering a blip shows its name
// Blip names come from the element data "blip:name" (as maximap used), else the type name below.
//
/////////////////////////////////////////////////////////////////////////////

namespace
{
    // Legend names. Danex's list (2026-12-02) for the Portland blips, else the GTA name of the icon.
    const char* const PORTLAND_ICON_NAMES[] = {
        "Marker",               // 0
        "Destination", // 1
        "Centre",               // 2
        "Map Here",             // 3
        "North",                // 4
        "Airyard",              // 5
        "Ammu-Nation",          // 6
        "Car Wash", // 7
        "Hunting", // 8
        "Boat Shop", // 9
        "Burger Shot",          // 10
        "Crusher", // 11
        "Pawn Shop",            // 12
        "Cesar",                // 13
        "Cluckin' Bell",        // 14
        "Carl",                 // 15
        "Airport", // 16
        "Casino", // 17
        "Shooting Range",       // 18
        "City Hall", // 19
        "Fire Station",         // 20
        "XXX", // 21
        "Hospital", // 22
        "Loco Low Co.",         // 23
        "Madd Dogg",            // 24
        "Caligula's",           // 25
        "Mission",              // 26
        "Tuning", // 27
        "OG Loc",               // 28
        "Well Stacked Pizza",   // 29
        "Police Department", // 30
        "Your Property", // 31
        "Property For Sale",    // 32
        "Race",                 // 33
        "Towing", // 34
        "Safehouse",            // 35
        "DMV", // 36
        "Mystery",              // 37
        "Sweet",                // 38
        "Tattoo Parlour",       // 39
        "The Truth",            // 40
        "Waypoint",             // 41
        "Toreno's Ranch",       // 42
        "Triads",               // 43
        "Four Dragons",         // 44
        "Clothes Shop", // 45
        "Woozie",               // 46
        "Zero's RC Shop",       // 47
        "Public Parking", // 48
        "Bar",                  // 49
        "Weed Dealer", // 50
        "Electric Charge", // 51
        "Bank", // 52
        "Flag",                 // 53
        "GYM", // 54
        "Gas Station", // 55
        "Fish Buyer",           // 56
        "Runway",               // 57
        "Gang (Ballas)",        // 58
        "Gang (Grove)",         // 59
        "Carshop", // 60
        "Industrial Carshop", // 61
        "Motorcycle Shop", // 62
        "Pay'N'Spray", // 63
    };

    SString PortlandIconName(unsigned long ulIcon)
    {
        if (ulIcon < NUMELMS(PORTLAND_ICON_NAMES))
            return PORTLAND_ICON_NAMES[ulIcon];
        return SString("Icon %u", (uint)ulIcon);
    }

    // Legend tabs, as in maximap. "All" and "Other" are filled in by PortlandTabHas.
    struct SPortlandTab
    {
        const char*               szName;
        std::vector<unsigned long> icons;
    };
    const SPortlandTab PORTLAND_TABS[] = {
        {"ALL", {}},
        {"SERVICES", {19, 52, 22, 30, 36, 16, 34, 48, 56, 20}},
        {"VEHICLES", {60, 61, 62, 9, 55, 51, 27, 63, 7, 11}},
        {"SHOPS & FUN", {45, 12, 17, 54, 50, 8, 6, 39, 10, 14, 29, 49}},
        {"PROPERTY", {31, 32, 35}},
        {"OTHER", {}},
    };
    const int PORTLAND_TAB_COUNT = static_cast<int>(sizeof(PORTLAND_TABS) / sizeof(PORTLAND_TABS[0]));

    bool PortlandTabHas(int iTab, unsigned long ulIcon)
    {
        if (iTab == 0)
            return true;
        if (iTab == PORTLAND_TAB_COUNT - 1)
        {
            // Other: every icon that is in none of the named tabs
            for (int i = 1; i < PORTLAND_TAB_COUNT - 1; i++)
                for (unsigned long ul : PORTLAND_TABS[i].icons)
                    if (ul == ulIcon)
                        return false;
            return true;
        }
        for (unsigned long ul : PORTLAND_TABS[iTab].icons)
            if (ul == ulIcon)
                return true;
        return false;
    }

    // Colours (Portland RP orange accent, dark panels as in the approved preview)
    const SColor COLOR_PANEL = SColorARGB(215, 18, 20, 24);
    const SColor COLOR_ROW_A = SColorARGB(40, 255, 255, 255);
    const SColor COLOR_ROW_B = SColorARGB(18, 255, 255, 255);
    const SColor COLOR_ROW_HOVER = SColorARGB(90, 242, 140, 40);
    const SColor COLOR_ORANGE = SColorARGB(255, 242, 140, 40);
    const SColor COLOR_WHITE = SColorARGB(255, 255, 255, 255);
    const SColor COLOR_GREY = SColorARGB(255, 170, 170, 175);
    const SColor COLOR_DIM = SColorARGB(140, 200, 200, 200);

    constexpr DWORD TEXT_LEFT = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP;
    constexpr DWORD TEXT_RIGHT = DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP;
    constexpr DWORD TEXT_CENTER = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP;
}  // namespace

// Show the mouse while the map is open (and give it back when it closes) so the legend can be clicked
void CPlayerMap::PortlandUpdateCursor(bool bMapShowing)
{
    if (bMapShowing == m_bPortlandCursor)
        return;
    m_bPortlandCursor = bMapShowing;
    if (bMapShowing)
    {
        m_bPortlandCursorWasForced = g_pCore->IsCursorForcedVisible();
        g_pCore->ForceCursorVisible(true, true);
        PortlandLoadFilters();
    }
    else
    {
        // A script that showed the cursor before the map opened keeps it
        if (!m_bPortlandCursorWasForced)
            g_pCore->ForceCursorVisible(false);
    }
}

bool CPlayerMap::PortlandGetMouse(float& fX, float& fY)
{
    POINT point;
    if (!GetCursorPos(&point))
        return false;
    if (!ScreenToClient(g_pCore->GetHookedWindow(), &point))
        return false;
    fX = static_cast<float>(point.x);
    fY = static_cast<float>(point.y);
    return fX >= 0 && fY >= 0 && fX <= m_uiWidth && fY <= m_uiHeight;
}

// Blips that are drawn and counted in the legend (same rules as maximap)
bool CPlayerMap::PortlandBlipListed(CClientRadarMarker* pMarker)
{
    if (!pMarker->IsVisible() || pMarker->GetDimension() != m_pRadarMarkerManager->GetDimension())
        return false;
    // A blip attached to you is your own arrow, which is drawn on its own
    CClientEntity* pAttachedTo = pMarker->GetAttachedTo();
    if (pAttachedTo && pAttachedTo == m_pManager->GetPlayerManager()->GetLocalPlayer())
        return false;
    bool bSkip = false;
    if (pMarker->GetCustomDataBool("DoNotDrawOnMaximap", bSkip, false) && bSkip)
        return false;
    return true;
}

void CPlayerMap::PortlandLoadFilters()
{
    m_PortlandHidden.clear();
    SString strData;
    if (!FileLoad(CalcMTASAPath("MTA\\config\\map_filters.txt"), strData))
        return;
    std::vector<SString> parts;
    strData.Split(",", parts);
    for (const SString& part : parts)
        if (!part.empty())
            m_PortlandHidden.insert(static_cast<unsigned long>(atoi(part)));
}

void CPlayerMap::PortlandSaveFilters()
{
    SString strData;
    for (unsigned long ulIcon : m_PortlandHidden)
        strData += SString("%u,", (uint)ulIcon);
    FileSave(CalcMTASAPath("MTA\\config\\map_filters.txt"), strData);
}

// Point the map at a world position (free movement, so it stays there)
void CPlayerMap::PortlandCentreOn(float fWorldX, float fWorldY)
{
    m_bIsAttachedToLocal = false;
    m_iHorizontalMovement = static_cast<int>(fWorldX);
    m_iVerticalMovement = static_cast<int>(fWorldY);
    SetupMapVariables();
}

// Mouse wheel: zoom in or out keeping the spot under the cursor where it is
void CPlayerMap::PortlandZoomAt(float fScreenX, float fScreenY, bool bIn)
{
    if (bIn ? m_fZoom > 4 : m_fZoom <= 1)
        return;

    const float fWorldX = (fScreenX - m_iMapMinX) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_LEFT;
    const float fWorldY = (m_iMapMaxY - fScreenY) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_BOTTOM;
    const float fMiddleX = m_uiWidth / 2.0f;
    const float fMiddleY = m_uiHeight / 2.0f;

    m_fZoom = bIn ? m_fZoom * 2 : m_fZoom / 2;
    const float fNewSize = m_uiHeight * m_fZoom;
    PortlandCentreOn(fWorldX - (fScreenX - fMiddleX) * MAP_WORLD_SIZE / fNewSize, fWorldY + (fScreenY - fMiddleY) * MAP_WORLD_SIZE / fNewSize);
}

// Legend row click: nearest place of that type first, the next nearest on the next click
void CPlayerMap::PortlandJumpToIcon(unsigned long ulIcon, int iDelta)
{
    CVector vecLocal;
    if (CClientPlayer* pLocalPlayer = m_pManager->GetPlayerManager()->GetLocalPlayer())
        pLocalPlayer->GetPosition(vecLocal);

    std::vector<std::pair<float, CVector>> places;
    for (auto iter = m_pRadarMarkerManager->IterBegin(); iter != m_pRadarMarkerManager->IterEnd(); ++iter)
    {
        CClientRadarMarker* pMarker = *iter;
        if (pMarker->GetSprite() != ulIcon || !PortlandBlipListed(pMarker))
            continue;
        CVector vecPos;
        pMarker->GetPosition(vecPos);
        places.push_back({CVector2D(vecPos.fX - vecLocal.fX, vecPos.fY - vecLocal.fY).Length(), vecPos});
    }
    if (places.empty())
        return;
    std::sort(places.begin(), places.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    // The row's < n > shows which one is selected: 1 = the nearest. Name click goes to it, arrows go back / on.
    const int iCount = static_cast<int>(places.size());
    int&      iCurrent = m_PortlandCycle[ulIcon];
    iCurrent = ((iCurrent + iDelta) % iCount + iCount) % iCount;
    const CVector& vecTarget = places[iCurrent].second;

    if (m_fZoom < 4)
        m_fZoom = 4;
    PortlandCentreOn(vecTarget.fX, vecTarget.fY);
}

void CPlayerMap::PortlandDrawLegend(float fMouseX, float fMouseY, bool bHasMouse)
{
    CGraphicsInterface* pGraphics = g_pCore->GetGraphics();
    const float         u = m_uiHeight / 1080.0f;  // everything is laid out for 1080p and scaled

    ID3DXFont* pHeadFont = pGraphics->GetFont(FONT_ANTON, nullptr, 1.05f * u, "portland-map-head");
    ID3DXFont* pTitleFont = pGraphics->GetFont(FONT_ANTON, nullptr, 1.6f * u, "portland-map-title");
    ID3DXFont* pRowFont = pGraphics->GetFont(FONT_DEFAULT, nullptr, 1.12f * u, "portland-map-row");
    auto       text = [&](float x1, float y1, float x2, float y2, SColor color, const SString& str, ID3DXFont* pFont, DWORD format) {
        pGraphics->DrawString((int)x1, (int)y1, (int)x2, (int)y2, color, str, 1.0f, 1.0f, format, pFont);
    };
    auto inside = [&](float x, float y, float w, float h) { return bHasMouse && fMouseX >= x && fMouseX <= x + w && fMouseY >= y && fMouseY <= y + h; };

    m_PortlandHits.clear();

    // The blip types on the map now
    std::map<unsigned long, int> counts;
    for (auto iter = m_pRadarMarkerManager->IterBegin(); iter != m_pRadarMarkerManager->IterEnd(); ++iter)
    {
        if (PortlandBlipListed(*iter))
            counts[(*iter)->GetSprite()]++;
    }

    // Eye pictures for show / hide (Danex's visibility_on / visibility_off)
    if (!m_bPortlandEyesTried)
    {
        m_bPortlandEyesTried = true;
        CRenderItemManagerInterface* pRenderItemManager = pGraphics->GetRenderItemManager();
        m_pPortlandEyeOn = pRenderItemManager->CreateTexture(CalcMTASAPath("MTA\\cgui\\images\\UI\\visibility_on.png"));
        m_pPortlandEyeOff = pRenderItemManager->CreateTexture(CalcMTASAPath("MTA\\cgui\\images\\UI\\visibility_off.png"));
    }

    // Rows of this tab: types that are on the map now, or that the player hid
    std::vector<unsigned long> rows;
    for (unsigned long ulIcon = 0; ulIcon <= RADAR_MARKER_LIMIT; ulIcon++)
        if (PortlandTabHas(m_iPortlandTab, ulIcon) && (counts.count(ulIcon) || m_PortlandHidden.count(ulIcon)))
            rows.push_back(ulIcon);

    const float x = m_uiWidth - 410 * u;
    const float w = 380 * u;
    float       y = 30 * u;
    const float rowH = 40 * u;
    const int   iMaxRows = std::max(3, static_cast<int>((m_uiHeight - 330 * u) / rowH));
    const int   iShownRows = std::max(1, std::min(iMaxRows, static_cast<int>(rows.size())));
    m_iPortlandMaxScroll = std::max(0, static_cast<int>(rows.size()) - iMaxRows);
    m_iPortlandScroll = Clamp(0, m_iPortlandScroll, m_iPortlandMaxScroll);

    const float panelH = 60 * u + 48 * u + iShownRows * rowH + 14 * u;
    pGraphics->DrawRectangle(x, y, w, panelH, COLOR_PANEL);
    m_fPortlandPanel[0] = x;
    m_fPortlandPanel[1] = y;
    m_fPortlandPanel[2] = w;
    m_fPortlandPanel[3] = panelH;

    // Header
    text(x + 20 * u, y, x + w, y + 60 * u, COLOR_WHITE, "LEGEND", pHeadFont, TEXT_LEFT);
    y += 60 * u;

    // Tab bar: < NAME >
    const float btn = 40 * u;
    for (int i = 0; i < 2; i++)
    {
        const float bx = i == 0 ? x + 14 * u : x + w - 14 * u - btn;
        const bool  bHover = inside(bx, y, btn, btn);
        pGraphics->DrawRectangle(bx, y, btn, btn, bHover ? SColorARGB(255, 255, 165, 70) : COLOR_ORANGE);
        text(bx, y, bx + btn, y + btn, COLOR_WHITE, i == 0 ? "<" : ">", pHeadFont, TEXT_CENTER);
        m_PortlandHits.push_back({bx, y, btn, btn, i, 0});
    }
    text(x, y, x + w, y + btn, COLOR_WHITE, PORTLAND_TABS[m_iPortlandTab].szName, pHeadFont, TEXT_CENTER);
    y += 48 * u;

    // Rows
    if (rows.empty())
    {
        text(x, y, x + w, y + rowH, COLOR_GREY, "Nothing on the map", pRowFont, TEXT_CENTER);
    }
    for (int i = 0; i < iShownRows && i + m_iPortlandScroll < static_cast<int>(rows.size()); i++)
    {
        const unsigned long ulIcon = rows[i + m_iPortlandScroll];
        const bool          bHidden = m_PortlandHidden.count(ulIcon) > 0;
        const float         ry = y + i * rowH;
        const float         rx = x + 10 * u;
        const float         rw = w - 20 * u;
        const float         boxW = 44 * u;
        const bool          bRowHover = inside(rx, ry, rw - boxW, rowH);

        pGraphics->DrawRectangle(rx, ry + 2 * u, rw, rowH - 4 * u, bRowHover ? COLOR_ROW_HOVER : (i % 2 ? COLOR_ROW_B : COLOR_ROW_A));

        // Icon: the blip picture (0 = a square in white, as GTA draws it for coloured markers)
        const SColor iconColor = SColorARGB(bHidden ? 90 : 255, 255, 255, 255);
        CTextureItem* pTexture = ulIcon == 0 ? m_markerTextureList[MARKER_SQUARE_INDEX] : m_markerTextureList[ulIcon - 1 + MARKER_FIRST_SPRITE_INDEX];
        if (pTexture && pTexture->m_uiSizeX > 0)
        {
            const float fIconScale = 24 * u / pTexture->m_uiSizeX;
            pGraphics->DrawTexture(pTexture, rx + 22 * u, ry + rowH / 2, fIconScale, fIconScale, 0.0f, 0.5f, 0.5f, iconColor);
        }

        // Several places of this type: < n > to go through them (Danex 2026-12-02)
        const int   iCount = counts.count(ulIcon) ? counts[ulIcon] : 0;
        const float pagerW = (iCount > 1 && !bHidden) ? 86 * u : 0;
        if (pagerW > 0)
        {
            const float px = rx + rw - boxW - pagerW;
            const float ab = 24 * u;
            const float ay = ry + rowH / 2 - ab / 2;
            const int   iShown = (m_PortlandCycle.count(ulIcon) ? m_PortlandCycle[ulIcon] % iCount : 0) + 1;
            for (int k = 0; k < 2; k++)
            {
                const float ax = k == 0 ? px : px + pagerW - ab - 6 * u;
                pGraphics->DrawRectangle(ax, ay, ab, ab, inside(ax, ay, ab, ab) ? SColorARGB(255, 255, 165, 70) : COLOR_ORANGE);
                text(ax, ay, ax + ab, ay + ab, COLOR_WHITE, k == 0 ? "<" : ">", pRowFont, TEXT_CENTER);
                m_PortlandHits.push_back({ax, ay, ab, ab, k == 0 ? 4 : 5, ulIcon});
            }
            text(px + ab, ry, px + pagerW - ab - 6 * u, ry + rowH, COLOR_WHITE, SString("%d", iShown), pRowFont, TEXT_CENTER);
        }
        text(rx + 46 * u, ry, rx + rw - boxW - pagerW, ry + rowH, bHidden ? COLOR_DIM : COLOR_WHITE, PortlandIconName(ulIcon), pRowFont, TEXT_LEFT);

        // Show / hide: open eye = shown on the map, crossed eye = hidden (a box if the pictures are missing)
        const bool    bBoxHover = inside(rx + rw - boxW, ry, boxW, rowH);
        CTextureItem* pEye = bHidden ? m_pPortlandEyeOff : m_pPortlandEyeOn;
        if (pEye && pEye->m_uiSizeX > 0)
        {
            const float fEyeScale = 24 * u / pEye->m_uiSizeX;
            pGraphics->DrawTexture(pEye, rx + rw - boxW / 2, ry + rowH / 2, fEyeScale, fEyeScale, 0.0f, 0.5f, 0.5f,
                                   bBoxHover ? COLOR_ORANGE : SColorARGB(bHidden ? 200 : 255, 255, 255, 255));
        }
        else
        {
            const float bs = 20 * u;
            const float bx = rx + rw - boxW / 2 - bs / 2;
            const float by = ry + rowH / 2 - bs / 2;
            pGraphics->DrawRectangle(bx, by, bs, bs, bBoxHover ? COLOR_WHITE : COLOR_GREY);
            pGraphics->DrawRectangle(bx + 2 * u, by + 2 * u, bs - 4 * u, bs - 4 * u, bHidden ? SColorARGB(255, 30, 32, 36) : COLOR_ORANGE);
        }

        m_PortlandHits.push_back({rx, ry, rw - boxW, rowH, 2, ulIcon});
        m_PortlandHits.push_back({rx + rw - boxW, ry, boxW, rowH, 3, ulIcon});
    }
    if (m_iPortlandMaxScroll > 0)
    {
        // Small scroll bar on the left edge of the rows
        const float listH = iShownRows * rowH;
        const float barH = listH * iShownRows / rows.size();
        pGraphics->DrawRectangle(x + 3 * u, y + (listH - barH) * m_iPortlandScroll / m_iPortlandMaxScroll, 3 * u, barH, SColorARGB(180, 255, 255, 255));
    }

    // Bottom left: city name and how to close
    text(40 * u, m_uiHeight - 110 * u, 600 * u, m_uiHeight - 60 * u, COLOR_WHITE, "LIBERTY CITY", pTitleFont, TEXT_LEFT);
    // "Press F11 to close map" in an orange box (Danex 2026-12-02)
    const SString strClose("Press %s to close map", *GetBoundKeyName("radar").ToUpper());
    ID3DXFont*    pCloseFont = pGraphics->GetFont(FONT_ANTON, nullptr, 0.85f * u, "portland-map-close");
    const float   fCloseW = pGraphics->GetDXTextExtent(strClose, 1.0f, pCloseFont) + 28 * u;
    pGraphics->DrawRectangle(40 * u, m_uiHeight - 58 * u, fCloseW, 34 * u, COLOR_ORANGE);
    text(40 * u, m_uiHeight - 58 * u, 40 * u + fCloseW, m_uiHeight - 24 * u, COLOR_WHITE, strClose, pCloseFont, TEXT_CENTER);
}

// Numpad 2/4/6/8: one step per press (Danex 2026-12-02: the stock map kept sliding until the edge)
void CPlayerMap::PortlandStep(int iDirX, int iDirY)
{
    if (m_fZoom <= 1)
        return;  // the whole map is on screen, nothing to move
    const float fMiddleX = m_uiWidth / 2.0f;
    const float fMiddleY = m_uiHeight / 2.0f;
    const float fWorldX = (fMiddleX - m_iMapMinX) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_LEFT;
    const float fWorldY = (m_iMapMaxY - fMiddleY) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_BOTTOM;
    const float fStep = MAP_WORLD_SIZE / m_fZoom / 6;  // a sixth of what is on screen
    PortlandCentreOn(fWorldX + iDirX * fStep, fWorldY + iDirY * fStep);
    // Keep it inside the map so the next press the other way responds at once
    PortlandCentreOn((fMiddleX - m_iMapMinX) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_LEFT,
                     (m_iMapMaxY - fMiddleY) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_BOTTOM);
}

// Numpad + / -: zoom at the middle of the screen (the first zoom in goes to where you are)
void CPlayerMap::PortlandZoomKey(bool bIn)
{
    if (bIn && m_fZoom <= 1)
    {
        CVector vecLocal;
        if (CClientPlayer* pLocalPlayer = m_pManager->GetPlayerManager()->GetLocalPlayer())
            pLocalPlayer->GetPosition(vecLocal);
        m_fZoom = 2;
        PortlandCentreOn(vecLocal.fX, vecLocal.fY);
        PortlandCentreOn((m_uiWidth / 2.0f - m_iMapMinX) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_LEFT,
                         (m_iMapMaxY - m_uiHeight / 2.0f) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_BOTTOM);
        return;
    }
    PortlandZoomAt(m_uiWidth / 2.0f, m_uiHeight / 2.0f, bIn);
    if (m_fZoom > 1)
        PortlandCentreOn((m_uiWidth / 2.0f - m_iMapMinX) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_LEFT,
                         (m_iMapMaxY - m_uiHeight / 2.0f) * MAP_WORLD_SIZE / m_fMapSize + MAP_WORLD_BOTTOM);
}

// Blurred game behind the map: a small copy of the screen drawn big a few times with small offsets
void CPlayerMap::PortlandDrawBlur()
{
    CGraphicsInterface* pGraphics = g_pCore->GetGraphics();
    const uint          uiSizeX = std::max(1u, m_uiWidth / 6);
    const uint          uiSizeY = std::max(1u, m_uiHeight / 6);
    if (m_pPortlandBlur && (m_pPortlandBlur->m_uiSizeX != uiSizeX || m_pPortlandBlur->m_uiSizeY != uiSizeY))
        SAFE_RELEASE(m_pPortlandBlur);
    if (!m_pPortlandBlur)
        m_pPortlandBlur = pGraphics->GetRenderItemManager()->CreateScreenSource(uiSizeX, uiSizeY);

    if (m_pPortlandBlur)
    {
        pGraphics->GetRenderItemManager()->UpdateScreenSource(m_pPortlandBlur, true);
        const float fScaleX = static_cast<float>(m_uiWidth) / uiSizeX;
        const float fScaleY = static_cast<float>(m_uiHeight) / uiSizeY;
        const float fOff = 1.5f * fScaleX;
        const float offsets[][2] = {{0, 0}, {-fOff, -fOff}, {fOff, -fOff}, {-fOff, fOff}, {fOff, fOff}};
        for (int i = 0; i < 5; i++)
        {
            // Each pass mixes in evenly: 1, 1/2, 1/3 ... gives the average of all passes
            const unsigned char ucAlpha = static_cast<unsigned char>(255 / (i + 1));
            pGraphics->DrawTexture(m_pPortlandBlur, offsets[i][0], offsets[i][1], fScaleX, fScaleY, 0.0f, 0.0f, 0.0f, SColorARGB(ucAlpha, 255, 255, 255));
        }
    }
    pGraphics->DrawRectangle(0, 0, static_cast<float>(m_uiWidth), static_cast<float>(m_uiHeight), SColorARGB(110, 0, 0, 0));
}

bool CPlayerMap::ProcessMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!m_bPortlandCursor || !IsPlayerMapShowing())
        return false;

    float fMouseX = 0, fMouseY = 0;
    PortlandGetMouse(fMouseX, fMouseY);
    const bool bOverPanel = fMouseX >= m_fPortlandPanel[0] && fMouseX <= m_fPortlandPanel[0] + m_fPortlandPanel[2] && fMouseY >= m_fPortlandPanel[1] &&
                            fMouseY <= m_fPortlandPanel[1] + m_fPortlandPanel[3];

    switch (uMsg)
    {
        case WM_MOUSEWHEEL:
        {
            // Only scrolls the legend; zoom is numpad + / - (Danex 2026-12-02)
            const bool bUp = GET_WHEEL_DELTA_WPARAM(wParam) > 0;
            if (bOverPanel)
                m_iPortlandScroll = Clamp(0, m_iPortlandScroll + (bUp ? -1 : 1), m_iPortlandMaxScroll);
            return true;
        }
        case WM_LBUTTONDOWN:
        {
            for (const SPortlandHit& hit : m_PortlandHits)
            {
                if (fMouseX < hit.fX || fMouseX > hit.fX + hit.fW || fMouseY < hit.fY || fMouseY > hit.fY + hit.fH)
                    continue;
                switch (hit.iKind)
                {
                    case 0:
                        m_iPortlandTab = (m_iPortlandTab + PORTLAND_TAB_COUNT - 1) % PORTLAND_TAB_COUNT;
                        m_iPortlandScroll = 0;
                        break;
                    case 1:
                        m_iPortlandTab = (m_iPortlandTab + 1) % PORTLAND_TAB_COUNT;
                        m_iPortlandScroll = 0;
                        break;
                    case 2:
                        if (!m_PortlandHidden.count(hit.ulIcon))
                            PortlandJumpToIcon(hit.ulIcon, 0);
                        break;
                    case 4:
                    case 5:
                        PortlandJumpToIcon(hit.ulIcon, hit.iKind == 4 ? -1 : 1);
                        break;
                    case 3:
                        if (m_PortlandHidden.count(hit.ulIcon))
                            m_PortlandHidden.erase(hit.ulIcon);
                        else
                            m_PortlandHidden.insert(hit.ulIcon);
                        PortlandSaveFilters();
                        break;
                }
                return true;
            }
            return true;  // moving the map is numpad 2/4/6/8 only
        }
        case WM_LBUTTONUP:
            return true;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            return true;  // scripts' onClientClick would fire behind the map otherwise
    }
    return false;
}
#endif
