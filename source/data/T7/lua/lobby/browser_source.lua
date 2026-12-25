function Lobby.pc_install_source()
  sources.LobbyServer = {
    prepare = function(controller, list, filter)
      list.numElementsInList = list.vCount
      list.controller = controller
      list.serverBrowserRootModel = engine.CreateModel(engine.GetGlobalModel(), "serverBrowser")
      local count_model = engine.GetModel(list.serverBrowserRootModel, "serverListCount")
      list.serverCount = count_model ~= nil and engine.GetModelValue(count_model) or 0
      Lobby.pc_active_list = list
      list.servers = {}
      local servers_model = engine.CreateModel(list.serverBrowserRootModel, "servers")
      for slot = 1, list.numElementsInList do
        list.servers[slot] = {}
        list.servers[slot].root = engine.CreateModel(servers_model, "server_" .. slot)
        list.servers[slot].model = engine.CreateModel(list.servers[slot].root, "model")
      end
      list.updateModels = function(owner, offset)
        local info = Lobby.pc_info(offset)
        if info == nil then
          return nil
        end
        local model = owner.servers[offset % owner.numElementsInList + 1].model
        local function put(key, value)
          local child = engine.CreateModel(model, key)
          if child ~= nil then
            engine.SetModelValue(child, value)
          end
        end
        put("serverIndex", info.serverIndex)
        put("codxOdd", offset % 2 == 1)
        put("connectAddr", info.connectAddr)
        put("ping", info.ping)
        put("modName", info.modName)
        put("mapName", info.map)
        put("desc", info.desc)
        put("clientCount", info.playerCount)
        put("maxClients", info.maxPlayers)
        put("passwordProtected", info.password)
        put("secure", info.secure)
        put("name", info.name)
        put("gameType", info.gametype)
        put("dedicated", info.dedicated)
        put("ranked", info.ranked)
        put("hardcore", info.hardcore)
        put("zombies", info.zombies)
        put("campaign", info.campaign)
        put("botCount", info.botCount)
        put("rounds", info.rounds)
        return model
      end
      if list.serverListUpdateSubscription then
        list:removeSubscription(list.serverListUpdateSubscription)
      end
      local update_model = engine.CreateModel(list.serverBrowserRootModel, "serverListCount")
      list.serverListUpdateSubscription = list:subscribeToModel(update_model, function(model)
        pcall(function()
          list.serverCount = engine.GetModelValue(model) or 0
          list:updateDataSource(false, false)
        end)
      end, false)
    end,
    getCount = function(list)
      return list.serverCount or 0
    end,
    getItem = function(controller, list, index)
      local ok, result = pcall(list.updateModels, list, index - 1)
      if ok then
        return result
      end
      return nil
    end,
    cleanup = function(list)
      if Lobby.pc_active_list == list then
        Lobby.pc_active_list = nil
      end
      if list.serverListUpdateSubscription then
        list:removeSubscription(list.serverListUpdateSubscription)
        list.serverListUpdateSubscription = nil
      end
      list.serverBrowserRootModel = nil
    end,
  }
end

function Lobby.pc_install_tabs()
  local setup = rawget(_G, "ListHelper_SetupDataSource") or (rawget(_G, "DataSourceHelpers") and DataSourceHelpers.ListHelper_SetupDataSource)
  if type(setup) ~= "function" then
    return false
  end
  local types = Enum.SteamServerRequestType
  sources.ServerBrowserCategories = setup("ServerBrowserCategories", function(controller)
    local tabs = {}
    table.insert(tabs, { models = { tabIcon = cod.buttonStrings.shoulderl }, properties = { m_mouseDisabled = true } })
    table.insert(tabs, { models = { tabName = Engine.Localize("CODX_TAB_SERVERS"), serverType = types.STEAM_SERVER_REQUEST_TYPE_INTERNET } })
    table.insert(tabs, { models = { tabName = Engine.Localize("CODX_TAB_LAN"), serverType = types.STEAM_SERVER_REQUEST_TYPE_LAN } })
    table.insert(tabs, { models = { tabName = Engine.Localize("CODX_TAB_FAVORITES"), serverType = types.STEAM_SERVER_REQUEST_TYPE_FAVORITES } })
    table.insert(tabs, { models = { tabName = Engine.Localize("CODX_TAB_RECENT"), serverType = types.STEAM_SERVER_REQUEST_TYPE_HISTORY } })
    table.insert(tabs, { models = { tabIcon = cod.buttonStrings.shoulderr }, properties = { m_mouseDisabled = true } })
    return tabs
  end, true)
  return true
end

function Lobby.pc_refresh()
  local total = #state.rows
  Lobby.pc_set("serverListCount", total)
  Lobby.pc_set("serverListUpdatedCount", total * 2 + (state.searching and 1 or 0))
  if Lobby.pc_active_list ~= nil then
    Lobby.pc_active_list.serverCount = total
    pcall(function()
      Lobby.pc_active_list:updateDataSource(false, false)
    end)
  end
  pcall(Lobby.pc_update_favorite_label)
end

function Lobby.pc_fill(always)
  local changed = Lobby.read_rows()
  local count = engine.GetModel(engine.GetGlobalModel(), "serverBrowser.serverListCount")
  if always or changed or count == nil or engine.GetModelValue(count) ~= #state.rows then
    Lobby.pc_refresh()
  end
end

function Lobby.pc_apply_detail(address)
  local list = Lobby.pc_active_list
  local extra = state.details[address]
  if list == nil or list.servers == nil or extra == nil then
    return
  end
  for _, slot in ipairs(list.servers) do
    local child = engine.GetModel(slot.model, "connectAddr")
    if child ~= nil and engine.GetModelValue(child) == address then
      local desc = engine.CreateModel(slot.model, "desc")
      if desc ~= nil then
        engine.SetModelValue(desc, extra.description)
      end
      local mod = engine.CreateModel(slot.model, "modName")
      if mod ~= nil then
        engine.SetModelValue(mod, extra.mod)
      end
    end
  end
end
