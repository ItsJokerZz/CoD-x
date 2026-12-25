do
  local Players = { version = -1, next_at = 0, every = 500 }
  Lobby.players = Players

  function Players.ask(text)
    local ok, value = pcall(engine.GetDLCBitForMapName, "codx:" .. text)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  function Players.in_lan()
    return Players.ask("lan") == 1
  end

  function Players.hosting()
    return Players.ask("lanhost") == 1
  end

  function Players.plain(text)
    if type(text) ~= "string" then
      return nil
    end
    text = string.gsub(text, "^%[[^%]]*%]", "")
    if text == "" then
      return nil
    end
    return text
  end

  function Players.controller()
    local ok, controller = pcall(engine.GetPrimaryController)
    return ok and controller or 0
  end

  function Players.clock()
    local ok, now = pcall(engine.milliseconds)
    return ok and type(now) == "number" and now or 0
  end

  function Players.register()
    if Players.registered then
      return
    end
    for _, getter in ipairs({ "GetSelfGamertag", "GetGamertagForController" }) do
      local get = engine[getter]
      if type(get) == "function" then
        local ok, name = pcall(get, Players.controller())
        name = ok and Players.plain(name) or nil
        if name ~= nil then
          Players.registered = Players.ask("me:" .. name) == 1
          return
        end
      end
    end
  end

  function Players.map()
    local ok, value = pcall(engine.DvarString, nil, "ui_mapname")
    if ok and type(value) == "string" and value ~= "" then
      return string.lower(value)
    end
    return ""
  end

  function Players.types()
    return type(enum) == "table" and type(enum.LobbyType) == "table" and enum.LobbyType or {}
  end

  function Players.clients()
    local modules = type(enum) == "table" and enum.LobbyModule or nil
    if type(modules) ~= "table" or type(engine.LobbyGetSessionClients) ~= "function" then
      return {}
    end
    local module = Players.hosting() and modules.LOBBY_MODULE_HOST or modules.LOBBY_MODULE_CLIENT
    local ok, data = pcall(engine.LobbyGetSessionClients, module, Players.types().LOBBY_TYPE_GAME)
    if not ok or type(data) ~= "table" or type(data.sessionClients) ~= "table" then
      return {}
    end
    return data.sessionClients
  end

  function Players.others()
    local list = {}
    for _, client in ipairs(Players.clients()) do
      if type(client) == "table" and client.isHost ~= true and client.isLocal ~= true then
        table.insert(list, client)
      end
    end
    return list
  end

  function Players.find(xuid, gamertag)
    local name = Players.plain(gamertag)
    for _, client in ipairs(Players.clients()) do
      if type(client) == "table" then
        local same = false
        if xuid ~= nil and client.xuid ~= nil then
          local ok, equal = pcall(function() return client.xuid == xuid end)
          same = ok and equal == true
        end
        if same or (name ~= nil and Players.plain(client.gamertag) == name) then
          return client
        end
      end
    end
    return nil
  end

  function Players.lacks_dlc(owned, map)
    local bits = rawget(cod, "BitUtility")
    if type(owned) ~= "number" or owned == 0 or type(bits) ~= "table" or type(bits.IsBitwiseAndNonZero) ~= "function" then
      return false
    end
    local found, bit = pcall(engine.GetDLCBitForMapName, map)
    if not found or type(bit) ~= "number" or bit == 0 then
      return false
    end
    local ok, has = pcall(bits.IsBitwiseAndNonZero, owned, bit)
    return ok and has == false
  end

  function Players.card(name, map, owned)
    local value = Players.ask("card:" .. map .. "|" .. name)
    if value ~= -2 then
      return value
    end
    if owned == nil then
      local client = Players.find(nil, name)
      owned = client ~= nil and client.dlcBits or nil
    end
    return Players.lacks_dlc(owned, map) and 2 or 0
  end

  function Players.stock_lacking(map)
    local count = 0
    for _, client in ipairs(Players.others()) do
      if Players.lacks_dlc(client.dlcBits, map) then
        count = count + 1
      end
    end
    return count
  end

  function Players.lacking(only_custom)
    local names = {}
    local map = Players.map()
    for _, client in ipairs(Players.others()) do
      local name = Players.plain(client.gamertag)
      local value = name ~= nil and Players.card(name, map, client.dlcBits) or 0
      if value >= 100 then
        table.insert(names, name .. " (" .. tostring(math.floor(value - 99.5)) .. "%)")
      elseif value == 1 or (value == 2 and not only_custom) then
        table.insert(names, name)
      end
    end
    return names
  end

  function Players.waiting()
    if not Players.hosting() then
      return {}
    end
    return Players.lacking(true)
  end

  function Players.refresh_map()
    local version = Players.ask("mapsversion")
    if version == Players.version then
      return
    end
    Players.version = version
    local model = engine.GetModel(engine.GetGlobalModel(), "MapVote.mapVoteMapNext")
    if model ~= nil and type(engine.ForceNotifyModelSubscriptions) == "function" then
      engine.ForceNotifyModelSubscriptions(model)
    end
  end

  local function step(name, call)
    if type(call) ~= "function" then
      return
    end
    local ok, problem = pcall(call)
    if not ok then
      warn_once("players " .. name .. tostring(problem), "lobby: " .. name .. " failed: " .. tostring(problem))
    end
  end

  function Players.tick()
    local now = Players.clock()
    if now < Players.next_at and Players.next_at - now <= Players.every then
      return
    end
    Players.next_at = now + Players.every
    step("own name", Players.register)
    step("name cards", Players.wrap_names)
    step("player menu", Players.wrap_menu)
    step("bans", Players.enforce_bans)
    step("promoting", Players.promote_later)
    step("map card", Players.refresh_map)
  end

  rawset(_G, "CoDxLobbyMaps", {
    ask = Players.ask,
    hosting = Players.hosting,
    stockLacking = Players.stock_lacking,
    waiting = Players.waiting,
  })
end
