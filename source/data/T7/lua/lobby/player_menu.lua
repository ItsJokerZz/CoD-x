do
  local Players = Lobby.players
  local safe_maps = { mp = "mp_sector", zm = "zm_zod" }
  local promote_delay = 3000
  local kick_every = 3000

  local function lobby_kind(xuid)
    local types = Players.types()
    if xuid == nil or type(engine.LobbyIsPlayerInLobby) ~= "function" then
      return nil
    end
    for _, kind in ipairs({ types.LOBBY_TYPE_GAME, types.LOBBY_TYPE_PRIVATE }) do
      local ok, inside = pcall(engine.LobbyIsPlayerInLobby, kind, xuid)
      if ok and inside then
        return kind
      end
    end
    return nil
  end

  local function close(menu, controller)
    if menu ~= nil then
      pcall(function() menu:goBack(controller) end)
    end
  end

  local function kick(controller, kind, xuid)
    local reasons = enum ~= nil and enum.LobbyDisconnectClient or {}
    return pcall(engine.LobbyDisconnectClient, controller, kind, xuid, reasons.LOBBY_DISCONNECT_CLIENT_KICK)
  end

  local function hand_over(param)
    local client = Players.find(param.xuid, param.gamertag)
    local id = client ~= nil and client.xuidstr or nil
    local done = false
    if type(id) == "string" and id ~= "" then
      done = Players.ask(string.format("promote:%d|%d|%s", tonumber(param.controller) or 0, tonumber(param.kind) or 1, id)) == 1
    end
    if done then
      note("lobby: making " .. tostring(param.gamertag) .. " the host")
    else
      warn("lobby: " .. tostring(param.gamertag) .. " could not be made the host")
    end
  end

  local function promote(self, element, controller, param, menu)
    close(menu, controller)
    if #Players.lacking(false) == 0 then
      hand_over(param)
      return
    end
    local current = Players.map()
    local map = safe_maps[string.sub(current, 1, 2)] or safe_maps.zm
    local set_map = rawget(_G, "SetMap")
    if current == map or type(set_map) ~= "function" then
      hand_over(param)
      return
    end
    if pcall(set_map, param.controller or 0, map) then
      note("lobby: not everyone has " .. current .. ", switching to " .. map .. " before " .. tostring(param.gamertag) .. " becomes the host")
      Players.promoting = { param = param, at = Players.clock() + promote_delay }
    end
  end

  function Players.promote_later()
    local waiting = Players.promoting
    if waiting == nil or Players.clock() < waiting.at then
      return
    end
    Players.promoting = nil
    if Players.hosting() then
      hand_over(waiting.param)
    end
  end

  local function kick_action(self, element, controller, param, menu)
    kick(param.controller, param.kind, param.xuid)
    close(menu, controller)
  end

  local function ban_action(self, element, controller, param, menu)
    local client = Players.find(param.xuid, param.gamertag)
    local id = client ~= nil and client.xuidstr or ""
    Players.ask("ban:" .. tostring(id) .. "|" .. (Players.plain(param.gamertag) or ""))
    kick(param.controller, param.kind, param.xuid)
    note("lobby: banned " .. tostring(param.gamertag) .. " until this lobby closes")
    close(menu, controller)
  end

  local function options(controller)
    local list = {}
    local root = engine.GetModelForController(controller)
    local function value(name)
      local model = engine.CreateModel(root, name)
      return model ~= nil and engine.GetModelValue(model) or nil
    end
    local xuid = value("Social.selectedFriendXUID")
    local gamertag = value("Social.selectedFriendGamertag")
    local kind = lobby_kind(xuid)
    local known, own = pcall(engine.GetXUID64, controller)
    if xuid == nil or kind == nil or (known and own == xuid) then
      return list
    end
    local param = { controller = controller, xuid = xuid, gamertag = gamertag, kind = kind }
    local function add(text, action, last, disabled)
      table.insert(list, {
        models = { displayText = text },
        properties = { disabled = disabled == true, action = action, actionParam = param, isLastButtonInGroup = last == true },
      })
    end
    if Players.hosting() then
      local client = Players.find(xuid, gamertag)
      local id = client ~= nil and client.xuidstr or ""
      local able = type(id) == "string" and id ~= "" and Players.ask("canhost:" .. id) == 1
      add(CoDxText("CODX_LOBBY_PROMOTE"), promote, false, not able)
      add(CoDxText("CODX_LOBBY_KICK"), kick_action)
      add(CoDxText("CODX_LOBBY_BAN"), ban_action, true)
    end
    local ok, muted = pcall(engine.IsPlayerMuted, controller, kind, xuid)
    if ok and muted then
      add(CoDxText("MENU_UNMUTE_PLAYER"), rawget(_G, "UnMutePlayer"), true)
    else
      add(CoDxText("MENU_MUTE_PLAYER"), rawget(_G, "MutePlayer"), true)
    end
    return list
  end

  local function safe_options(controller)
    local ok, list = pcall(options, controller)
    if ok then
      return list
    end
    warn_once("player menu " .. tostring(list), "lobby: the player menu failed: " .. tostring(list))
    return {}
  end

  local function wrap_buttons()
    local setup = rawget(_G, "ListHelper_SetupDataSource")
    local original = rawget(sources, "SocialPlayerDetailsButtons")
    if type(setup) ~= "function" or type(original) ~= "table" or rawget(original, "codxLobby") ~= nil then
      return
    end
    local made, ours = pcall(setup, "SocialPlayerDetailsButtons", safe_options, nil, nil, nil, original.getSpacerAfterRow)
    if not made or type(ours) ~= "table" then
      return
    end
    rawset(sources, "SocialPlayerDetailsButtons", setmetatable({ codxLobby = true }, {
      __index = function(_, key)
        if Players.in_lan() then
          return ours[key]
        end
        return original[key]
      end,
    }))
  end

  local function wrap_profile()
    local original = rawget(_G, "OpenPlatformProfile")
    if type(original) ~= "function" or original == Players.open_profile then
      return
    end
    Players.open_profile = function(self, element, controller, param, menu, ...)
      local open = rawget(_G, "OpenOverlay")
      if type(param) ~= "table" and type(open) == "function" and Players.in_lan() then
        local ok, problem = pcall(open, self, "Social_PlayerDetailsPopup", controller, "", "")
        if not ok then
          warn("lobby: the player menu did not open: " .. tostring(problem))
        end
        return
      end
      return original(self, element, controller, param, menu, ...)
    end
    rawset(_G, "OpenPlatformProfile", Players.open_profile)
  end

  function Players.wrap_menu()
    wrap_buttons()
    wrap_profile()
  end

  function Players.enforce_bans()
    if not Players.hosting() then
      return
    end
    Players.kicked = Players.kicked or {}
    local now = Players.clock()
    for _, client in ipairs(Players.others()) do
      local id = type(client.xuidstr) == "string" and client.xuidstr or ""
      local key = id .. "|" .. (Players.plain(client.gamertag) or "")
      if client.xuid ~= nil and Players.ask("banned:" .. key) == 1 and now - (Players.kicked[key] or -10 * kick_every) > kick_every then
        Players.kicked[key] = now
        kick(Players.controller(), lobby_kind(client.xuid) or Players.types().LOBBY_TYPE_GAME, client.xuid)
      end
    end
  end
end
