do
  for index = 0, Lobby.info_chunks - 1 do
    engine.SetDvar("codx_srv" .. index, "")
  end
  engine.SetDvar("codx_srv_want", "")
  engine.SetDvar("codx_srv_detail", "")
  engine.SetDvar("codx_fav_cmd", "")
  engine.SetDvar("codx_srv_searching", "")

  if Lobby.install() then
    Lobby.wire_buttons()
  end

  local workshop_ready, workshop_error = pcall(Lobby.workshop.install)
  if not workshop_ready then
    warn("workshop: preparing the menu failed: " .. tostring(workshop_error))
  end

  Lobby.hide_buttons()

  local pc_loaded, pc_error = pcall(Lobby.pc_prepare)
  if not pc_loaded then
    warn("browser: preparing the PC server browser failed: " .. tostring(pc_error))
  end

  rawset(_G, "CoDxTick", Lobby.tick)
  rawset(_G, "CoDxLobby", true)
  flush()
  engine.SetDvar("codx_lobby_done", 1)
end
