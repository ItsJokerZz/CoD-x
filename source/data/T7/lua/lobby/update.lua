do
  local return_ticks = 0

  local main_screen = 1

  local return_targets = { mp = "MPLobbyMain", zm = "ZMLobbyOnline" }

  local function return_to_lobby()
    local want = engine.DvarString(nil, "codx_return")
    if type(want) ~= "string" or want == "" then
      return_ticks = 0
      return
    end
    return_ticks = return_ticks + 1
    local nav = engine.GetModelValue(engine.GetModel(engine.GetGlobalModel(), "lobbyRoot.lobbyNav"))
    if return_ticks > 300 or return_targets[want] == nil then
      engine.SetDvar("codx_return", "")
      return_ticks = 0
      return
    end
    if nav ~= main_screen or return_ticks < 6 then
      return
    end
    engine.SetDvar("codx_return", "")
    return_ticks = 0
    engine.LobbyVM_CallFunc("GoForward", { controller = 0, navToMenu = return_targets[want] })
  end

  function state.custom_lobby_target()
    for _key, target in pairs(Lobby.ui_targets()) do
      local name = type(target) == "table" and target.name or nil
      if type(name) == "string" and string.find(name, "^MPLobbyOnline") and string.find(name, "Custom") then
        return name
      end
    end
    return nil
  end

  function state.open_custom_lobby()
    if engine.DvarString(nil, "codx_custom_lobby") ~= "1" then
      return
    end
    engine.SetDvar("codx_custom_lobby", "2")
    local name = state.custom_lobby_target()
    if name == nil then
      warn("lobby: map asked for Custom Games, but no Multiplayer custom lobby target was found")
      return
    end
    engine.LobbyVM_CallFunc("GoForward", { controller = 0, navToMenu = name })
  end

  function Lobby.tick()
    flush()
    local custom_ok, custom_err = pcall(state.open_custom_lobby)
    if not custom_ok then
      warn_once("custom " .. tostring(custom_err), "lobby: opening Custom Games for map failed: " .. tostring(custom_err))
    end
    Lobby.refresh_globals()
    Lobby.complete_identity()
    pcall(Lobby.wrap_tabs)
    pcall(Lobby.wrap_barracks)
    pcall(state.wrap_black_market)
    pcall(state.wrap_lobby_menu)
    pcall(state.fix_open_lobby)
    pcall(state.release_flyout)
    pcall(state.patch_blackjack)
    pcall(state.patch_daily_challenge)
    pcall(state.patch_weapon_options)
    pcall(state.patch_identity_tiles)
    pcall(state.refresh_bundles)
    pcall(state.refresh_timers)
    pcall(state.patch_black_market)
    pcall(state.patch_contracts)
    pcall(state.wrap_cookbook)
    pcall(state.refresh_bribe)
    pcall(state.show_motd)
    pcall(Lobby.players.tick)
    if Lobby.buttons_lost() then
      Lobby.install()
      Lobby.wire_buttons()
    end
    local cac_watch = rawget(_G, "CoDxCacWatch")
    if type(cac_watch) == "function" then
      cac_watch()
    end
    local returned, return_err = pcall(return_to_lobby)
    if not returned then
      warn_once("return " .. tostring(return_err), "lobby: going back to the lobby failed: " .. tostring(return_err))
    end
    Lobby.pc_step()
  end

  function Lobby.pc_step()
    if state.pc ~= nil then
      local detail_ok, detail_err = pcall(function()
        local value = engine.DvarString(nil, "codx_srv_detail")
        if type(value) == "string" and value ~= state.detail_raw then
          state.detail_raw = value
          local address, description, mod = string.match(value, "^(.-)\t(.-)\t(.*)$")
          if address ~= nil then
            state.detail = { address = address, description = description, mod = mod }
            state.details[address] = { description = description, mod = mod }
            Lobby.pc_apply_detail(address)
          end
        end
      end)
      if not detail_ok then
        warn_once("detail " .. tostring(detail_err), "browser: the server details failed: " .. tostring(detail_err))
      end
      local searching_flag = engine.DvarString(nil, "codx_srv_searching") == "1"
      if searching_flag ~= state.searching then
        state.searching = searching_flag
        state.searching_changed = true
      end
    else
      return
    end
    local ok, err = pcall(function()
      local changed = Lobby.read_rows()
      if changed or state.searching_changed then
        state.searching_changed = false
        Lobby.pc_refresh()
      end
    end)
    if not ok then
      warn_once("tick " .. tostring(err), "browser: update failed: " .. tostring(err))
    end
  end
end
