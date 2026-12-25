do
  Lobby.pc_menu_name = "LobbyServerBrowserOnline"
  Lobby.pc_active_list = nil
  Lobby.pc_focus_address = nil
  local pc_kind = 0
  local pc_sort_names = { "PROTECTED", "DEDICATED", "RANKED", "NAME", "MAP", "HARDCORE", "GAMETYPE", "PLAYERS", "PING" }
  local pc_sort_fields = {
    PROTECTED = function(row) return row.locked and 1 or 0 end,
    DEDICATED = function(row) return 1 end,
    RANKED = function(row) return 0 end,
    NAME = function(row) return string.lower(row.host) end,
    MAP = function(row) return row.map end,
    HARDCORE = function(row) return row.hardcore and 1 or 0 end,
    GAMETYPE = function(row) return row.gametype end,
    PLAYERS = function(row) return row.count end,
    PING = function(row) return row.ping > 0 and row.ping or 99999 end,
  }

  function Lobby.pc_set(name, value)
    local root = engine.CreateModel(engine.GetGlobalModel(), "serverBrowser")
    if root == nil then
      return
    end
    local child = engine.CreateModel(root, name)
    if child ~= nil then
      engine.SetModelValue(child, value)
    end
  end

  function Lobby.pc_define_enums()
    local e = rawget(_G, "Enum")
    if type(e) ~= "table" then
      return
    end
    if type(e.SteamServerRequestType) ~= "table" then
      e.SteamServerRequestType = {
        STEAM_SERVER_REQUEST_TYPE_INTERNET = 0,
        STEAM_SERVER_REQUEST_TYPE_ZOMBIES = 1,
        STEAM_SERVER_REQUEST_TYPE_LAN = 2,
        STEAM_SERVER_REQUEST_TYPE_HISTORY = 3,
        STEAM_SERVER_REQUEST_TYPE_FRIENDS = 4,
        STEAM_SERVER_REQUEST_TYPE_FAVORITES = 5,
      }
    end
    if type(e.SteamServerSortType) ~= "table" then
      local sorts = {}
      local number = 0
      for _, name in ipairs(pc_sort_names) do
        sorts["STEAM_SERVER_SORT_TYPE_" .. name .. "_ASCENDING"] = number
        sorts["STEAM_SERVER_SORT_TYPE_" .. name .. "_DESCENDING"] = number + 1
        number = number + 2
      end
      e.SteamServerSortType = sorts
    end
    if type(e.SteamServerFilterType) ~= "table" then
      e.SteamServerFilterType = {
        STEAM_SERVER_BROWSER_FILTERTYPE_MAP = 0,
        STEAM_SERVER_BROWSER_FILTERTYPE_GAMETYPE = 1,
        STEAM_SERVER_BROWSER_FILTERTYPE_MOD = 2,
        STEAM_SERVER_BROWSER_FILTERTYPE_KEYWORDS = 3,
      }
    end
    if type(e.SteamServerAttributeFilter) ~= "table" then
      e.SteamServerAttributeFilter = {
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_DEDICATED = 0,
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_NOTDEDICATED = 1,
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_RANKED = 2,
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_UNRANKED = 3,
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_HARDCORE = 4,
        STEAM_SERVER_BROWSER_ATTRIBUTEFILTER_CORE = 5,
      }
    end
  end

  function Lobby.pc_info(index)
    local row = state.rows[index + 1]
    if row == nil then
      return nil
    end
    local extra = state.details[row.address]
    return {
      serverIndex = row.index,
      connectAddr = row.address,
      ping = row.ping > 0 and row.ping or 0,
      modName = extra ~= nil and extra.mod or "",
      map = row.mapKey,
      desc = extra ~= nil and extra.description or "",
      playerCount = row.count,
      botCount = row.bots,
      maxPlayers = row.capacity,
      password = row.locked,
      secure = false,
      name = row.host,
      gametype = row.kind,
      dedicated = true,
      ranked = false,
      hardcore = row.hardcore,
      zombies = state.mode == Lobby.zombies_mode,
      campaign = 0,
      rounds = 0,
    }
  end

  Lobby.pc_after_sort = nil
  Lobby.pc_update_favorite_label = nil

  local function pc_sort(sort_type)
    state.sort_type = sort_type
    state.sort = nil
    local types = rawget(_G, "Enum") and Enum.SteamServerSortType or nil
    if type(types) == "table" and sort_type ~= nil then
      for _, name in ipairs(pc_sort_names) do
        local ascending = types["STEAM_SERVER_SORT_TYPE_" .. name .. "_ASCENDING"] == sort_type
        local descending = types["STEAM_SERVER_SORT_TYPE_" .. name .. "_DESCENDING"] == sort_type
        if ascending or descending then
          local field = pc_sort_fields[name]
          state.sort = function(a, b)
            local x = field(a)
            local y = field(b)
            if x == y then
              return false
            end
            if ascending then
              return x < y
            end
            return x > y
          end
        end
      end
    end
    state.dirty = true
  end

  local function pc_request(kind)
    pc_kind = kind
    local types = Enum.SteamServerRequestType
    local tab = 1
    if kind == types.STEAM_SERVER_REQUEST_TYPE_LAN then
      tab = 2
    elseif kind == types.STEAM_SERVER_REQUEST_TYPE_FAVORITES then
      tab = 3
    elseif kind == types.STEAM_SERVER_REQUEST_TYPE_HISTORY then
      tab = 4
    end
    state.tab = tab
    state.dirty = true
    if tab >= 2 then
      pcall(engine.LobbyServerRefreshLocalServers, state.controller)
    end
    if Lobby.pc_update_favorite_label ~= nil then
      pcall(Lobby.pc_update_favorite_label)
    end
  end

  local function pc_controller(...)
    for position = 1, select("#", ...) do
      local value = select(position, ...)
      if type(value) == "number" then
        return value
      end
    end
    return state.controller
  end

  local function pc_arg_address(...)
    for position = 1, select("#", ...) do
      local candidate = select(position, ...)
      local kind = type(candidate)
      if kind == "table" or kind == "userdata" then
        local ok, address = pcall(function()
          local model = candidate:getModel()
          if model ~= nil then
            local child = engine.GetModel(model, "connectAddr")
            if child ~= nil then
              return engine.GetModelValue(child)
            end
          end
          return nil
        end)
        if ok and type(address) == "string" and address ~= "" then
          return address
        end
      end
    end
    return Lobby.pc_focus_address
  end

  function Lobby.pc_row_of(address)
    for _, row in ipairs(state.rows) do
      if row.address == address then
        return row
      end
    end
    return nil
  end

  function Lobby.pc_favorite_key()
    local row = Lobby.pc_focus_address ~= nil and Lobby.pc_row_of(Lobby.pc_focus_address) or nil
    if row ~= nil and row.fav then
      return "CODX_UNFAVORITE_CAPS"
    end
    return "CODX_FAVORITE_CAPS"
  end

  Lobby.pc_update_favorite_label = function()
    local menu = state.pc
    local button = Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE
    if menu ~= nil and button ~= nil then
      CoD.Menu.SetButtonLabel(menu, button, Lobby.pc_favorite_key())
    end
    local tag = state.pc_fav_tag
    if tag ~= nil then
      local row = Lobby.pc_focus_address ~= nil and Lobby.pc_row_of(Lobby.pc_focus_address) or nil
      pcall(tag.setAlpha, tag, (row ~= nil and row.fav) and 1 or 0)
    end
    if state.pc_counter_update ~= nil then
      pcall(state.pc_counter_update)
    end
  end

  function Lobby.pc_define_natives()
    engine.SteamServerBrowser_RequestServers = function(kind)
      pc_request(kind)
    end
    engine.SteamServerBrowser_CancelServerRequest = function() end
    engine.SteamServerBrowser_GetServerInfo = function(index)
      return Lobby.pc_info(index)
    end
    engine.SteamServerBrowser_Sort = function(sort_type)
      pc_sort(sort_type)
      Lobby.pc_set("serverListSortType", sort_type)
      if Lobby.pc_after_sort ~= nil then
        pcall(Lobby.pc_after_sort, sort_type)
      end
    end
    engine.SteamServerBrowser_GetCurrentServerRequestType = function()
      return pc_kind
    end
    engine.SteamServerBrowser_RequestPlayersInfo = function() end
    engine.SteamServerBrowser_GetPlayerCount = function()
      return 0
    end
    engine.SteamServerBrowser_GetPlayerInfo = function()
      return nil
    end
    engine.SteamServerBrowser_AddFilter = function() end
    engine.SteamServerBrowser_RemoveFilter = function() end
    engine.SteamServerBrowser_ClearFilter = function() end
    engine.SteamServerBrowser_SetAttributeFilter = function() end
    engine.SteamServerBrowser_ClearAttributeFilters = function() end
  end

  local function pc_sort_wanted(column, field)
    if type(column) == "number" then
      return column
    end
    local ok, value = pcall(function()
      return column[field]
    end)
    if ok and type(value) == "number" then
      return value
    end
    return nil
  end

  function Lobby.pc_define_globals()
    local function define(name, fn, force)
      if force or rawget(_G, name) == nil then
        rawset(_G, name, fn)
      end
    end
    define("IsServerBrowserEnabled", function()
      return true
    end, true)
    define("IsSteamServerBrowserEmpty", function()
      return #state.rows == 0
    end, true)
    define("IsSteamServerBrowserUpdating", function()
      return state.searching == true
    end, true)
    define("SteamServerIsCurrentServerTypeFavorites", function()
      return state.tab == 3
    end, true)
    define("SteamServerIsCurrentServerTypeHistory", function()
      return state.tab == 4
    end, true)
    define("SteamServerSortMatchesHeaderAscending", function(column)
      local wanted = pc_sort_wanted(column, "ascendingSort")
      return wanted ~= nil and state.sort_type ~= nil and state.sort_type == wanted
    end, true)
    define("SteamServerSortMatchesHeaderDescending", function(column)
      local wanted = pc_sort_wanted(column, "descendingSort")
      return wanted ~= nil and state.sort_type ~= nil and state.sort_type == wanted
    end, true)
    define("ServerBrowserCancelRequest", function() end, true)
    define("ServerBrowserRequestPlayersList", function(...)
      local address = pc_arg_address(...)
      if address ~= nil then
        Lobby.pc_focus_address = address
        pcall(engine.SetDvar, "codx_srv_want", address)
        pcall(Lobby.pc_update_favorite_label)
      end
    end, true)
    define("JoinServerBrowser", function(...)
      local address = pc_arg_address(...)
      local row = address ~= nil and Lobby.pc_row_of(address) or nil
      if row ~= nil then
        Lobby.join(row.index, row.address, pc_controller(...))
      end
    end, true)
    define("ServerBrowserSetFavorite", function(...)
      local address = pc_arg_address(...)
      local row = address ~= nil and Lobby.pc_row_of(address) or nil
      if row ~= nil then
        engine.SetDvar("codx_fav_cmd", (row.fav and "-" or "+") .. row.address)
      end
    end, true)
    define("ServerBrowserRefreshServer", function(...)
      pcall(engine.LobbyServerRefreshLocalServers, pc_controller(...))
    end, true)
    define("RefreshLobbyServerBrowser", function(...)
      state.dirty = true
      pcall(engine.LobbyServerRefreshLocalServers, pc_controller(...))
    end, true)
    define("OpenServerBrowserFilters", function(menu, element, controller)
      OpenPopup(menu, Lobby.filter_menu_name, controller or state.controller)
    end, true)
    define("IsSelfModelValueTrue", function(element, controller, name)
      local ok, value = pcall(function()
        local model = element:getModel()
        local child = model ~= nil and engine.GetModel(model, name) or nil
        return child ~= nil and engine.GetModelValue(child) or false
      end)
      return ok and (value == true or value == 1)
    end, false)
    define("MapNameToLocalizedMapName", function(key)
      return Lobby.map_name(key)
    end, false)
    define("MapNameToMapImage", function(key)
      local loader = rawget(_G, "MapNameToMapLoadingImage")
      if type(loader) == "function" then
        return loader(key)
      end
      return ""
    end, false)
    Lobby.mode_stand_in = Lobby.mode_stand_in or function(key)
      return Lobby.mode_name(key)
    end
    define("GetGameTypeDisplayString", Lobby.mode_stand_in, false)
    define("SecondsAsTimePlayedStringShort", function(seconds)
      return tostring(seconds or 0)
    end, false)
    define("TrimLabelIfLanguageReversed", function() end, false)
    define("ScaleWidgetToLabel", function() end, false)
    define("IsStarterPackNotAvailableButton", function()
      return false
    end, false)
    define("IsFilterActive", function()
      return false
    end, false)
    define("IsFlyoutMenuOpen", function()
      return false
    end, false)
    define("IsCurrentMenu", function(menu, name)
      return menu ~= nil and menu.menuName == name
    end, false)
    define("IsDisabled", function(element)
      return element ~= nil and element.m_disabled == true
    end, false)
    define("PropertyIsTrue", function(element, controller, name)
      return element ~= nil and element[name] == true
    end, false)
    define("ColorSet", function(element, r, g, b, a)
      element:setRGB(r, g, b)
      if a ~= nil then
        element:setAlpha(a)
      end
    end, false)
  end

  function Lobby.pc_define_map_images()
    local helpers = {
      { name = "MapNameToMapImage", board = "codx_map_preview" },
      { name = "MapNameToMapLoadingImage", board = "codx_map_loading" },
    }
    for _, helper in ipairs(helpers) do
      local original = rawget(_G, helper.name)
      local marker = "CoDxBoard" .. helper.name
      if type(original) == "function" and rawget(_G, marker) ~= true then
        rawset(_G, helper.name, function(map, ...)
          local image = original(map, ...)
          if type(map) == "string" and map ~= "" and (image == nil or image == "" or image == "$black") then
            if string.len(map) <= 40 then
              return helper.board .. "_" .. string.lower(map)
            end
            return helper.board
          end
          return image
        end)
        rawset(_G, marker, true)
      end
    end
  end
end
