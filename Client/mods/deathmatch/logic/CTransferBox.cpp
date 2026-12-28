/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/CTransferBox.cpp
 *  PURPOSE:     Transfer box GUI
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#include <StdInc.h>
#include "majorrp_config.h"
#include <algorithm>
#include <cmath>

#define TRANSFERBOX_HEIGHT         58
#define TRANSFERBOX_ICONSIZE       20
#define TRANSFERBOX_PROGRESSHEIGHT 28
#define TRANSFERBOX_YSTART         20
#define TRANSFERBOX_SPACER         11

CTransferBox::CTransferBox(TransferBoxType transferType) : m_GUI(g_pCore->GetGUI())
{
    switch (transferType)
    {
        case TransferBoxType::MAP_DOWNLOAD:
            m_titleProgressPrefix = _("Map download progress:");
            break;
        default:
            m_titleProgressPrefix = _("Download Progress:");
    }

    m_visible.set(TB_VISIBILITY_CLIENT_SCRIPT);
    m_visible.set(TB_VISIBILITY_SERVER_SCRIPT);

    g_pCore->GetCVars()->Get("always_show_transferbox", m_alwaysVisible);

#if MAJORRP_SINGLE_SKIN
    m_majorRP = true;
    CreateMajorRPWindow();
#else
    CreateTransferWindow();
#endif
}

// Portland RP: download screen (design approved by Danex 2026-12-28, PortlandRP_logi_demo.html): the big DOWNLOADING
// title, a slanted bar and "88 of 139 MB" under it. The sizes are for a 1920x1080 screen.
void CTransferBox::CreateMajorRPWindow()
{
    const CVector2D screenSize = m_GUI->GetResolution();
    const float     fScale = std::min(screenSize.fX / 1100, screenSize.fY / 1080);
    const float     W = 1000 * fScale;
    const float     fTitleHeight = 162 * fScale;
    const float     fBarY = 214 * fScale;
    const float     fTextY = 252 * fScale;
    const float     fTextHeight = std::max(22.0f, 38 * fScale);
    const float     H = fTextY + fTextHeight + 2;

    auto image = [&](std::unique_ptr<CGUIStaticImage>& img, CGUIElement* parent, const char* file, float x, float y, float w, float h)
    {
        img.reset(m_GUI->CreateStaticImage(parent));
        img->SetFrameEnabled(false);
        img->LoadFromFile(file);
        img->SetPosition(CVector2D(std::floor(x), std::floor(y)));
        img->SetSize(CVector2D(std::floor(w), std::floor(h)));
        img->SetProperty("MousePassThroughEnabled", "True");
    };
    // Every text is there twice: a dark one behind it keeps it readable over a bright picture
    auto label = [&](std::array<std::unique_ptr<CGUILabel>, 2>& labels, const char* text, CGUIHorizontalAlign align)
    {
        for (int i = 0; i < 2; i++)
        {
            labels[i].reset(m_GUI->CreateLabel(m_card.get(), text));
            if (!labels[i]->SetFont("majorrp-download"))
                labels[i]->SetFont("majorrp-stat");
            labels[i]->SetPosition(CVector2D(static_cast<float>(2 - i), std::floor(fTextY) + 2 - i));
            labels[i]->SetSize(CVector2D(std::floor(W) - 2, std::floor(fTextHeight)));
            if (i)
                labels[i]->SetTextColor(239, 230, 218);
            else
                labels[i]->SetTextColor(0, 0, 0);
            labels[i]->SetVerticalAlign(CGUI_ALIGN_VERTICALCENTER);
            labels[i]->SetHorizontalAlign(align);
        }
    };

    try
    {
        m_GUI->CreateFnt("majorrp-download", "cgui/fonts/PRP-Roboto-Medium.ttf", std::max(10, static_cast<int>(19 * fScale)));
    }
    catch (...)
    {
        // It is there already from the last connection, or the file is missing (then the labels take the other font)
    }

    // Invisible container (fully transparent image)
    m_card.reset(m_GUI->CreateStaticImage());
    m_card->SetFrameEnabled(false);
    m_card->LoadFromFile("cgui\\images\\UI\\tb3_none.png");
    m_card->SetPosition(CVector2D(std::floor((screenSize.fX - W) / 2), std::floor(616 * screenSize.fY / 1080)));
    m_card->SetSize(CVector2D(std::floor(W), std::floor(H)));
    m_card->SetAlwaysOnTop(true);
    m_card->SetProperty("MousePassThroughEnabled", "True");
    m_card->SetVisible(false);

    image(m_header, m_card.get(), "cgui\\images\\UI\\dl_title.png", 0, 0, W, fTitleHeight);

    // The bar has a slanted end, so there is a picture for every percent: bar/p000.png ... p100.png
    image(m_bar, m_card.get(), "cgui\\images\\UI\\bar\\p000.png", 0, fBarY, W, std::max(12.0f, 26 * fScale));
    m_barFrame = 0;
    label(m_whatLabel, m_titleProgressPrefix == _("Map download progress:") ? "Map" : "Server files", CGUI_ALIGN_LEFT);
    label(m_sizeLabel, "", CGUI_ALIGN_RIGHT);
}

void CTransferBox::SetCurrentName(const char* szName)
{
    // MAJOR RP: resource names are not shown
    (void)szName;
}

void CTransferBox::CreateTransferWindow()
{
    // Find our largest piece of text, so we can size accordingly
    std::string largeTextSample = m_titleProgressPrefix + " " + SString(_("%s of %s"), "999.99 kB", "999.99 kB");
    float       fTransferBoxWidth = m_GUI->GetTextExtent(largeTextSample.c_str(), "default-bold-small");
    fTransferBoxWidth = std::max<float>(fTransferBoxWidth, m_GUI->GetTextExtent(_("Disconnect to cancel download"), "default-normal"));

    // Add some padding to our text for the size of the window
    fTransferBoxWidth += 80;

    CVector2D screenSize = m_GUI->GetResolution();

    m_window.reset(m_GUI->CreateWnd());
    m_window->SetText("");
    m_window->SetAlpha(0.7f);
    m_window->SetVisible(false);
    m_window->SetAlwaysOnTop(true);
    m_window->SetCloseButtonEnabled(false);
    m_window->SetSizingEnabled(false);
    m_window->SetPosition(CVector2D(screenSize.fX * 0.5f - fTransferBoxWidth * 0.5f, screenSize.fY * 0.85f - TRANSFERBOX_HEIGHT * 0.5f));
    m_window->SetSize(CVector2D(fTransferBoxWidth, TRANSFERBOX_HEIGHT));  // relative 0.35, 0.225

    m_progressBar.reset(m_GUI->CreateProgressBar(m_window.get()));
    m_progressBar->SetPosition(CVector2D(0, TRANSFERBOX_YSTART));
    m_progressBar->SetSize(CVector2D(fTransferBoxWidth, TRANSFERBOX_HEIGHT - TRANSFERBOX_YSTART - TRANSFERBOX_SPACER));

    m_infoLabel.reset(m_GUI->CreateLabel(m_progressBar.get(), _("Disconnect to cancel download")));
    float fTempX = (m_progressBar->GetSize().fX - m_GUI->GetTextExtent(m_infoLabel->GetText().c_str()) - TRANSFERBOX_ICONSIZE - 4) * 0.5f;
    m_infoLabel->SetPosition(CVector2D(fTempX + TRANSFERBOX_ICONSIZE + 4, 0));
    m_infoLabel->SetSize(CVector2D(fTransferBoxWidth, TRANSFERBOX_PROGRESSHEIGHT));
    m_infoLabel->SetTextColor(0, 0, 0);
    m_infoLabel->SetVerticalAlign(CGUI_ALIGN_VERTICALCENTER);

    for (size_t i = 0; i < m_iconImages.size(); ++i)
    {
        SString filePath("cgui\\images\\transferset\\%u.png", i + 1);
        m_iconImages[i].reset(m_GUI->CreateStaticImage(m_progressBar.get()));
        m_iconImages[i]->SetFrameEnabled(false);
        m_iconImages[i]->SetPosition(CVector2D(fTempX, ((TRANSFERBOX_PROGRESSHEIGHT) / 2) - (TRANSFERBOX_ICONSIZE / 2)));
        m_iconImages[i]->SetSize(CVector2D(TRANSFERBOX_ICONSIZE, TRANSFERBOX_ICONSIZE));
        m_iconImages[i]->LoadFromFile(filePath);
        m_iconImages[i]->SetVisible(false);
    }

    m_iconIndex = 0;
    m_iconImages[m_iconIndex]->SetVisible(true);
}

void CTransferBox::Show()
{
    m_visible.set(TB_VISIBILITY_MTA);
    UpdateWindowVisibility();
}

void CTransferBox::Hide()
{
    m_visible.reset(TB_VISIBILITY_MTA);
    UpdateWindowVisibility();

    m_downloadTotalSize = 0;
}

void CTransferBox::SetDownloadProgress(uint64_t downloadedSizeTotal)
{
    if (m_majorRP)
    {
        const double fraction = m_downloadTotalSize ? std::min(1.0, static_cast<double>(downloadedSizeTotal) / m_downloadTotalSize) : 0.0;
        const int    iFrame = std::min(100, static_cast<int>(fraction * 100));
        if (iFrame != m_barFrame)
        {
            m_barFrame = iFrame;
            m_bar->LoadFromFile(SString("cgui\\images\\UI\\bar\\p%03d.png", iFrame));
        }

        // "88 of 139 MB" (KB for small downloads)
        const bool     bMega = m_downloadTotalSize >= 1024 * 1024;
        const uint64_t uiUnit = bMega ? 1024 * 1024 : 1024;
        const SString  strSize("%d of %d %s", static_cast<int>(std::min(downloadedSizeTotal, m_downloadTotalSize) / uiUnit),
                               static_cast<int>((m_downloadTotalSize + uiUnit - 1) / uiUnit), bMega ? "MB" : "KB");
        for (const auto& pLabel : m_sizeLabel)
            if (pLabel->GetText() != strSize)
                pLabel->SetText(strSize);
        return;
    }

    SString current = GetDataUnit(downloadedSizeTotal);
    SString total = GetDataUnit(m_downloadTotalSize);
    SString progress = m_titleProgressPrefix + " " + SString(_("%s of %s"), current.c_str(), total.c_str());
    m_window->SetText(progress.c_str());
    m_progressBar->SetProgress(static_cast<float>(static_cast<double>(downloadedSizeTotal) / m_downloadTotalSize));
}

void CTransferBox::DoPulse()
{
    if (m_majorRP)
        return;  // stock MTA camera and radar behind the download box (Danex, 2026-11-28)

    if (m_iconTimer.Get() >= 50)
    {
        m_iconTimer.Reset();
        m_iconImages[m_iconIndex]->SetVisible(false);
        m_iconIndex = (m_iconIndex + 1) % m_iconImages.size();
        m_iconImages[m_iconIndex]->SetVisible(true);
    }
}

bool CTransferBox::SetClientVisibility(bool visible)
{
    if (m_visible[TB_VISIBILITY_CLIENT_SCRIPT] == visible)
        return false;

    m_visible.set(TB_VISIBILITY_CLIENT_SCRIPT, visible);
    UpdateWindowVisibility();
    return true;
}

bool CTransferBox::SetServerVisibility(bool visible)
{
    if (m_visible[TB_VISIBILITY_SERVER_SCRIPT] == visible)
        return false;

    m_visible.set(TB_VISIBILITY_SERVER_SCRIPT, visible);
    UpdateWindowVisibility();
    return true;
}

bool CTransferBox::SetAlwaysVisible(bool visible)
{
    if (m_alwaysVisible == visible)
        return false;

    m_alwaysVisible = visible;
    UpdateWindowVisibility();
    return true;
}

void CTransferBox::UpdateWindowVisibility() const
{
    bool visible = m_visible.all() || (m_visible[TB_VISIBILITY_MTA] && m_alwaysVisible);
    if (m_majorRP)
    {
        m_card->SetVisible(visible);
        if (visible)
            m_card->BringToFront();
        return;
    }
    m_window->SetVisible(visible);
}
