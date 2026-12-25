do
  local zm = Lobby.zm

  local record_menu_wrapped = {}
  local compare_switched = false

  function Lobby.switch_off_compare()
    if compare_switched then
      return
    end
    local condition = rawget(_G, "EnableCombatRecordCompare")
    local action = rawget(_G, "CombatRecordCompareAgainstLocalPlayer")
    if type(condition) ~= "function" and type(action) ~= "function" then
      return
    end
    compare_switched = true
    if type(condition) == "function" then
      rawset(_G, "EnableCombatRecordCompare", function()
        return false
      end)
    end
    if type(action) == "function" then
      rawset(_G, "CombatRecordCompareAgainstLocalPlayer", function() end)
    end
  end

  function Lobby.drop_compare_label()
    local class = cod.Menu
    if type(class) ~= "table" or class.codxCompareLabel == true or type(class.SetButtonLabel) ~= "function" then
      return
    end
    class.codxCompareLabel = true
    local label = class.SetButtonLabel
    class.SetButtonLabel = function(...)
      for index = 1, select("#", ...) do
        local value = select(index, ...)
        if type(value) == "string" then
          local upper = string.upper(value)
          if string.find(upper, "COMPARE", 1, true) ~= nil and string.find(upper, "PLAYER", 1, true) ~= nil then
            return
          end
        end
      end
      return label(...)
    end
  end

  local function hide_compare_children(menu, name)
    local listed, err = pcall(function()
      for key, child in pairs(menu) do
        if type(key) == "string" and string.find(string.lower(key), "compare", 1, true) ~= nil then
          pcall(function()
            child:setAlpha(0)
          end)
          pcall(function()
            child:makeNotFocusable()
          end)
        end
      end
    end)
    if not listed then
      warn_once("record compare list " .. name, "barracks: the elements of " .. name .. " cannot be listed: " .. tostring(err))
    end
  end

  local function add_zm_record_stat(menu, controller, class_name, column, rows, label, text)
    local class = cod[class_name]
    if type(class) ~= "table" or type(class.new) ~= "function" then
      return
    end
    local widget = class.new(menu, controller)
    widget:setLeftRight(true, false, column[1] + zm.record_shift, column[2] + zm.record_shift)
    widget:setTopBottom(true, false, rows[1], rows[2])
    widget.StatLabel:setText(label)
    widget.StatValue:setText(text)
    menu:addElement(widget)
  end

  local function add_zm_record_stats(menu, controller)
    for _, span in ipairs(zm.record_lines) do
      local line = Lobby.new_card_image("uie_t7_menu_cac_tabline", 0.33)
      line:setLeftRight(true, false, span[1] + zm.record_shift, span[2] + zm.record_shift)
      line:setTopBottom(true, false, zm.record_line_rows[1], zm.record_line_rows[2])
      menu:addElement(line)
    end
    for _, left in ipairs(zm.record_dividers) do
      local divider = Lobby.new_card_image("uie_t7_menu_frontend_featuredemblemline", 0.5)
      divider:setLeftRight(true, false, left + zm.record_shift, left + zm.record_shift + 2.0)
      divider:setTopBottom(true, false, zm.record_divider_rows[1], zm.record_divider_rows[2])
      menu:addElement(divider)
    end
    local kills = Lobby.record_number(controller, "KILLS")
    local headshots = Lobby.record_number(controller, "HEADSHOTS")
    local seconds = Lobby.record_number(controller, "TIME_PLAYED_TOTAL")
    local share = kills > 0 and headshots / kills * 100 or 0
    local rate = seconds > 0 and kills / (seconds / 60) or 0
    local columns = zm.record_columns
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStat", columns[1], zm.record_big, CoDxText("ZMUI_DOWNS_CAPS"), Lobby.record_text(controller, "downs"))
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStat", columns[2], zm.record_big, CoDxText("ZMUI_REVIVES_CAPS"), Lobby.record_text(controller, "revives"))
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStat", columns[3], zm.record_big, string.upper(engine.Localize("MENU_DEATHS_CAPS")), Lobby.record_text(controller, "deaths"))
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStatSmall", columns[1], zm.record_small, CoDxText("CODX_BARRACKS_HEADSHOT_PERCENT_CAPS"), string.format("%.1f%%", share))
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStatSmall", columns[2], zm.record_small, CoDxText("CODX_BARRACKS_KILLS_PER_MIN_CAPS"), string.format("%.2f", rate))
    add_zm_record_stat(menu, controller, "CombatRecordSummaryStatSmall", columns[3], zm.record_small, string.upper(engine.Localize("MENU_LB_GAMES_PLAYED")), Lobby.games_played(controller))
  end

  function Lobby.wrap_record_menu(name)
    local original = lui.createMenu[name]
    if type(original) ~= "function" or record_menu_wrapped[name] == original or mod_owns(name) then
      return
    end
    local wrapped = function(...)
      local menu = original(...)
      if name == "CombatRecordMP" then
        local ok, err = pcall(function()
          local bar = menu.FETabBar
          if bar ~= nil then
            bar:setAlpha(0)
          end
        end)
        if not ok then
          warn_once("record menu " .. tostring(err), "barracks: hiding the combat record tab bar failed: " .. tostring(err))
        end
      end
      if name == "CombatRecordZM" then
        local added, add_err = pcall(add_zm_record_stats, menu, select(1, ...))
        if not added then
          warn_once("record zm " .. tostring(add_err), "barracks: adding stats to the Zombies combat record failed: " .. tostring(add_err))
        end
      end
      pcall(hide_compare_children, menu, name)
      return menu
    end
    record_menu_wrapped[name] = wrapped
    lui.createMenu[name] = wrapped
  end

  local function add_record_stat(panel, menu, controller, class_name, column, rows, label, text)
    local class = cod[class_name]
    if type(class) ~= "table" or type(class.new) ~= "function" then
      return
    end
    local widget = class.new(menu, controller)
    widget:setLeftRight(true, false, column[1] + Lobby.record_shift, column[2] + Lobby.record_shift)
    widget:setTopBottom(true, false, rows[1], rows[2])
    widget.StatLabel:setText(label)
    widget.StatValue:setText(text)
    panel:addElement(widget)
  end

  local function add_record_separators(panel)
    for _, span in ipairs(Lobby.record_lines) do
      local line = Lobby.new_card_image("uie_t7_menu_cac_tabline", 0.25)
      line:setLeftRight(true, false, span[1] + Lobby.record_shift, span[2] + Lobby.record_shift)
      line:setTopBottom(false, true, -441.0, -435.0)
      panel:addElement(line)
    end
    for _, left in ipairs(Lobby.record_dividers) do
      local divider = Lobby.new_card_image("uie_t7_menu_frontend_featuredemblemline", 0.35)
      divider:setLeftRight(true, false, left + Lobby.record_shift, left + Lobby.record_shift + 2.0)
      divider:setTopBottom(true, false, Lobby.record_divider_rows[1], Lobby.record_divider_rows[2])
      panel:addElement(divider)
    end
  end

  local function add_record_stats(panel, menu, controller)
    local separated, separate_err = pcall(add_record_separators, panel)
    if not separated then
      warn_once("record separators " .. tostring(separate_err), "barracks: adding the combat record separators failed: " .. tostring(separate_err))
    end
    local kills = Lobby.record_number(controller, "KILLS")
    local headshots = Lobby.record_number(controller, "HEADSHOTS")
    local seconds = Lobby.record_number(controller, "TIME_PLAYED_TOTAL")
    local share = kills > 0 and headshots / kills * 100 or 0
    local rate = seconds > 0 and kills / (seconds / 60) or 0
    local games = string.upper(engine.Localize("MENU_LB_GAMES_PLAYED"))
    local played = Lobby.games_played(controller)
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStat", Lobby.record_columns[1], Lobby.record_big, string.upper(engine.Localize("MENU_DEATHS_CAPS")), Lobby.record_text(controller, "deaths"))
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStat", Lobby.record_columns[2], Lobby.record_big, string.upper(engine.Localize("MENU_HEADSHOTS_CAPS")), Lobby.record_text(controller, "headshots"))
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStat", Lobby.record_columns[3], Lobby.record_big, CoDxText("CODX_BARRACKS_LOSSES_CAPS"), Lobby.record_text(controller, "losses"))
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStatSmall", Lobby.record_columns[1], Lobby.record_small, CoDxText("CODX_BARRACKS_HEADSHOT_PERCENT_CAPS"), string.format("%.1f%%", share))
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStatSmall", Lobby.record_columns[2], Lobby.record_small, CoDxText("CODX_BARRACKS_KILLS_PER_MIN_CAPS"), string.format("%.2f", rate))
    add_record_stat(panel, menu, controller, "CombatRecordSummaryStatSmall", Lobby.record_columns[3], Lobby.record_small, games, played)
  end

  function Lobby.wrap_record_panel(class_name)
    local class = cod[class_name]
    if type(class) ~= "table" or type(class.new) ~= "function" or class.codxWrapped == true or mod_owns(class_name) then
      return
    end
    class.codxWrapped = true
    local original = class.new
    class.new = function(menu, controller)
      local panel = original(menu, controller)
      local ok, err = pcall(add_record_stats, panel, menu, controller)
      if not ok then
        warn_once("record " .. class_name .. tostring(err), "barracks: adding stats to " .. class_name .. " failed: " .. tostring(err))
      end
      return panel
    end
  end
end
