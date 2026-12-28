//
// Shared/sdk/majorrp_config.h
//
// MAJOR RP fork settings. Change values here, rebuild, done.
// Based on Multi Theft Auto: San Andreas (GPL-3.0).
//
#pragma once

// Name shown in menus, window labels and dialogs
#define MAJORRP_PRODUCT_NAME "Portland RP"  // was "MAJOR RP" (renamed 2026-11-30)

// The only server this client connects to.
// First version: localhost. Later: a domain name, e.g. "play.majorrp.example".
#define MAJORRP_SERVER_HOST "127.0.0.1"
#define MAJORRP_SERVER_PORT 22003

// 1 = refuse connections to any other host/port (console "connect", mtasa:// links, redirects)
#define MAJORRP_LOCK_TO_SERVER 1

// 1 = never contact MTA's update servers (they would offer official MTA builds)
#define MAJORRP_DISABLE_UPDATER 1

// 1 = the server never contacts MTA's update server (HQ comms: version/crash-dump check-in, the "Bad Gateway" line)
#define MAJORRP_SERVER_NO_HQCOMMS 1

// Registry key (HKLM) and C:\ProgramData folder, kept apart from stock MTA so both can be installed
#define MAJORRP_REGISTRY_PATH   "Software\\MAJOR RP All"
#define MAJORRP_COMMON_DATA_DIR "MAJOR RP All"

// 1 = an unzipped build sets itself up on first run (asks for admin once):
//     creates ProgramData folders and the registry key and lets normal users write to them
#define MAJORRP_PORTABLE_SETUP 1

// 1 = don't ask for admin on every start when MTA's closed anti-cheat service check fails.
//     That check never passes for this fork, so the prompts only repeated without fixing anything.
#define MAJORRP_NO_SERVICE_ADMIN_PROMPT 1

// 1 = hide the red "feature-branch build" bar that GitHub-built (CI) clients show at the top of the menu.
//     The small version label in the bottom-right corner stays.
#define MAJORRP_HIDE_TEST_BUILD_BANNER 1

// 1 = hide the small "Portland RP 1.7-unstable-..." version text in the bottom-right corner (Danex 2026-12-03)
#define MAJORRP_HIDE_VERSION_LABEL 1

// 1 = new /debugscript box: one panel at the bottom centre with the chat box look (chat-system), Roboto font,
//     WARN / INFO / ERROR tags, grey file name, "xN" badge for repeated lines (Danex 2026-12-03, preview A2)
#define MAJORRP_DEBUGVIEW_V2 1

// 1 = never draw MTA's grey loading spinner with the % at the bottom (our own download box shows progress)
#define MAJORRP_HIDE_PROGRESS_SPINNER 1

// 1 = the chat is the server's chat-system. MTA's own chat box stays hidden until a script calls showChat(true), so it
//     doesn't flash up while joining. If chat-system isn't running, the login does that and MTA's chat is the fallback.
#define MAJORRP_SCRIPT_CHAT 1

// Start-up logo: fade in and fade out take this long each (milliseconds). The game starts after the logo is gone.
#define MAJORRP_SPLASH_FADE_MS 1400

// 1 = the launcher never nags players without an anti-virus program (Danex 2026-12-28: only what is needed)
#define MAJORRP_NO_ANTIVIRUS_WARNING 1

// About window
#define MAJORRP_OWNER_NAME  "Danex"
#define MAJORRP_DISCORD_URL "discord.gg/zcUs9YxCEm"
#define MAJORRP_SOURCE_URL  "github.com/danielsrasainis/MAJOR-RP"

// 1 = hide MTA's "The Latest News" headlines on the main menu
#define MAJORRP_HIDE_MENU_NEWS 1

// English only: no language button on the menu, Settings shows only English, locale forced to en_US
#define MAJORRP_ENGLISH_ONLY 1

// One GUI skin only (Shared/data/MTA San Andreas/skins/PortlandRP, renamed from "MAJOR RP" 2026-12-01); the skin chooser is hidden
#define MAJORRP_SINGLE_SKIN 1
#define MAJORRP_GUI_SKIN    "PortlandRP"

// Don't show the Discord Rich Presence data-sharing question on the menu
#define MAJORRP_NO_DISCORD_PROMPT 0

// Discord Rich Presence: MAJOR RP's own Discord application (discord.com/developers) and its uploaded art asset.
#define MAJORRP_DISCORD_APP_ID     "1576582337146265670"
#define MAJORRP_DISCORD_ASSET      "majorrp-logo-512"
#define MAJORRP_DISCORD_ASSET_TEXT "Portland RP"
// Fixed presence text (no stock MTA texts or server names) and elapsed time since the game was started.
// Server scripts can still set their own text with setDiscordRichPresence*.
#define MAJORRP_DISCORD_FIXED_TEXT 1
#define MAJORRP_DISCORD_DETAILS    "Portland RP Server"
#define MAJORRP_DISCORD_STATE_GAME "In-game"
#define MAJORRP_DISCORD_STATE_MENU "In the main menu"

// Main menu v2: pill buttons with hover highlight, hover/click sounds, slow background pan, logo fade-in
#define MAJORRP_MENU_V2 1

// 1 = slow zoom/pan of the menu background (menu v2). Off: Danex prefers a still background.
#define MAJORRP_MENU_BG_PAN 0

// Portland RP: random menu background from MTA\cgui\images\UI\bg\bg1..9.jpg each launch.
// Off: Danex uses one menu picture, MTA\cgui\images\background.jpg (his folder layout, 2026-12-01).
#define MAJORRP_MENU_RANDOM_BG 0

// 1 = menu buttons are square tiles in one row, centred low on the screen (design "B", Danex 2026-12-01):
//     menu: PLAY, SETTINGS, QUIT. ESC menu in game: CONTINUE, DISCONNECT, SETTINGS, QUIT.
#define MAJORRP_MENU_TILES 1

// 1 = living menu (Danex 2026-12-28): the picture itself is the menu and the helicopter's searchlight points at
//     PLAY / SETTINGS / QUIT. Needs MAJORRP_MENU_TILES 1. Pictures: MTA\cgui\images\menu, sounds: MTA\sounds\menu.
#define MAJORRP_MENU_SCENE 1

// 1 = no separate logo in the menu: the menu picture already has the PORTLAND RP logo painted in
#define MAJORRP_MENU_HIDE_LOGO 1

// 1 = MAP tile. Not connected: shows only the Liberty City map picture, click or ESC closes it.
//     Connected: closes the ESC menu and opens the F11 map.
//     Off since 2026-12-01 (Danex): no MAP in the menu at all, the map is only on F11.
#define MAJORRP_MENU_MAP 0

// 1 = the F11 map shows only the map picture and the local player's arrow (no blips, radar areas or help
//     text). Replaces the server's maximap resource (Danex 2026-12-01: "map and player arrow, that's it").
#define MAJORRP_PLAYER_MAP_SIMPLE 1

// 1 = Discord + YouTube links in the top-right corner instead of bottom-left (server status stays bottom-right)
#define MAJORRP_MENU_LINKS_TOP_RIGHT 1

// 1 = in the ESC menu while connected, DISCONNECT replaces PLAY (menu: Disconnect, Settings, About, Quit)
#define MAJORRP_INGAME_HIDE_PLAY 1

// 1 = players can't disconnect: no DISCONNECT button in the ESC menu and no 'disconnect' command.
//     /reconnect restarts the game and joins the same server again (a second join in the same game process hangs)
#define MAJORRP_NO_DISCONNECT 1

// 1 = Settings > Video: hide the "Fullscreen mode" row while "Windowed" is ticked (it does nothing then)
#define MAJORRP_HIDE_FULLSCREEN_MODE_WHEN_WINDOWED 1

// 1 = PLAY turns into "CONNECTING..." with a spinner instead of the Connecting message box;
//     click it again to cancel. Connect errors show as orange text above PLAY.
#define MAJORRP_PLAY_CONNECTING_STATE 1

// 1 = hand cursor over the menu pills (skin buttons/checkboxes/tabs/combos get it from CGUI.lnf.xml)
#define MAJORRP_HAND_CURSOR 1

// 1 = main menu corners (no bar): Discord + YouTube links bottom-left, live server status bottom-right
#define MAJORRP_MENU_CORNER_INFO 1
#define MAJORRP_YOUTUBE_URL      "https://www.youtube.com/@Danexxx777"

// 1 = darken the menu background towards the screen edges
#define MAJORRP_MENU_VIGNETTE 1

// 1 = no ABOUT button in the menu (Danex, 2026-11-28)
#define MAJORRP_HIDE_ABOUT 1

// Portland RP: Liberty City is built into the game folder and is bigger than San Andreas. With MTA's
// usual 256 MB, buildings keep getting dropped and loaded again (late pop-in). The model memory never
// goes below this (MB), the same budget LibertyLoader used (Danex tested it, 2026-12-01).
// On PCs with little RAM it is capped at a quarter of the installed RAM.
#define MAJORRP_MIN_STREAMING_MEMORY_MB 1024

// 1 = no water inside the Liberty City tunnels and underground stations that lie below the sea surface
// (players swam and the underwater effect showed inside them). Sea, boats and swimming are unchanged.
// Zones: Client/multiplayer_sa/CMultiplayerSA_PortlandTunnelWater.cpp (generated from lc.ipl, 2026-12-06).
#define MAJORRP_TUNNEL_NO_WATER 1
