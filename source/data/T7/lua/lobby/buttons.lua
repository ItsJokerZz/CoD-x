do
  local function open_browser(key, mode)
    return function(self, element, controller, param, menu)
      local ok, err = pcall(function()
        state.mode = mode
        state.dirty = true
        state.blob = nil
        state.tab = 1
        pcall(engine.LobbyServerListSetMainModeFilter, mode)
        pcall(engine.LobbyServerRefreshLocalServers, controller)
        OpenPopup(menu, Lobby.pc_menu_name, controller)
      end)
      if not ok then
        warn("server browser (" .. key .. ") failed to open: " .. tostring(err))
        flush()
      end
    end
  end

  local browser_lobbies = { UI_MPLOBBYMAIN = "MP_FIND_MATCH", UI_MPLOBBYONLINE = "MP_FIND_MATCH", UI_MPLOBBYLANGAME = "MP_FIND_MATCH",
    UI_ZMLOBBYONLINE = "ZM_FIND_MATCH", UI_ZMLOBBYLANGAME = "ZM_FIND_MATCH" }

  function Lobby.keep_browser(id, list)
    local targets = Lobby.ui_targets()
    if type(list) ~= "table" or not mod_owns("LobbyMenus", "LobbyMenuButtons") then
      return
    end
    for name, key in pairs(browser_lobbies) do
      if type(targets[name]) == "table" and targets[name].id == id then
        local button = cod.LobbyButtons[key]
        local wired = type(button) == "table" and button.codx == true and button.action or nil
        for _, entry in ipairs(list) do
          if type(entry) == "table" and (entry.customId == "btnCodxServers" or (wired ~= nil and entry.action == wired)) then
            return
          end
        end
        if type(list[#list]) == "table" then
          list[#list].isLastButtonInGroup = true
        end
        table.insert(list, {
          optionDisplay = Lobby.label,
          action = wired or open_browser(key, Lobby.buttons[key]),
          customId = "btnCodxServers",
          isLargeButton = false,
          isLastButtonInGroup = false,
          disabled = false,
          selected = false,
          isBreadcrumbNew = false,
          warning = false
        })
        return
      end
    end
  end

  local function cac_locked(controller)
    local check = rawget(_G, "CoDxCacLocked")
    return type(check) == "function" and check(controller) == true
  end

  local cac_seen = nil

  local function watch_cac()
    if type(enum) ~= "table" or type(enum.eModes) ~= "table" or engine.CurrentSessionMode() ~= enum.eModes.MODE_MULTIPLAYER then
      return
    end
    local locked = cac_locked(0)
    if cac_seen == nil then
      cac_seen = locked
      return
    end
    if locked == cac_seen then
      return
    end
    cac_seen = locked
    local model = engine.GetModel(engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    engine.ForceNotifyModelSubscriptions(model)
  end

  rawset(_G, "CoDxCacWatch", function()
    local ok, err = pcall(watch_cac)
    if not ok then
      warn_once("cac watch " .. tostring(err), "lobby: the Create a Class lock check failed: " .. tostring(err))
    end
  end)

  function Lobby.install()
    local ok, err = pcall(function()
      Lobby.build_filter_row_class()
      sources.CodxFilters = Lobby.filters_source
      lui.createMenu[Lobby.filter_menu_name] = Lobby.create_filter_menu
    end)
    if not ok then
      warn_once("install " .. tostring(err), "browser: the menu could not be set up: " .. tostring(err))
    end
    return ok
  end

  function Lobby.wire_buttons()
    for key, mode in pairs(Lobby.buttons) do
      local button = cod.LobbyButtons[key]
      if type(button) == "table" then
        button.stringRef = Lobby.label
        button.disabledFunc = nil
        button.defaultState = nil
        button.action = open_browser(key, mode)
        button.codx = true
      end
    end
    if mod_owns("LobbyMenuButtons") then
      return
    end
    for _, key in ipairs({ "MP_CAC", "MP_CAC_NO_WARNING" }) do
      local button = cod.LobbyButtons[key]
      if type(button) == "table" then
        button.disabledFunc = cac_locked
      end
    end
  end

  local function hidden_key(key)
    return string.sub(key, 1, 7) == "THEATER" or key == "STORE" or key == "PLAY_LOCAL" or string.find(string.upper(key), "ARENA", 1, true) ~= nil
  end

  local function hidden_buttons()
    local names = {}
    local ids = {}
    for key, button in pairs(cod.LobbyButtons) do
      if type(key) == "string" and type(button) == "table" and hidden_key(key) then
        if button.stringRef ~= nil then
          names[button.stringRef] = key
        end
        if button.customId ~= nil then
          ids[button.customId] = key
        end
      end
    end
    return names, ids
  end

  function Lobby.remove_buttons(list)
    if type(list) ~= "table" then
      return
    end
    local names, ids = hidden_buttons()
    local index = #list
    while index >= 1 do
      local entry = list[index]
      local arena = type(entry) == "table" and type(entry.optionDisplay) == "string" and string.find(string.upper(entry.optionDisplay), "ARENA", 1, true) ~= nil
      if type(entry) == "table" and (arena or names[entry.optionDisplay] ~= nil or ids[entry.customId] ~= nil) then
        if entry.isLastButtonInGroup == true and index > 1 and type(list[index - 1]) == "table" then
          list[index - 1].isLastButtonInGroup = true
        end
        table.remove(list, index)
      end
      index = index - 1
    end
  end

  local function is_public_match(entry)
    if type(entry) ~= "table" then
      return false
    end
    local button = cod.LobbyButtons.MP_PUBLIC_MATCH
    if type(button) ~= "table" then
      return false
    end
    return (button.customId ~= nil and entry.customId == button.customId) or (button.stringRef ~= nil and entry.optionDisplay == button.stringRef)
  end

  local function is_custom_games(entry)
    if type(entry) ~= "table" then
      return false
    end
    local button = cod.LobbyButtons.MP_CUSTOM_GAMES
    if type(button) ~= "table" then
      return false
    end
    return (button.customId ~= nil and entry.customId == button.customId) or (button.stringRef ~= nil and entry.optionDisplay == button.stringRef)
  end

  local function place_custom_games(list, first)
    local from = nil
    for index, entry in ipairs(list) do
      if is_custom_games(entry) then
        from = index
        break
      end
    end
    if from == nil or from == first + 1 then
      return
    end
    local custom = table.remove(list, from)
    local before = list[first]
    if type(before) == "table" then
      before.isLastButtonInGroup = false
    end
    custom.isLastButtonInGroup = true
    table.insert(list, first + 1, custom)
  end

  function Lobby.merge_public_match(controller, id, list, original)
    local data = rawget(_G, "LobbyData")
    local targets = type(data) == "table" and data.UITargets or nil
    if type(targets) ~= "table" or type(list) ~= "table" then
      return
    end
    local main = targets.UI_MPLOBBYMAIN
    local online = targets.UI_MPLOBBYONLINE
    if type(main) ~= "table" or type(online) ~= "table" or id ~= main.id then
      return
    end
    local at = nil
    for index, entry in ipairs(list) do
      if is_public_match(entry) then
        at = index
        break
      end
    end
    if at == nil then
      return
    end
    local extra = original(controller, online.id)
    if type(extra) ~= "table" then
      warn_once("merge missing", "lobby: the public match lobby buttons could not be read, Public Match stays")
      return
    end
    local present = {}
    for _, entry in ipairs(list) do
      if type(entry) == "table" and entry.customId ~= nil then
        present[entry.customId] = true
      end
    end
    table.remove(list, at)
    local position = at
    local added = 0
    for _, entry in ipairs(extra) do
      if type(entry) == "table" and not (entry.customId ~= nil and present[entry.customId]) then
        table.insert(list, position, entry)
        position = position + 1
        added = added + 1
      end
    end
    if added > 0 then
      place_custom_games(list, at)
    end
  end

  function Lobby.remove_campaign_join(id, list)
    local data = rawget(_G, "LobbyData")
    local targets = type(data) == "table" and data.UITargets or nil
    if type(targets) ~= "table" or type(list) ~= "table" then
      return
    end
    local wanted = false
    for _, name in ipairs({ "UI_CPLOBBYONLINE", "UI_CP2LOBBYONLINE", "UI_DOALOBBYONLINE" }) do
      if type(targets[name]) == "table" and targets[name].id == id then
        wanted = true
      end
    end
    if not wanted then
      return
    end
    local names = {}
    local ids = {}
    for _, key in ipairs({ "CP_JOIN_PUBLIC_GAME", "CPZM_FIND_MATCH", "CP_DOA_JOIN_PUBLIC_GAME" }) do
      local button = cod.LobbyButtons[key]
      if type(button) == "table" then
        if button.stringRef ~= nil then
          names[button.stringRef] = true
        end
        if button.customId ~= nil then
          ids[button.customId] = true
        end
      end
    end
    local index = #list
    while index >= 1 do
      local entry = list[index]
      if type(entry) == "table" and (names[entry.optionDisplay] or ids[entry.customId]) then
        if entry.isLastButtonInGroup == true and index > 1 and type(list[index - 1]) == "table" then
          list[index - 1].isLastButtonInGroup = true
        end
        table.remove(list, index)
      end
      index = index - 1
    end
  end

  function Lobby.remove_custom_leaderboard(list)
    local button = cod.LobbyButtons.MP_CUSTOM_LOBBY_LEADERBOARD
    if type(button) ~= "table" or type(button.action) ~= "function" or type(list) ~= "table" then
      return
    end
    local index = #list
    while index >= 1 do
      local entry = list[index]
      if type(entry) == "table" and entry.action == button.action then
        if entry.isLastButtonInGroup == true and index > 1 and type(list[index - 1]) == "table" then
          list[index - 1].isLastButtonInGroup = true
        end
        table.remove(list, index)
      end
      index = index - 1
    end
  end

  function Lobby.hide_outfit_store()
    rawset(_G, "OpenOutfitStore", function()
      return false
    end)
  end
end
