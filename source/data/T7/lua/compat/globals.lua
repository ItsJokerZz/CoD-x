do
  local shared = { "OverlayUtility", "OverlayTypes", "DataSources", "DataSourceHelpers", "Menu", "OptionsList", "OptionInfo", "CategoryFrame", "ChooseDecal", "Board",
    "UIElement", "UIImage", "LUIButton", "ListSetup", "GoBack", "CreateModel", "GetModel", "GetModelValue", "GetModelForController", "SetModelValue",
    "SubscribeToModelAndUpdateState", "UnsubscribeAndFreeModel", "Localize", "Dvar", "RegisterImage", "SetOptionValue", "SendMenuResponse", "OptionsUtility",
    "ButtonPrompts", "PlayerOptions" }
  local holders = { "OverlayTypes", "OptionsList", "OptionInfo", "CategoryFrame", "PlayerOptions", "Overlays" }

  local function Holder()
    return setmetatable({}, { __index = function(holder, key)
      local value = {}
      rawset(holder, key, value)
      return value
    end })
  end

  local function Shared(name)
    local sources = { "CoD", "LUI", "Engine" }
    for i = 1, #sources do
      local source = rawget(_G, sources[i])
      local value = type(source) == "table" and rawget(source, name) or nil
      if value ~= nil then
        return value
      end
    end
    return nil
  end

  Compat.Add("shared names", function()
    if type(rawget(_G, "DataSources")) ~= "table" or type(rawget(_G, "DataSourceHelpers")) ~= "table" then
      return false
    end
    for i = 1, #shared do
      if rawget(_G, shared[i]) == nil then
        local value = Shared(shared[i])
        if value ~= nil then
          rawset(_G, shared[i], value)
        end
      end
    end
    for i = 1, #holders do
      if rawget(_G, holders[i]) == nil then
        rawset(_G, holders[i], Holder())
      end
    end
    return false
  end)

  local function ModValue(key)
    return function()
      local value = Compat.info[key]
      if Compat.UsingMod() and type(value) == "string" and value ~= "" then
        return value
      end
      if Compat.UsingMap() then
        return "usermaps"
      end
      return ""
    end
  end

  local function Using()
    return Compat.UsingMod() or Compat.UsingMap()
  end

  local function MapId()
    if Compat.UsingMap() then
      return Compat.info.ugc or Compat.info.map
    end
    return ""
  end

  Compat.mods = {
    Mods_Enabled = Compat.Yes,
    Mods_IsModLoaded = Compat.UsingMod,
    Mods_IsUGC = Compat.UsingMod,
    Mods_IsUsingMods = Using,
    Mods_IsUsingUsermap = Compat.UsingMap,
    Mods_Lists_IsInstalled = Compat.Yes,
    Mods_LoadMod = Compat.Nothing,
    Mods_UsingModsInternalName = ModValue("internal"),
    Mods_UsingModsUgcName = ModValue("modUgc"),
    Mods_UsingModsVersion = Compat.Zero,
    Mods_UsingUsermapUgcName = MapId,
  }

  Compat.Add("mod names", function()
    for name, fn in pairs(Compat.mods) do
      Compat.Define(name, fn)
    end
    return true
  end)

  Compat.Add("PC lobby", function()
    local data = Compat.Inner(rawget(_G, "LobbyData"))
    local targets = data ~= nil and Compat.Inner(rawget(data, "UITargets")) or nil
    if targets == nil then
      return false
    end
    if rawget(targets, "UI_MPLOBBYONLINEMODGAME") ~= nil then
      return false
    end
    local custom = rawget(targets, "UI_MPLOBBYONLINECUSTOMGAME")
    if type(custom) ~= "table" then
      return false
    end
    local target = {}
    for name, value in pairs(custom) do
      target[name] = value
    end
    target.id = 320
    target.name = "MPLobbyOnlineModGame"
    target.title = "MENU_CUSTOMGAMES_CAPS"
    target.kicker = ""
    target.room = "mp_custom"
    rawset(targets, "UI_MPLOBBYONLINEMODGAME", target)
    return false
  end)

  Compat.Add("lobby helpers", function()
    local helpers = Compat.Inner(rawget(_G, "LuaUtils"))
    if helpers == nil then
      return false
    end
    local extra = {
      IsStarterPack = Compat.No,
      IsStarterPackParty = Compat.No,
      IsCustomGameTarget = Compat.No,
      IsPartyMemberMissingRequiredChunk = Compat.No,
      isHost = Compat.Yes,
      isOnlineGame = Compat.No,
      isRankedGame = Compat.No,
      QuitGame = Compat.Nothing,
      SetNetworkMode = Compat.Nothing,
      ShowPasswordInput = Compat.Nothing,
      HandleSteamClientPasswordComplete = Compat.Nothing,
      GetSteamServerPasswordModel = Compat.Nothing,
    }
    for name, fn in pairs(Compat.mods) do
      if rawget(helpers, name) == nil then
        rawset(helpers, name, fn)
      end
    end
    for name, fn in pairs(extra) do
      if rawget(helpers, name) == nil then
        rawset(helpers, name, fn)
      end
    end
    return true
  end)
end
