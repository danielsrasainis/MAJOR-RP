/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *               (Shared logic for modifications)
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/shared_logic/lua/CLuaFunctionDefs.Commands.cpp
 *  PURPOSE:     Lua function definitions class
 *
 *****************************************************************************/

#include "StdInc.h"

int CLuaFunctionDefs::AddCommandHandler(lua_State* luaVM)
{
    //  bool addCommandHandler ( string commandName, function handlerFunction, [bool caseSensitive = true] )
    SString         strKey;
    CLuaFunctionRef iLuaFunction;
    bool            bCaseSensitive;

    CScriptArgReader argStream(luaVM);
    argStream.ReadString(strKey);
    argStream.ReadFunction(iLuaFunction);
    argStream.ReadBool(bCaseSensitive, true);
    argStream.ReadFunctionComplete();

    if (!argStream.HasErrors())
    {
        // Grab our VM
        CLuaMain* pLuaMain = m_pLuaManager->GetVirtualMachine(luaVM);
        if (pLuaMain)
        {
            // Add them to our list over command handlers
            if (m_pRegisteredCommands->AddCommand(pLuaMain, strKey, iLuaFunction, bCaseSensitive))
            {
                lua_pushboolean(luaVM, true);
                return 1;
            }
        }
    }
    else
        m_pScriptDebugging->LogCustom(luaVM, argStream.GetFullErrorMessage());

    lua_pushboolean(luaVM, false);
    return 1;
}

int CLuaFunctionDefs::RemoveCommandHandler(lua_State* luaVM)
{
    //  bool removeCommandHandler ( string commandName )
    SString strKey;

    CScriptArgReader argStream(luaVM);
    argStream.ReadString(strKey);

    if (!argStream.HasErrors())
    {
        // Grab our VM
        CLuaMain* pLuaMain = m_pLuaManager->GetVirtualMachine(luaVM);
        if (pLuaMain)
        {
            // Remove it from our list
            if (m_pRegisteredCommands->RemoveCommand(pLuaMain, strKey))
            {
                lua_pushboolean(luaVM, true);
                return 1;
            }
        }
    }
    else
        m_pScriptDebugging->LogCustom(luaVM, argStream.GetFullErrorMessage());

    lua_pushboolean(luaVM, false);
    return 1;
}

int CLuaFunctionDefs::ExecuteCommandHandler(lua_State* luaVM)
{
    //  bool executeCommandHandler ( string commandName, [ string args ] )
    SString strKey;
    SString strArgs;

    CScriptArgReader argStream(luaVM);
    argStream.ReadString(strKey);
    argStream.ReadString(strArgs, "");

    if (!argStream.HasErrors())
    {
        // Grab our VM
        CLuaMain* pLuaMain = m_pLuaManager->GetVirtualMachine(luaVM);
        if (pLuaMain)
        {
            // Call it
            if (m_pRegisteredCommands->ProcessCommand(strKey, strArgs))
            {
                lua_pushboolean(luaVM, true);
                return 1;
            }
        }
    }
    else
        m_pScriptDebugging->LogCustom(luaVM, argStream.GetFullErrorMessage());

    lua_pushboolean(luaVM, false);
    return 1;
}

// MAJOR RP: bool executeConsoleCommand ( string command, [ string args ] )
// Runs one of MTA's own console commands (as if typed in F8), so the server's own chatbox
// (chat-system) can handle "/debugscript 3" and the like. Only the commands listed here.
// "reconnect" (Danex, 2026-12-01) unloads the calling script, so it runs at the start of the next frame.
// Nothing that connects elsewhere, disconnects or quits.
int CLuaFunctionDefs::ExecuteConsoleCommand(lua_State* luaVM)
{
    SString strCommand;
    SString strArgs;

    CScriptArgReader argStream(luaVM);
    argStream.ReadString(strCommand);
    argStream.ReadString(strArgs, "");

    if (argStream.HasErrors())
    {
        m_pScriptDebugging->LogCustom(luaVM, argStream.GetFullErrorMessage());
        lua_pushboolean(luaVM, false);
        return 1;
    }

    static const char* const szAllowed[] = {"debugscript", "cleardebug",      "showframegraph", "showmemstat", "ver", "sver",
                                            "screenshot",  "fpslimit",        "bind",           "unbind",      "copygtacontrols"};
    bool bAllowed = false;
    for (const char* szName : szAllowed)
        if (strCommand.CompareI(szName))
            bAllowed = true;

    if (strCommand.CompareI("reconnect") && strArgs.length() <= 200)
    {
        g_pCore->GetCommands()->ExecuteNextFrame("reconnect", "");
        lua_pushboolean(luaVM, true);
        return 1;
    }

    if (!bAllowed || strArgs.length() > 200)
    {
        lua_pushboolean(luaVM, false);
        return 1;
    }

    // Same path as the F8 console: core commands / cvars first, otherwise it goes to the server
    lua_pushboolean(luaVM, g_pCore->GetCommands()->Execute(*strCommand, *strArgs, true, false));
    return 1;
}

int CLuaFunctionDefs::GetCommandHandlers(lua_State* luaVM)
{
    // table getCommandHandlers ( [ resource sourceResource ] );
    CResource* pResource = nullptr;

    CScriptArgReader argStream(luaVM);

    if (!argStream.NextIsNil() && !argStream.NextIsNone())
        argStream.ReadUserData(pResource);

    if (argStream.HasErrors())
    {
        m_pScriptDebugging->LogCustom(luaVM, argStream.GetFullErrorMessage());
        lua_pushnil(luaVM);
        return 1;
    }

    if (pResource)
    {
        CLuaMain* pLuaMain = pResource->GetVM();

        if (pLuaMain)
            m_pRegisteredCommands->GetCommands(luaVM, pLuaMain);
        else
            lua_newtable(luaVM);
    }
    else
    {
        m_pRegisteredCommands->GetCommands(luaVM);
    }

    return 1;
}
