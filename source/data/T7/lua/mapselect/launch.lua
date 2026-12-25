do
  local LaunchNames = { "LobbyLANLaunchGame", "LobbyOnlineCustomLaunchGame", "LobbyOnlineCustomLaunchGame_SelectionList" }

  local function BlockedLaunch(menu, controller)
    local map = Tabs.CustomById(Tabs.CurrentMap())
    if map == nil or map.ready == true then
      return false
    end
    local reason = CoDxText(map.checked == true and type(map.problem) == "string" and map.problem or "CODX_MAPS_STILL_CHECKING")
    local title = Tabs.TitleOf(map)
    Warn(map.id .. " cannot start: " .. (map.status ~= "" and map.status or reason))
    pcall(Tabs.ShowChoice, menu, controller or 0, CoDxText("CODX_MAPS_CANT_LOAD_CAPS"), CoDxText("CODX_MAPS_CANT_LOAD", title, reason),
      { { label = CoDxText("MENU_OK"), focus = true } })
    return true
  end

  local function AskWaiting(menu, controller, start)
    local lobby = rawget(_G, "CoDxLobbyMaps")
    local waiting = type(lobby) == "table" and lobby.waiting() or {}
    if #waiting == 0 then
      return false
    end
    return Tabs.ShowChoice(menu, controller or 0, CoDxText("CODX_LOBBY_WAITING_CAPS"), CoDxText("CODX_LOBBY_WAITING", table.concat(waiting, ", ")), {
      { label = CoDxText("CODX_LOBBY_START"), run = start },
      { label = CoDxText("CODX_LOBBY_WAIT"), focus = true },
    })
  end

  local function GuardLaunch(name, original)
    return function(menu, element, controller, ...)
      local okB, blocked = pcall(BlockedLaunch, menu, controller)
      if okB and blocked then
        return
      end
      if not okB then
        Warn(name .. " check failed: " .. tostring(blocked))
      end
      local okW, asked = pcall(AskWaiting, menu, controller, function() original(menu, element, controller) end)
      if okW and asked then
        return
      end
      if not okW then
        Warn("the check for players without the map failed: " .. tostring(asked))
      end
      return original(menu, element, controller, ...)
    end
  end

  function Tabs.WrapLaunch()
    Tabs.launchHooks = Tabs.launchHooks or {}
    for _, name in ipairs(LaunchNames) do
      local current = rawget(_G, name)
      if type(current) == "function" and Tabs.launchHooks[name] ~= current then
        local hook = GuardLaunch(name, current)
        Tabs.launchHooks[name] = hook
        rawset(_G, name, hook)
        local buttons = type(CoD) == "table" and rawget(CoD, "LobbyButtons") or nil
        if type(buttons) == "table" then
          for _, button in pairs(buttons) do
            if type(button) == "table" and rawget(button, "action") == current then
              rawset(button, "action", hook)
            end
          end
        end
      end
    end
  end

  local function InZombies()
    local ok, mode = pcall(Engine.CurrentSessionMode)
    return ok and type(Enum) == "table" and type(Enum.eModes) == "table" and mode == Enum.eModes.MODE_ZOMBIES
  end

  function Tabs.WrapSavedMap()
    local original = rawget(_G, "SetMap")
    if type(original) ~= "function" then
      return false
    end
    if original == Tabs.savedMapWrapper then
      return true
    end
    Tabs.savedMapWrapper = function(controller, map, ...)
      if InZombies() and type(map) == "string" and string.sub(map, 1, 3) == "zm_" and not rawget(_G, "CoDxRestoringMap") then
        Engine.SetDvar("codx_last_zm_pick", map)
      end
      if Tabs.CustomById(map) ~= nil then
        pcall(Tabs.EnsureCustomEntries)
      end
      return original(controller, map, ...)
    end
    rawset(_G, "SetMap", Tabs.savedMapWrapper)
    return true
  end
end
