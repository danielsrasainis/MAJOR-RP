/*****************************************************************************
 *
 *  PROJECT:     Portland RP (based on Multi Theft Auto: San Andreas)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMajorRpSound.h
 *  PURPOSE:     Sounds of the menu and the windows
 *
 *****************************************************************************/

#pragma once

// Chosen by Danex 2026-12-28. Files: MTA\sounds\menu
enum class EMajorRpSound
{
    HOVER,  // the mouse comes onto a button
    CLICK,  // anything is clicked
    POPUP,  // a question, an error or a message comes up
};

// Uses the client's own volume sliders. A new sound stops the one before.
void MajorRpPlaySound(EMajorRpSound sound);
// Before the client closes
void MajorRpStopSound();
