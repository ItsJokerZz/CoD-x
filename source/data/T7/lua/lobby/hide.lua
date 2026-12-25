do
  local mods_menu = Lobby.mods_menu

  local function add_quit(id, list)
    local data = rawget(_G, "LobbyData")
    local targets = type(data) == "table" and data.UITargets or nil
    if type(targets) ~= "table" or type(targets.UI_MODESELECT) ~= "table" or id ~= targets.UI_MODESELECT.id or type(list) ~= "table" then
      return
    end
    local button = type(cod.LobbyButtons.QUIT) == "table" and cod.LobbyButtons.QUIT or {}
    local custom_id = button.customId or "btnQuit"
    for _, entry in ipairs(list) do
      if type(entry) == "table" and entry.customId == custom_id then
        return
      end
    end
    if type(list[#list]) == "table" then
      list[#list].isLastButtonInGroup = true
    end
    table.insert(list, {
      optionDisplay = button.stringRef or "MENU_QUIT_CAPS",
      action = function(self, element, controller, param, menu)
        local open = rawget(_G, "CoDxOpenQuit")
        if type(open) == "function" then
          return open(self, element, controller, param, menu)
        end
      end,
      customId = custom_id,
      isLargeButton = false,
      isLastButtonInGroup = false,
      disabled = false,
      selected = false,
      isBreadcrumbNew = false,
      warning = false
    })
  end

  function Lobby.trim_buttons(controller, id, result, original)
    local merged, merge_err = pcall(Lobby.merge_public_match, controller, id, result, original)
    if not merged then
      warn_once("merge " .. tostring(merge_err), "lobby: merging the public match buttons failed: " .. tostring(merge_err))
    end
    local trimmed, trim_err = pcall(Lobby.remove_campaign_join, id, result)
    if not trimmed then
      warn_once("campaign join " .. tostring(trim_err), "lobby: removing Join Public Game from the campaign lobbies failed: " .. tostring(trim_err))
    end
    local board, board_err = pcall(Lobby.remove_custom_leaderboard, result)
    if not board then
      warn_once("custom leaderboard " .. tostring(board_err), "lobby: removing Lobby Leaderboards from the custom games lobby failed: " .. tostring(board_err))
    end
    local ok, err = pcall(Lobby.remove_buttons, result)
    if not ok then
      warn_once("hide " .. tostring(err), "lobby: removing buttons failed: " .. tostring(err))
    end
  end

  function Lobby.hide_buttons()
    local hidden, hide_err = pcall(Lobby.hide_outfit_store)
    if not hidden then
      warn_once("outfit store " .. tostring(hide_err), "lobby: removing the outfit store prompt failed: " .. tostring(hide_err))
    end
    local opened, open_err = pcall(Lobby.open_bundles)
    if not opened then
      warn_once("bundles " .. tostring(open_err), "lobby: opening the Black Market bundles failed: " .. tostring(open_err))
    end
    local menus = cod.LobbyMenus
    if type(menus) ~= "table" or type(menus.AddButtonsForTarget) ~= "function" then
      warn("lobby: the lobby button list was not found, Theater and Store stay")
      return
    end
    local original = menus.AddButtonsForTarget
    menus.AddButtonsForTarget = function(controller, id)
      local result = original(controller, id)
      if not mod_owns("LobbyMenus") then
        Lobby.trim_buttons(controller, id, result, original)
      end
      local kept, keep_err = pcall(Lobby.keep_browser, id, result)
      if not kept then
        warn_once("keep browser " .. tostring(keep_err), "lobby: adding the server browser failed: " .. tostring(keep_err))
      end
      local quit, quit_err = pcall(add_quit, id, result)
      if not quit then
        warn_once("quit " .. tostring(quit_err), "lobby: adding Quit to the main menu failed: " .. tostring(quit_err))
      end
      local mods, mods_err = pcall(mods_menu.add_button, id, result)
      if not mods then
        warn_once("mods " .. tostring(mods_err), "lobby: adding Mods to the main menu failed: " .. tostring(mods_err))
      end
      local workshop, workshop_err = pcall(Lobby.workshop.add_button, id, result)
      if not workshop then
        warn_once("workshop " .. tostring(workshop_err), "lobby: adding Workshop to the main menu failed: " .. tostring(workshop_err))
      end
      return result
    end
  end
end
