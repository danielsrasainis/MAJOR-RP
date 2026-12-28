/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpEndScreen.cpp
 *  PURPOSE:     What the disconnect screens of the main menu say (banned, kicked, server offline, ...)
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CMajorRpEndScreen.h"
#include <cctype>
#include <cstring>

namespace
{
    struct SCode
    {
        const char*              szCode;
        SMajorRpEndScreen::EType type;
    };

    // Error codes from CPacketHandler::Packet_ServerDisconnected (CD30..), CClientGame::DoPulses (CD05..CD19),
    // CResourceFileDownloadManager (CD20) and CConnectManager (CC..)
    const SCode CODES[] = {
        {"CD13", SMajorRpEndScreen::BANNED},       {"CD32", SMajorRpEndScreen::BANNED},       {"CD33", SMajorRpEndScreen::BANNED},
        {"CD34", SMajorRpEndScreen::BANNED},       {"CD47", SMajorRpEndScreen::BANNED},       {"CC27", SMajorRpEndScreen::BANNED},
        {"CD05", SMajorRpEndScreen::KICKED},       {"CD46", SMajorRpEndScreen::KICKED},       {"CD49", SMajorRpEndScreen::OFFLINE},
        {"CD08", SMajorRpEndScreen::LOST},         {"CD09", SMajorRpEndScreen::LOST},         {"CD11", SMajorRpEndScreen::LOST},
        {"CD12", SMajorRpEndScreen::LOST},         {"CD15", SMajorRpEndScreen::LOST},         {"CD16", SMajorRpEndScreen::LOST},
        {"CD45", SMajorRpEndScreen::LOST},         {"CC23", SMajorRpEndScreen::LOST},         {"CC25", SMajorRpEndScreen::LOST},
        {"CC26", SMajorRpEndScreen::LOST},         {"CC28", SMajorRpEndScreen::LOST},         {"CC29", SMajorRpEndScreen::LOST},
        {"CD35", SMajorRpEndScreen::UPDATE},       {"CD37", SMajorRpEndScreen::UPDATE},       {"CD38", SMajorRpEndScreen::UPDATE},
        {"CD39", SMajorRpEndScreen::UPDATE},       {"CD40", SMajorRpEndScreen::UPDATE},       {"CD10", SMajorRpEndScreen::DISCONNECTED},
        {"CD14", SMajorRpEndScreen::DISCONNECTED}, {"CD17", SMajorRpEndScreen::DISCONNECTED}, {"CD18", SMajorRpEndScreen::DISCONNECTED},
        {"CD19", SMajorRpEndScreen::DISCONNECTED}, {"CD20", SMajorRpEndScreen::DISCONNECTED}, {"CD30", SMajorRpEndScreen::DISCONNECTED},
        {"CD31", SMajorRpEndScreen::DISCONNECTED}, {"CD36", SMajorRpEndScreen::DISCONNECTED}, {"CD41", SMajorRpEndScreen::DISCONNECTED},
        {"CD42", SMajorRpEndScreen::DISCONNECTED}, {"CD43", SMajorRpEndScreen::DISCONNECTED}, {"CD44", SMajorRpEndScreen::DISCONNECTED},
        {"CD48", SMajorRpEndScreen::DISCONNECTED}, {"CD50", SMajorRpEndScreen::DISCONNECTED}, {"CC30", SMajorRpEndScreen::DISCONNECTED},
        {"CC34", SMajorRpEndScreen::DISCONNECTED},
    };

    std::string Trim(const std::string& str)
    {
        const size_t iStart = str.find_first_not_of(" \t\r\n");
        if (iStart == std::string::npos)
            return "";
        return str.substr(iStart, str.find_last_not_of(" \t\r\n") - iStart + 1);
    }

    // Removes szPrefix from the start of str. Returns false if it isn't there.
    bool EatPrefix(std::string& str, const char* szPrefix)
    {
        const size_t iLength = strlen(szPrefix);
        if (str.compare(0, iLength, szPrefix) != 0)
            return false;
        str = Trim(str.substr(iLength));
        return true;
    }

    std::string Sentence(std::string str)
    {
        if (str.empty())
            return str;
        str[0] = static_cast<char>(toupper(static_cast<unsigned char>(str[0])));
        if (!strchr(".!?:", str.back()))
            str += '.';
        return str;
    }
}  // namespace

SMajorRpEndScreen MajorRpParseDisconnect(const std::string& strTitle, const std::string& strMessage)
{
    SMajorRpEndScreen screen;

    std::string strCode;
    for (const SCode& code : CODES)
        if (strTitle.find(std::string("[") + code.szCode + "]") != std::string::npos)
        {
            screen.type = code.type;
            strCode = code.szCode;
        }
    if (screen.type == SMajorRpEndScreen::NONE)
        return screen;

    // First line: what happened. Following lines: "Reason: ...", "Time Remaining: ...", "Code: ..."
    std::string strFirst, strReason, strBy, strTime, strInfo, strNetCode;
    size_t      iPos = 0;
    while (iPos <= strMessage.size())
    {
        const size_t iEnd = std::min(strMessage.find('\n', iPos), strMessage.size());
        std::string  strLine = Trim(strMessage.substr(iPos, iEnd - iPos));
        iPos = iEnd + 1;

        std::string* pLast = &strFirst;
        if (strLine.empty())
            continue;
        if (EatPrefix(strLine, "Reason:"))
            pLast = &strReason;
        else if (EatPrefix(strLine, "Time Remaining:"))
            pLast = &strTime;
        else if (EatPrefix(strLine, "Information:"))
            pLast = &strInfo;
        else if (EatPrefix(strLine, "Code:"))
            pLast = &strNetCode;
        *pLast += (pLast->empty() ? "" : " ") + strLine;
    }
    EatPrefix(strFirst, "Disconnected:");

    // "You were kicked by Danex (reason)": the reason is only there if the admin gave one
    for (const char* szPrefix : {"You were kicked by", "You were banned by"})
        if (EatPrefix(strFirst, szPrefix))
        {
            const size_t iBracket = strFirst.find(" (");
            if (iBracket != std::string::npos && strFirst.back() == ')')
            {
                strReason = strFirst.substr(iBracket + 2, strFirst.size() - iBracket - 3);
                strFirst.resize(iBracket);
            }
            strBy = strFirst;
        }
    if (EatPrefix(strFirst, "You were kicked from the game ("))
        strReason = Trim(strFirst.substr(0, strFirst.rfind(')')));

    const auto addRow = [&screen](const char* szName, const std::string& strValue)
    {
        if (!strValue.empty())
            screen.rows.emplace_back(szName, strValue);
    };

    switch (screen.type)
    {
        case SMajorRpEndScreen::BANNED:
            screen.strLead = "You can't play on Portland RP right now.";
            addRow("Reason", strReason);
            addRow("Banned by", strBy);
            addRow("Time left", strTime);
            break;
        case SMajorRpEndScreen::KICKED:
            screen.strLead = "You were removed from the game. You can come back right away.";
            addRow("Reason", strReason);
            addRow("Kicked by", strBy);
            break;
        case SMajorRpEndScreen::OFFLINE:
            screen.strLead = "The server was shut down or is restarting. The game joins again by itself when the server is back.";
            break;
        case SMajorRpEndScreen::LOST:
            screen.strLead = "The connection with the server was interrupted. Check your internet, or wait a moment if the server is restarting.";
            break;
        case SMajorRpEndScreen::UPDATE:
            screen.strLead = "Your client and the server have different versions. Install the newest client to play.";
            addRow("Details", strInfo);
            break;
        default:
            screen.strLead = strFirst.empty() || strFirst == "Disconnect from server" ? "You are not on the server any more." : Sentence(strFirst);
            addRow("Reason", strReason);
            addRow("Details", strInfo);
            break;
    }
    // For the owner, when a player sends a screenshot of a problem
    if (screen.type != SMajorRpEndScreen::BANNED && screen.type != SMajorRpEndScreen::KICKED && screen.type != SMajorRpEndScreen::OFFLINE)
        addRow("Code", strCode + (strNetCode.empty() ? "" : " / " + strNetCode));
    return screen;
}
