function Game.return_mark()
  if engine.DvarString(nil, "codx_joined") ~= "1" then
    return
  end
  local map = engine.GetCurrentMap()
  if map == nil or map == "core_frontend" then
    return
  end
  local mode = engine.CurrentSessionMode()
  local want = nil
  if mode == Enum.eModes.MODE_MULTIPLAYER then
    want = "mp"
  elseif mode == Enum.eModes.MODE_ZOMBIES then
    want = "zm"
  end
  if want ~= nil and engine.DvarString(nil, "codx_return") ~= want then
    engine.SetDvar("codx_return", want)
  end
end

function Game.leave_credit()
  local left = engine.DvarString(nil, "codx_left") or ""
  if left == "" or left == "none" then
    return
  end
  engine.SetDvar("codx_left", "none")
  if left ~= "mp" or engine.DvarString(nil, "codx_ended") == "1" then
    return
  end
  local old = Game.read_stat(0, "LOSSES")
  if type(old) ~= "number" then
    warn("leave: the losses stat could not be read")
    return
  end
  Game.stat_set("losses", old + 1)
  engine.Exec(0, "saveStats " .. tostring(Enum.eModes.MODE_MULTIPLAYER))
end
