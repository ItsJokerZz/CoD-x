do
  local function LobbyAction(name)
    Compat.Define(name, function(self, element, controller, param, menu)
      local cod = Compat.Cod()
      local base = cod ~= nil and rawget(cod, "LobbyBase") or nil
      local fn = type(base) == "table" and base[name] or nil
      if type(fn) == "function" then
        return fn(self, controller)
      end
    end)
  end

  Compat.Add("PC functions", function()
    if type(rawget(_G, "DataSources")) ~= "table" then
      return false
    end
    Compat.Define("MapImageToModPreview", function(id)
      if type(id) == "string" and Compat.UsingMap() and (id == Compat.info.map or id == Compat.info.ugc) then
        return "codx_map_preview_" .. Compat.info.map
      end
      local map = Compat.MapNamed(id)
      if map ~= nil and map.preview ~= nil then
        return map.preview
      end
      return id
    end)
    Compat.DefineAll({ "GamepadsConnectedAny", "GamepadsConnectedIsActive", "IsStarterPackWatermarkHidden", "PaintshopEditAvailable" }, Compat.Yes)
    Compat.DefineAll({ "AllowGuestSplitScreenOnline", "IsChunkDownloading", "IsChunksRestrictedButtonByParty", "IsFilterActive", "IsRestrictedButtonByParty",
      "IsServerBrowserEnabled", "IsSplitscreenLobbyRoomAvailable", "IsSplitscreenPlayAvailable", "IsSplitscreenPlayerSignedIn", "IsStarterPackMaxLevel",
      "IsStarterPackNotAvailableButton", "IsStarterPackRestrictedButton", "IsStarterPackRestrictedButtonByParty", "IsSteamServerBrowserEmpty",
      "IsSteamServerBrowserUpdating", "PartyMemberMissingContent", "SteamServerIsCurrentServerTypeFavorites", "SteamServerIsCurrentServerTypeHistory",
      "SteamServerSortMatchesHeaderAscending", "SteamServerSortMatchesHeaderDescending" }, Compat.No)
    Compat.Define("IsGameModeOwned", function(mode)
      local modes = type(rawget(_G, "Enum")) == "table" and Enum.eModes or nil
      return mode ~= nil and modes ~= nil and (mode == modes.MODE_CAMPAIGN or mode == modes.MODE_MULTIPLAYER or mode == modes.MODE_ZOMBIES)
    end)
    LobbyAction("OpenServerSettings")
    LobbyAction("OpenBotSettings")
    Compat.DefineAll({ "CheckNavRestrictions", "DisableMouseButtonOnElement", "DisableMouseOnElement", "DisableMouseOnMenuElement", "EnableMouseOnElement",
      "EnableMouseOnMenuElement", "HideMouseCursor", "JoinServerBrowser", "LobbySplitscreenToggle", "OpenServerBrowser", "OpenServerBrowserFilters",
      "RefreshLobbyServerBrowser", "ServerBrowserCancelRequest", "ServerBrowserQuickRefresh", "ServerBrowserRefreshServer", "ServerBrowserRequestPlayersList",
      "ServerBrowserSetFavorite", "ServerBrowserToggleFilter", "ServerFiltersEditKeywords", "ServerFiltersHandleKeyboardComplete", "ServerSettingsEditDescription",
      "ServerSettingsEditName", "ServerSettingsEditPassword", "ServerSettingsHandleKeyboardComplete", "SetCompetitiveAttachmentSettingsTab",
      "SetCompetitiveItemSettingsFilter", "SetGameSettingsTab", "SetNetworkMode", "SetPregameVoteFilter", "ShouldUnloadMod", "ShowMouseCursor", "StarterParckPurchase",
      "StoreButtonOpenSteamStore" }, Compat.Nothing)
    Compat.DefineAll({ "GetAARXPNextLevel", "GetAARXPStarterPackNotice", "GetAARXpEarned", "GetGameTypeDisplayString", "SecondsAsTimePlayedStringShort", "TruncateString",
      "TruncateTo32Chars", "TruncateTo64Chars" }, Compat.Same)
    return true
  end)

  Compat.Add("PC constants", function()
    local enums = Compat.Inner(rawget(_G, "LuaEnums"))
    if enums == nil then
      return false
    end
    if enums.MODS_BASE_PATH == nil then
      rawset(enums, "MODS_BASE_PATH", "mods")
    end
    if enums.USERMAP_BASE_PATH == nil then
      rawset(enums, "USERMAP_BASE_PATH", "usermaps")
    end
    return true
  end)

  local function Field(owner, name, fn)
    local cod = Compat.Cod()
    local at = cod ~= nil and rawget(cod, owner) or nil
    if type(at) == "table" and rawget(at, name) == nil then
      pcall(rawset, at, name, fn)
    end
  end

  local function OpenServerSettings(self, controller)
    local cod = Compat.Cod()
    local base = cod ~= nil and rawget(cod, "LobbyBase") or nil
    local lui = rawget(_G, "LUI")
    if type(base) ~= "table" or type(lui) ~= "table" or type(lui.createMenu) ~= "table" or type(rawget(_G, "OpenOverlay")) ~= "function" then
      return nil
    end
    if lui.createMenu.ServerSettings == nil then
      try_require("ui.uieditor.menus.PC.ServerSettings")
    end
    if type(lui.createMenu.ServerSettings) ~= "function" then
      return nil
    end
    local activity = type(base.LeaderActivity) == "table" and base.LeaderActivity.EDITING_GAME_RULES or nil
    if activity ~= nil and type(base.SetLeaderActivity) == "function" then
      pcall(base.SetLeaderActivity, controller, activity)
    end
    local menu = OpenOverlay(self, "ServerSettings", controller)
    if menu ~= nil and type(base.ResetLeaderActivity) == "function" and type(lui.OverrideFunction_CallOriginalFirst) == "function" then
      lui.OverrideFunction_CallOriginalFirst(menu, "close", function()
        base.ResetLeaderActivity(controller)
      end)
    end
    return menu
  end

  Compat.Add("PC tables", function()
    local cod = Compat.Cod()
    if cod == nil then
      return false
    end
    Field("AARUtility", "EstimateEarnedXP", Compat.Zero)
    Field("LobbyBase", "LobbyQuitOrLeaveParty", Compat.Nothing)
    Field("LobbyBase", "OpenServerSettings", OpenServerSettings)
    Field("LobbyBase", "SplitscreenLobbyRoomAvailable", Compat.No)
    Field("LobbyBase", "SplitscreenPlayAvailable", Compat.No)
    Field("LobbyBase", "UGCActivity", Compat.Nothing)
    Field("LobbyMenus", "MPButtonsModGame", Compat.Nothing)
    Field("LobbyUtility", "BitsToComplainAbout", Compat.Zero)
    Field("LobbyUtility", "RequiredDLCMaskForPlaylist", Compat.Zero)
    Field("PrestigeUtility", "ResetForStarterPack", Compat.Nothing)
    if rawget(cod, "GetRequiredDLCBitsFromPlaylist") == nil then
      rawset(cod, "GetRequiredDLCBitsFromPlaylist", Compat.Zero)
    end
    local numbers = { CONTENT_MODS_INDEX = 999, GAMEMODE_FREERUN = 4, GAMEMODE_MANUAL_PLAYLIST = 6 }
    for name, value in pairs(numbers) do
      if rawget(cod, name) == nil then
        rawset(cod, name, value)
      end
    end
    return false
  end)

  Compat.Add("menu overrides", function()
    local lui = rawget(_G, "LUI")
    if type(lui) ~= "table" or type(rawget(lui, "OverrideFunction_CallOriginalFirst")) ~= "function" or type(rawget(lui, "OverrideFunction_CallOriginalSecond")) ~= "function" then
      return false
    end
    for _, name in ipairs({ "OverrideFunction_CallOriginalFirst", "OverrideFunction_CallOriginalSecond" }) do
      local original = rawget(lui, name)
      rawset(lui, name, function(element, ...)
        if element == nil then
          return nil
        end
        return original(element, ...)
      end)
    end
    return true
  end)

  local opener = nil

  Compat.Add("menu openers", function()
    local current = rawget(_G, "GoBackAndOpenOverlayOnParent")
    if type(current) ~= "function" or type(rawget(_G, "OpenOverlay")) ~= "function" or type(rawget(_G, "GoBack")) ~= "function" then
      return false
    end
    if current ~= opener then
      opener = function(menu, name, controller)
        return OpenOverlay(GoBack(menu, controller), name, controller)
      end
      rawset(_G, "GoBackAndOpenOverlayOnParent", opener)
    end
    return false
  end)

  Compat.Add("prestige check", function()
    local capable = rawget(_G, "IsGameModeParagonCapable")
    local engine = Compat.Engine()
    if type(capable) ~= "function" or engine == nil then
      return false
    end
    rawset(_G, "IsGameModeParagonCapable", function(mode, ...)
      if not capable(mode, ...) then
        return false
      end
      if type(engine.CurrentSessionMode) == "function" and mode ~= engine.CurrentSessionMode() then
        return true
      end
      local ok, has = pcall(function()
        return CoD.GetPlayerStats(engine.GetPrimaryController()).PlayerStatsList.PARAGON_RANK ~= nil
      end)
      return ok and has == true
    end)
    return true
  end)
end
