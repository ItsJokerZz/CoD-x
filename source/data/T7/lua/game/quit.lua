do
  local function quit_open(self, element, controller, param, menu)
    local cod = rawget(_G, "CoD")
    local utility = type(cod) == "table" and cod.OverlayUtility or nil
    if type(utility) ~= "table" or type(utility.CreateOverlay) ~= "function" then
      warn("quit: the quit popup could not be opened")
      return
    end
    utility.CreateOverlay(controller, self or menu, "QuitPCGamePopup")
  end

  local function quit_back(menu, controller)
    local go_back = rawget(_G, "GoBack")
    if type(go_back) == "function" and menu ~= nil then
      pcall(go_back, menu, controller)
    end
  end

  local function quit_choices()
    return {
      {
        models = { displayText = engine.Localize("MENU_NO") },
        properties = {
          action = function(self, element, controller, param, menu)
            quit_back(menu, controller)
          end
        }
      },
      {
        models = { displayText = engine.Localize("MENU_YES") },
        properties = {
          action = function(self, element, controller, param, menu)
            engine.SetDvar("codx_quit", 1)
            quit_back(menu, controller)
          end
        }
      }
    }
  end

  function Game.quit_popup_install()
    rawset(_G, "CoDxOpenQuit", quit_open)
    local cod = rawget(_G, "CoD")
    local helpers = rawget(_G, "DataSourceHelpers")
    local sources = rawget(_G, "DataSources")
    local utility = type(cod) == "table" and cod.OverlayUtility or nil
    local overlays = type(utility) == "table" and utility.Overlays or nil
    local popup = type(overlays) == "table" and overlays.QuitPCGamePopup or nil
    if type(popup) ~= "table" or popup.codxQuit == true then
      return
    end
    if type(helpers) ~= "table" or type(helpers.ListSetup) ~= "function" or type(sources) ~= "table" then
      return
    end
    popup.codxQuit = true
    popup.listDatasource = function()
      sources.QuitPCGamePopup_List = helpers.ListSetup("QuitPCGamePopup_List", quit_choices, false, nil)
      return "QuitPCGamePopup_List"
    end
  end

  local QUIT_ROW_TEXT = "CODX_QUIT_HOME_CAPS"

  local function quit_for(controller)
    local primary = nil
    pcall(function()
      primary = engine.GetPrimaryController()
    end)
    return type(controller) ~= "number" or type(primary) ~= "number" or controller == primary
  end

  local QUIT_TOP = 405
  local LIST_TOP = 5
  local ROW_HEIGHT = 32
  local ROW_GAP = 2
  local LIST_ROWS = 8
  local BOTTOM_NUDGE = 9
  local QUIT_WIDGETS = { "StartMenu_GameOptions", "StartMenu_GameOptions_ZM" }

  local function spacer_class()
    local cod = rawget(_G, "CoD")
    if type(cod) ~= "table" then
      return nil
    end
    if rawget(cod, "VerticalListSpacer") == nil then
      try_require("ui.uieditor.widgets.PC.Utility.VerticalListSpacer")
    end
    return rawget(cod, "VerticalListSpacer")
  end

  local function bgb_row_coming(rows)
    local cod = rawget(_G, "CoD")
    if type(cod) ~= "table" or cod.isZombie ~= true then
      return false
    end
    local ok, ready = pcall(engine.DvarBool, nil, "codx_bgb_menu")
    if not ok or ready ~= true then
      return false
    end
    local served, usable = pcall(engine.DvarBool, nil, "codx_bgb_server")
    if not served or usable ~= true then
      return false
    end
    for _, row in ipairs(rows) do
      if type(row) == "table" and row.codxBgb == true then
        return false
      end
    end
    return true
  end

  local function add_quit_row(rows)
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and models.displayText == QUIT_ROW_TEXT then
        return
      end
    end
    local open = rawget(_G, "CoDxOpenQuit")
    if type(open) ~= "function" then
      open = quit_open
    end
    local coming = bgb_row_coming(rows)
    local bgb = nil
    for index, row in ipairs(rows) do
      if type(row) == "table" and row.codxBgb == true then
        bgb = table.remove(rows, index)
        break
      end
    end
    local loadout = {}
    for index = #rows, 1, -1 do
      local row = rows[index]
      if type(row) == "table" and row.codxLoadoutRow == true then
        table.insert(loadout, 1, table.remove(rows, index))
      end
    end
    local make_loadout = rawget(_G, "CoDxLoadoutRows")
    if #loadout == 0 and type(make_loadout) == "function" then
      local ok, made = pcall(make_loadout)
      if ok and type(made) == "table" then
        loadout = made
      end
    end
    local gap_rows = #loadout
    local count = #rows + gap_rows + ((bgb ~= nil or coming) and 1 or 0)
    local height = QUIT_TOP - LIST_TOP - count * (ROW_HEIGHT + ROW_GAP) - ROW_GAP
    local cod = rawget(_G, "CoD")
    local okCheated, cheated = pcall(engine.DvarString, nil, "codx_cheated")
    local barHidden = rawget(_G, "CoDxRankBarHidden") == true or (okCheated and cheated == "1")
    if not barHidden then
      height = height - ((type(cod) == "table" and cod.isMultiplayer == true) and 0 or 2) * (ROW_HEIGHT + ROW_GAP)
    elseif rawget(_G, "CoDxPromoShown") ~= true then
      height = height + 2 * (ROW_HEIGHT + ROW_GAP) + BOTTOM_NUDGE
    end
    local spacer = spacer_class()
    for index, row in ipairs(loadout) do
      table.insert(rows, index, row)
    end
    local first = rows[#loadout + 1]
    if #loadout > 0 and type(first) == "table" then
      first.properties = type(first.properties) == "table" and first.properties or {}
      first.properties.selectIndex = true
    end
    if spacer ~= nil and height > 0 then
      table.insert(rows, { models = { height = height }, properties = { customWidgetOverride = spacer } })
    end
    if bgb ~= nil then
      table.insert(rows, bgb)
    end
    local template = nil
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and row.codxLoadoutRow ~= true and type(models.displayText) == "string" and models.height == nil then
        template = row
        if string.find(string.upper(models.displayText), "QUIT", 1, true) ~= nil then
          break
        end
      end
    end
    local quit_row = { models = {}, properties = {} }
    if template ~= nil then
      for key, value in pairs(template.models or {}) do
        quit_row.models[key] = value
      end
      for key, value in pairs(type(template.properties) == "table" and template.properties or {}) do
        if key ~= "selectIndex" then
          quit_row.properties[key] = value
        end
      end
    end
    quit_row.models.displayText = QUIT_ROW_TEXT
    quit_row.models.action = open
    table.insert(rows, quit_row)
  end

  local function grow_list(widget)
    local stock = widget ~= nil and widget.buttonList or nil
    if stock == nil or stock.codxQuitGrown then
      return
    end
    stock.codxQuitGrown = true
    local left, _, right = stock:getLocalRect()
    stock:setTopBottom(true, false, LIST_TOP, QUIT_TOP + 3 * (ROW_HEIGHT + ROW_GAP))
    stock:setLeftRight(true, false, left, right)
    stock:setVerticalCount(LIST_ROWS)
    pcall(stock.setPriority, stock, 100)
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      stock:setAlpha(0)
      widget:addElement(LUI.UITimer.newElementTimer(50, false, function()
        local bar = widget.rankProgress
        local state = bar ~= nil and bar.currentState or nil
        local hidden = bar == nil or state == "Hidden" or state == "MaxParagonLevel"
        local promo = false
        local grid = widget.ZMPromoIconList ~= nil and widget.ZMPromoIconList.GridLayout0 or nil
        if grid ~= nil and type(grid.getFirstChild) == "function" then
          local child = grid:getFirstChild()
          while child ~= nil and not promo do
            promo = type(child.getModel) == "function" and child:getModel() ~= nil
            child = child:getNextSibling()
          end
        end
        if bar ~= nil then
          bar:setAlpha(hidden and 0 or 1)
        end
        local seen = tostring(hidden) .. tostring(promo)
        if widget.codxBarSeen == seen then
          return
        end
        local first = widget.codxBarSeen == nil
        widget.codxBarSeen = seen
        if (rawget(_G, "CoDxRankBarHidden") == true) ~= hidden or (rawget(_G, "CoDxPromoShown") == true) ~= promo then
          rawset(_G, "CoDxRankBarHidden", hidden)
          rawset(_G, "CoDxPromoShown", promo)
          pcall(stock.updateDataSource, stock)
        end
        if first then
          stock:setAlpha(1)
        end
      end))
    end
  end

  function Game.pause_quit_install()
    if mod_owns("StartMenu_Main", "StartMenu_GameOptions", "StartMenu_GameOptions_ZM") then
      return
    end
    local hooks = list_hooks()
    if hooks.StartMenuGameOptions == nil then
      hooks.StartMenuGameOptions = function(rows, controller)
        pcall(function()
          local cod = rawget(_G, "CoD")
          local restart = rawget(_G, "RestartGame")
          if type(cod) ~= "table" or cod.isZombie ~= true or type(restart) ~= "function" then
            return
          end
          if Engine.IsDemoPlaying() or not Engine.IsLobbyHost(Enum.LobbyType.LOBBY_TYPE_GAME) then
            return
          end
          local resume = rawget(_G, "StartMenuGoBack_ListElement")
          local at = math.max(1, #rows)
          for index, row in ipairs(rows) do
            local models = type(row) == "table" and row.models or nil
            if type(models) == "table" then
              if models.action == restart or (type(models.displayText) == "string" and string.find(string.upper(models.displayText), "RESTART", 1, true) ~= nil) then
                return
              end
              if models.action == resume then
                at = index + 1
              end
            end
          end
          table.insert(rows, at, { models = { displayText = "MENU_RESTART_LEVEL_CAPS", action = restart } })
        end)
        if quit_for(controller) then
          add_quit_row(rows)
        end
      end
    end
    local cod = rawget(_G, "CoD")
    if type(cod) ~= "table" then
      return
    end
    for _, name in ipairs(QUIT_WIDGETS) do
      local class = rawget(cod, name)
      local make = type(class) == "table" and rawget(class, "new") or nil
      if type(make) == "function" and not wrapper_present(make, "quit") then
        local stock = make
        local wrapper = function(menu, controller, ...)
          local widget = stock(menu, controller, ...)
          if widget ~= nil and quit_for(controller) then
            local ok, failure = pcall(grow_list, widget)
            if not ok then
              warn_once("quit grow " .. tostring(failure), "quit: the pause list could not be made taller: " .. tostring(failure))
            end
          end
          return widget
        end
        rawset(class, "new", wrapper)
        wrapper_mark(wrapper, "quit", stock)
      end
    end
  end
end
