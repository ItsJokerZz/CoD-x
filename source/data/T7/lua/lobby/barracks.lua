do
  local barracks_menus = { "BarracksMP", "BarracksZM" }
  local barracks_neighbors = { "CombatRecordButton", "MedalsButton", "PrestigeButton" }
  Lobby.record_shift = 381.0
  Lobby.record_columns = { { 394.0, 499.17 }, { 510.17, 624.83 }, { 630.83, 754.5 } }
  Lobby.record_lines = { { 394.0, 501.17 }, { 514.92, 622.08 }, { 639.92, 747.08 } }
  Lobby.record_dividers = { 507.17, 629.83 }
  Lobby.record_divider_rows = { 33.0, 179.0 }
  Lobby.record_big = { 48.0, 94.0 }
  Lobby.record_small = { 123.0, 159.0 }
  local barracks_wrapped = {}
  local card_left = -548.5
  local card_right = 548.0
  local card_columns = { { 727.58, 847.25 }, { 889.33, 1009.0 } }
  local card_rows = { { 48.5, 109.5 }, { 162.5, 223.5 } }
  local card_old_right = 158.5
  local card_centered = {
    { "Emblem", -298.0, -170.0 },
    { "RankNameBackground", -330.5, -136.0 },
    { "RankBackground", -330.5, -136.0 },
    { "RankName", -330.5, -136.0 },
    { "Rank", -307.0, -161.0 },
    { "StartMenuframenoBG00", -333.0, -134.0 },
    { "PrestigeMasterTierWidget", -330.5, -136.0 }
  }
  local card_lines = {
    { "Image0", 362.0, 242.33 },
    { "Image1", 526.0, 406.33 },
    { "Image2", 687.5, 567.83 }
  }
  local card_new_lines = { { 847.25, 727.58 }, { 1009.0, 889.33 } }
  local card_new_dividers = { 705.54, 867.29 }
  local card_divider_rows = { 48.5, 217.0 }
  local card_time_columns = { 886.5, 1086.5 }
  local card_time_rows = { 271.5, 291.5 }
  local zm = {}
  Lobby.zm = zm
  zm.card = { -548.5, 158.5, 110.5, 647.5 }
  zm.frame_rows = { 164.5, 226.5 }
  zm.record_shift = 378.0
  zm.record_columns = { { 448.0, 571.67 }, { 565.17, 688.83 }, { 701.33, 825.0 } }
  zm.record_big = { 152.0, 198.0 }
  zm.record_small = { 217.0, 253.0 }
  zm.record_lines = { { 458.0, 549.17 }, { 566.0, 688.17 }, { 701.83, 822.0 } }
  zm.record_line_rows = { 204.0, 208.0 }
  zm.record_dividers = { 556.17, 694.17 }
  zm.record_divider_rows = { 131.0, 277.0 }
  zm.band_columns = { { 43.4, 163.4 }, { 210.1, 330.1 }, { 376.9, 496.9 }, { 543.6, 663.6 } }
  zm.band_rows = { { 300.0, 361.0 }, { 410.0, 471.0 } }
  zm.band_dividers = { 186.75, 353.5, 520.25 }
  zm.band_top_line = { 20.0, 687.0, 272.0, 280.0 }
  zm.band_line_rows = { 385.0, 393.0 }
  zm.stock_line_rows = { 130.0, 138.0 }
  zm.time = { 485.5, 685.5, 510.5, 530.5 }
  zm.subtitle = { 5.0, 361.0, 506.0, 532.0 }

  local function hide_leaderboards(menu)
    local button = menu.LeaderboardsButton
    if button == nil then
      return
    end
    button:setAlpha(0)
    pcall(function()
      button:setLeftRight(true, false, -5000, -4900)
    end)
    pcall(function()
      button:makeNotFocusable()
    end)
    local own = type(button.navigation) == "table" and button.navigation or {}
    for _, name in ipairs(barracks_neighbors) do
      local sibling = menu[name]
      local links = sibling ~= nil and sibling.navigation or nil
      if type(links) == "table" then
        for direction, target in pairs(links) do
          if target == button then
            if direction == "up" then
              links[direction] = own.left
            else
              links[direction] = nil
            end
          end
        end
      end
    end
  end

  function Lobby.record_number(controller, name)
    local ok, value = pcall(function()
      return cod.GetPlayerStats(controller).PlayerStatsList[name].StatValue:get()
    end)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  function Lobby.record_text(controller, name)
    local read = rawget(_G, "CombatRecordGetStat")
    if type(read) ~= "function" then
      return tostring(Lobby.record_number(controller, string.upper(name)))
    end
    local ok, text = pcall(read, controller, "playerstatslist." .. name, "0")
    if ok and text ~= nil and text ~= "" then
      return tostring(text)
    end
    return tostring(Lobby.record_number(controller, string.upper(name)))
  end

  function Lobby.games_played(controller)
    local total = Lobby.record_number(controller, "TOTAL_GAMES_PLAYED")
    local sum = Lobby.record_number(controller, "WINS") + Lobby.record_number(controller, "LOSSES")
    return tostring(math.floor(math.max(total, sum)))
  end

  local function add_card_stat(button, menu, controller, column, rows, label, text)
    local class = cod.StartMenu_Barracks_Stat
    if type(class) ~= "table" or type(class.new) ~= "function" then
      return
    end
    local widget = class.new(menu, controller)
    widget:setLeftRight(true, false, column[1], column[2])
    widget:setTopBottom(true, false, rows[1], rows[2])
    widget.Value:setText(label)
    widget.Title:setText(text)
    button:addElement(widget)
  end

  function Lobby.new_card_image(name, alpha)
    local image = lui.UIImage.new()
    image:setAlpha(alpha)
    local register = rawget(_G, "RegisterImage")
    if type(register) == "function" then
      image:setImage(register(name))
    end
    image:setMaterial(lui.UIImage.GetCachedMaterial("ui_add"))
    return image
  end

  local function add_card_separators(button)
    for _, span in ipairs(card_new_lines) do
      local line = Lobby.new_card_image("uie_t7_menu_cac_tabline", 0.25)
      line:setLeftRight(true, false, span[1], span[2])
      line:setTopBottom(false, true, -168.0, -160.0)
      button:addElement(line)
    end
    for _, left in ipairs(card_new_dividers) do
      local divider = Lobby.new_card_image("uie_t7_menu_frontend_featuredemblemline", 0.35)
      divider:setLeftRight(true, false, left, left + 2.0)
      divider:setTopBottom(true, false, card_divider_rows[1], card_divider_rows[2])
      button:addElement(divider)
    end
  end

  local function widen_record_card(menu, controller)
    local button = menu.CombatRecordButton
    if button == nil then
      return
    end
    button:setLeftRight(false, false, card_left, card_right)
    local shift = (card_left + card_right) / 2 - (card_left + card_old_right) / 2
    for _, entry in ipairs(card_centered) do
      local child = button[entry[1]]
      if child ~= nil then
        child:setLeftRight(false, false, entry[2] - shift, entry[3] - shift)
      end
    end
    for _, entry in ipairs(card_lines) do
      local child = button[entry[1]]
      if child ~= nil then
        child:setLeftRight(true, false, entry[2], entry[3])
      end
    end
    local played = button.time
    if played ~= nil then
      played:setLeftRight(true, false, card_time_columns[1], card_time_columns[2])
      played:setTopBottom(true, false, card_time_rows[1], card_time_rows[2])
    end
    local separated, separate_err = pcall(add_card_separators, button)
    if not separated then
      warn_once("barracks separators " .. tostring(separate_err), "barracks: adding the card separators failed: " .. tostring(separate_err))
    end
    add_card_stat(button, menu, controller, card_columns[1], card_rows[1], string.upper(engine.Localize("MENU_DEATHS_CAPS")), Lobby.record_text(controller, "deaths"))
    add_card_stat(button, menu, controller, card_columns[2], card_rows[1], string.upper(engine.Localize("MENU_HEADSHOTS_CAPS")), Lobby.record_text(controller, "headshots"))
    add_card_stat(button, menu, controller, card_columns[1], card_rows[2], CoDxText("CODX_BARRACKS_LOSSES_CAPS"), Lobby.record_text(controller, "losses"))
    add_card_stat(button, menu, controller, card_columns[2], card_rows[2], string.upper(engine.Localize("MENU_LB_GAMES_PLAYED")), Lobby.games_played(controller))
  end

  local function per_game(controller, name)
    local games = tonumber(Lobby.games_played(controller)) or 0
    if games <= 0 then
      return "0.00"
    end
    return string.format("%.2f", Lobby.record_number(controller, name) / games)
  end

  local function add_zm_band_lines(button)
    local top = Lobby.new_card_image("uie_t7_menu_cac_tabline", 0.25)
    top:setLeftRight(true, false, zm.band_top_line[1], zm.band_top_line[2])
    top:setTopBottom(true, false, zm.band_top_line[3], zm.band_top_line[4])
    button:addElement(top)
    for _, column in ipairs(zm.band_columns) do
      local line = Lobby.new_card_image("uie_t7_menu_cac_tabline", 0.25)
      line:setLeftRight(true, false, column[1], column[2])
      line:setTopBottom(true, false, zm.band_line_rows[1], zm.band_line_rows[2])
      button:addElement(line)
    end
    for _, left in ipairs(zm.band_dividers) do
      local divider = Lobby.new_card_image("uie_t7_menu_frontend_featuredemblemline", 0.35)
      divider:setLeftRight(true, false, left, left + 2.0)
      divider:setTopBottom(true, false, zm.band_rows[1][1], zm.band_rows[2][2])
      button:addElement(divider)
    end
  end

  local function tall_zombies_card(menu, controller)
    local button = menu.CombatRecordButton
    if button == nil then
      return
    end
    button:setLeftRight(false, false, zm.card[1], zm.card[2])
    button:setTopBottom(true, false, zm.card[3], zm.card[4])
    for _, entry in ipairs(card_lines) do
      local child = button[entry[1]]
      if child ~= nil then
        child:setTopBottom(true, false, zm.stock_line_rows[1], zm.stock_line_rows[2])
      end
    end
    local played = button.time
    if played ~= nil then
      played:setLeftRight(true, false, zm.time[1], zm.time[2])
      played:setTopBottom(true, false, zm.time[3], zm.time[4])
    end
    local subtitle = button.StartMenuIdentitySubTitle0
    if subtitle ~= nil then
      subtitle:setLeftRight(true, false, zm.subtitle[1], zm.subtitle[2])
      subtitle:setTopBottom(true, false, zm.subtitle[3], zm.subtitle[4])
    end
    local frame = button.StartMenuframenoBG00
    if frame ~= nil then
      frame:setTopBottom(true, false, zm.frame_rows[1], zm.frame_rows[2])
    end
    local lined, line_err = pcall(add_zm_band_lines, button)
    if not lined then
      warn_once("barracks zm lines " .. tostring(line_err), "barracks: adding the Zombies card lines failed: " .. tostring(line_err))
    end
    local kills = Lobby.record_number(controller, "KILLS")
    local headshots = Lobby.record_number(controller, "HEADSHOTS")
    local seconds = Lobby.record_number(controller, "TIME_PLAYED_TOTAL")
    local share = kills > 0 and headshots / kills * 100 or 0
    local rate = seconds > 0 and kills / (seconds / 60) or 0
    local first = zm.band_rows[1]
    local second = zm.band_rows[2]
    add_card_stat(button, menu, controller, zm.band_columns[1], first, CoDxText("ZMUI_DOWNS_CAPS"), Lobby.record_text(controller, "downs"))
    add_card_stat(button, menu, controller, zm.band_columns[2], first, CoDxText("ZMUI_REVIVES_CAPS"), Lobby.record_text(controller, "revives"))
    add_card_stat(button, menu, controller, zm.band_columns[3], first, string.upper(engine.Localize("MENU_DEATHS_CAPS")), Lobby.record_text(controller, "deaths"))
    add_card_stat(button, menu, controller, zm.band_columns[4], first, string.upper(engine.Localize("MENU_LB_GAMES_PLAYED")), Lobby.games_played(controller))
    add_card_stat(button, menu, controller, zm.band_columns[1], second, CoDxText("CODX_BARRACKS_HEADSHOT_PERCENT_CAPS"), string.format("%.1f%%", share))
    add_card_stat(button, menu, controller, zm.band_columns[2], second, CoDxText("CODX_BARRACKS_KILLS_PER_MIN_CAPS"), string.format("%.2f", rate))
    add_card_stat(button, menu, controller, zm.band_columns[3], second, CoDxText("MENU_KILLS_PER_GAME_CAPS"), per_game(controller, "KILLS"))
    add_card_stat(button, menu, controller, zm.band_columns[4], second, CoDxText("CODX_BARRACKS_DOWNS_PER_GAME_CAPS"), per_game(controller, "DOWNS"))
  end

  local function wrap_barracks_menu(name)
    local original = lui.createMenu[name]
    if type(original) ~= "function" or barracks_wrapped[name] == original or mod_owns(name) then
      return
    end
    local wrapped = function(...)
      local controller = select(1, ...)
      local menu = original(...)
      local ok, failure = pcall(hide_leaderboards, menu)
      if not ok then
        warn_once("barracks " .. name .. tostring(failure), "barracks: hiding the Leaderboards tile of " .. name .. " failed: " .. tostring(failure))
      end
      if name == "BarracksZM" then
        pcall(function()
          local record = menu.CombatRecordButton
          local prestige = menu.PrestigeButton
          if record ~= nil and prestige ~= nil then
            record.navigation = record.navigation or {}
            prestige.navigation = prestige.navigation or {}
            record.navigation.right = prestige
            record.navigation.down = prestige
            prestige.navigation.left = record
            prestige.navigation.up = record
          end
        end)
        local tall, tall_err = pcall(tall_zombies_card, menu, controller)
        if not tall then
          warn_once("barracks zm card " .. tostring(tall_err), "barracks: the tall Zombies combat record card failed: " .. tostring(tall_err))
        end
      end
      if name == "BarracksMP" then
        local widened, widen_err = pcall(widen_record_card, menu, controller)
        if not widened then
          warn_once("barracks card " .. tostring(widen_err), "barracks: widening the combat record card failed: " .. tostring(widen_err))
        end
      end
      return menu
    end
    barracks_wrapped[name] = wrapped
    lui.createMenu[name] = wrapped
  end

  function Lobby.wrap_barracks()
    for _, name in ipairs(barracks_menus) do
      wrap_barracks_menu(name)
    end
    Lobby.wrap_record_panel("CombatRecordPublicMatchPanel")
    for _, name in ipairs({ "CombatRecordMP", "CombatRecordZM", "CombatRecordCP" }) do
      Lobby.wrap_record_menu(name)
    end
    Lobby.switch_off_compare()
    Lobby.drop_compare_label()
  end
end
