/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpEndScreen.h
 *  PURPOSE:     What the disconnect screens of the main menu say (banned, kicked, server offline, ...)
 *
 *****************************************************************************/

#pragma once

#include <string>
#include <utility>
#include <vector>

struct SMajorRpEndScreen
{
    // Same order as END_SCREENS in CMajorRpMenuScene.cpp
    enum EType
    {
        BANNED,
        KICKED,
        OFFLINE,
        LOST,
        UPDATE,
        DISCONNECTED,
        NONE,
    };

    EType                                            type = NONE;
    std::string                                      strLead;  // sentence at the top
    std::vector<std::pair<std::string, std::string>> rows;     // "Reason" -> "Cheating"
};

// The client reports every disconnect as a message box: a title with an error code ("Disconnected [CD47]") and a text.
// This turns the ones that mean "you are not on the server any more" into a screen. type is NONE for everything else,
// which stays a message box.
SMajorRpEndScreen MajorRpParseDisconnect(const std::string& strTitle, const std::string& strMessage);
