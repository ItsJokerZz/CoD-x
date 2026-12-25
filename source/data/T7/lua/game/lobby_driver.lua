function Game.lobby_wanted()
  local cod = rawget(_G, "CoD")
  local frontend = engine.GetCurrentMap ~= nil and engine.GetCurrentMap() == "core_frontend"
  local wanted = frontend and rawget(_G, "CoDxLobby") == nil and type(cod) == "table" and type(cod.LobbyButtons) == "table"
  engine.SetDvar("codx_lobby_wanted", wanted and 1 or 0)
end

function Game.lobby_tick()
  local tick = rawget(_G, "CoDxTick")
  engine.SetDvar("codx_lobby_present", type(tick) == "function" and 1 or 0)
  engine.SetDvar("codx_graphics_present", type(rawget(_G, "CoDxGraphicsEnsure")) == "function" and 1 or 0)
  if type(tick) == "function" then
    local ok, err = pcall(tick)
    if not ok then
      warn("lobby tick failed: " .. tostring(err))
    end
  end
end

function Game.menus()
  if rawget(_G, "CoDxMenusMade") == nil then
    rawset(_G, "CoDxMenusMade", true)
    if (engine.DvarString(nil, "codx_menus_hidden") or "") == "" then
      engine.SetDvar("codx_menus_hidden", "")
    end
  end
  local wanted = engine.DvarString(nil, "codx_menus_hidden")
  if wanted ~= "0" and wanted ~= "1" then
    return
  end
  if wanted == rawget(_G, "CoDxMenusApplied") then
    return
  end
  rawset(_G, "CoDxMenusApplied", wanted)
  local root = engine.GetGlobalModel()
  pcall(function()
    engine.SetModelValue(engine.CreateModel(root, "lobbyRoot.hideMenusForGameStart"), wanted == "1")
  end)
  if wanted == "1" then
    pcall(function()
      engine.ForceNotifyModelSubscriptions(engine.CreateModel(root, "lobbyRoot.closePopups"))
    end)
  end
end
