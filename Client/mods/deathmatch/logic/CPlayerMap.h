/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CPlayerMap.h
 *  PURPOSE:     Header for player map class
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#pragma once

#include "CClientCommon.h"
#include <CClientManager.h>
#include <CClientTextDisplay.h>
#include <gui/CGUI.h>

class CPlayerMap
{
public:
    CPlayerMap(class CClientManager* pManager);
    virtual ~CPlayerMap();

    void DoPulse();
    void DoRender();

    bool IsPlayerMapShowing();

    bool GetPlayerMapEnabled() const { return m_bIsPlayerMapEnabled; };
    void SetPlayerMapEnabled(bool bIsRadarEnabled);

    bool GetForcedState() const { return m_bForcedState; }
    void SetForcedState(bool bState);

    bool GetBoundingBox(CVector& vecMin, CVector& vecMax);

    void ToggleHelpText();
    void MarkViewportRefreshPending();
    void ClearMovementFlags();

protected:
    void InternalSetPlayerMapEnabled(bool bEnabled);

    void          CreateMarkerTextures();
    CTextureItem* GetMarkerTexture(CClientRadarMarker* pMarker, float fLocalZ, float* pfScale, SColor* pColor);
    void          CreatePlayerBlipTexture();
    void          CreateOrUpdateMapTexture();
    void          UpdateOrRevertMapTexture(std::size_t imageIndex);
    void          CreateAllTextures();

public:
    bool IsAttachedToLocalPlayer() const { return m_bIsAttachedToLocal; };
    void SetAttachedToLocalPlayer(bool bIsAttachedToLocal);

    bool IsMovingNorth() const { return m_bIsMovingNorth; };
    void SetMovingNorth(bool bIsMovingNorth) { m_bIsMovingNorth = bIsMovingNorth; };

    bool IsMovingSouth() const { return m_bIsMovingSouth; };
    void SetMovingSouth(bool bIsMovingSouth) { m_bIsMovingSouth = bIsMovingSouth; };

    bool IsMovingEast() const { return m_bIsMovingEast; };
    void SetMovingEast(bool bIsMovingEast) { m_bIsMovingEast = bIsMovingEast; };

    bool IsMovingWest() const { return m_bIsMovingWest; };
    void SetMovingWest(bool bIsMovingWest) { m_bIsMovingWest = bIsMovingWest; };

    void ZoomIn();
    void ZoomOut();

    SString GetBoundKeyName(const SString& strCommand);

    // Portland RP: the F11 map takes the mouse (legend clicks, wheel zoom, drag). Returns true if used.
    bool ProcessMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
    void PortlandStep(int iDirX, int iDirY);  // numpad 2/4/6/8: one step
    void PortlandZoomKey(bool bIn);           // numpad + / -

private:
    // Portland RP: legend on the right of the F11 map (Danex 2026-12-01, same idea as the old maximap legend)
    struct SPortlandHit
    {
        float         fX, fY, fW, fH;
        int           iKind;  // 0 = tab left, 1 = tab right, 2 = row (jump), 3 = eye (show/hide), 4/5 = < > of a row
        unsigned long ulIcon;
    };
    void PortlandUpdateCursor(bool bMapShowing);
    bool PortlandGetMouse(float& fX, float& fY);
    bool PortlandBlipListed(class CClientRadarMarker* pMarker);
    void PortlandDrawLegend(float fMouseX, float fMouseY, bool bHasMouse);
    void PortlandDrawBlur();
    void PortlandJumpToIcon(unsigned long ulIcon, int iDelta);
    void PortlandCentreOn(float fWorldX, float fWorldY);
    void PortlandZoomAt(float fScreenX, float fScreenY, bool bIn);
    void PortlandLoadFilters();
    void PortlandSaveFilters();

    bool                              m_bPortlandCursor = false;
    bool                              m_bPortlandCursorWasForced = false;
    std::set<unsigned long>           m_PortlandHidden;
    std::map<unsigned long, int>      m_PortlandCycle;
    int                               m_iPortlandTab = 0;
    int                               m_iPortlandScroll = 0;
    int                               m_iPortlandMaxScroll = 0;
    std::vector<SPortlandHit>         m_PortlandHits;
    float                             m_fPortlandPanel[4] = {};  // legend box x, y, w, h
    bool                              m_bPortlandEyesTried = false;
    class CTextureItem*               m_pPortlandEyeOn = nullptr;
    class CTextureItem*               m_pPortlandEyeOff = nullptr;
    class CScreenSourceItem*          m_pPortlandBlur = nullptr;

    bool CalculateEntityOnScreenPosition(class CClientEntity* pEntity, CVector2D& vecLocalPos);
    bool CalculateEntityOnScreenPosition(CVector vecPosition, CVector2D& vecLocalPos);
    void SetupMapVariables();

    void MoveNorth();
    void MoveSouth();
    void MoveEast();
    void MoveWest();

private:
    class CClientManager*            m_pManager;
    class CClientRadarMarkerManager* m_pRadarMarkerManager;
    class CClientRadarAreaManager*   m_pRadarAreaManager;

    bool m_failedToLoadTextures;

    std::size_t m_playerMapImageIndex;

    CTextureItem*              m_mapImageTexture;
    CTextureItem*              m_playerMarkerTexture;
    std::vector<CTextureItem*> m_markerTextureList;

    unsigned int m_uiHeight;
    unsigned int m_uiWidth;

    float m_fMapSize;
    int   m_iMapMinX;
    int   m_iMapMaxX;
    int   m_iMapMinY;
    int   m_iMapMaxY;

    int m_iHorizontalMovement;
    int m_iVerticalMovement;

    float m_fZoom;

    bool m_bIsPlayerMapEnabled;
    bool m_bForcedState;
    bool m_bIsAttachedToLocal;

    bool m_bIsMovingNorth;
    bool m_bIsMovingSouth;
    bool m_bIsMovingEast;
    bool m_bIsMovingWest;

    unsigned long m_ulUpdateTime;

    std::vector<std::shared_ptr<CClientTextDisplay>> m_HelpTextList;
    bool                                             m_bHideHelpText;

    bool m_bHudVisible;
    bool m_bChatVisible;
    bool m_bChatInputBlocked;
    bool m_bRadarVisible;
    bool m_bDebugVisible;
    bool m_bTextVisible;
    bool m_bPendingViewportRefresh = false;
};
