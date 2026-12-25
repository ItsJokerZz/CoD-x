do
  local Workshop = Lobby.workshop
  local grid = Workshop.grid

  local function focused_item()
    local card = Workshop.focused
    return card ~= nil and Workshop.at(card.cardIndex) or nil
  end

  function Workshop.prompts()
    local menu = Workshop.menu
    local update = cod.Menu.UpdateButtonShownState
    if menu == nil or type(update) ~= "function" then
      return
    end
    local keys = Enum.LUIButton
    pcall(update, not Workshop.showing_settings() and menu.Options or Workshop.picking and menu.codxDrives or menu.codxSettings, menu, menu.codxController, keys.LUI_KEY_XBA_PSCROSS)
    for _, key in ipairs({ keys.LUI_KEY_XBX_PSSQUARE, keys.LUI_KEY_XBY_PSTRIANGLE }) do
      pcall(update, menu, menu, menu.codxController, key)
    end
  end

  local function set_tab(tab)
    if tab < 1 then
      tab = #Workshop.tabs
    elseif tab > #Workshop.tabs then
      tab = 1
    end
    if tab == Workshop.tab then
      return
    end
    Workshop.tab = tab
    if Workshop.searching() then
      Workshop.find()
    else
      Workshop.changed("new")
    end
  end

  local function show_list(menu)
    local settings = Workshop.showing_settings()
    if menu.codxOnSettings == settings then
      return
    end
    local from = settings and menu.Options or menu.codxSettings
    local to = settings and menu.codxSettings or menu.Options
    menu.codxOnSettings = settings
    Workshop.close_picks()
    from:setAlpha(0)
    to:setAlpha(1)
    menu.codxSettings:updateDataSource(false, false)
    from:processEvent({ name = "lose_focus", controller = menu.codxController })
    to:processEvent({ name = "gain_focus", controller = menu.codxController })
    if settings then
      Workshop.settings_wait = 0
      Workshop.select_setting(menu.codxSettings)
    end
    Workshop.show_settings()
  end

  local function want_pictures()
    local shown = {}
    for card, alive in pairs(Workshop.cards) do
      if alive and Workshop.at(card.cardIndex) ~= nil then
        table.insert(shown, card.cardIndex)
      end
    end
    table.sort(shown)
    for place, index in ipairs(shown) do
      shown[place] = Workshop.at(index).id
    end
    local ids = table.concat(shown, ",")
    if ids ~= "" and ids ~= Workshop.pictures_asked then
      Workshop.pictures_asked = ids
      Workshop.ask("pictures", ids)
    end
  end

  local function keep_loading()
    if Workshop.menu == nil then
      return
    end
    if Workshop.showing_settings() then
      Workshop.settings_wait = (Workshop.settings_wait or 0) - 1
      if Workshop.settings_wait <= 0 then
        Workshop.settings_wait = Workshop.settings_every
        Workshop.ask("settings")
      end
      return
    end
    want_pictures()
    if Workshop.downloading() or Workshop.asking ~= nil or Workshop.waiting() then
      return
    end
    if Workshop.resting > 0 then
      Workshop.resting = Workshop.resting - 1
      return
    end
    if Workshop.loaded == 0 then
      return
    end
    local last = 0
    for card, alive in pairs(Workshop.cards) do
      if alive then
        last = math.max(last, card.cardIndex or 0)
      end
    end
    local page = Workshop.page_needed(last)
    if page ~= nil then
      Workshop.ask_page(page)
    end
  end

  local function select_item(list, index)
    local row = math.floor((index - 1) / Workshop.columns)
    local item = list:getItemAtPosition(row + 1, index - row * Workshop.columns, true)
    if item == nil then
      return false
    end
    list:setActiveItem(item)
    return true
  end

  local function first_below(index, count)
    local last_row = math.floor((count - 1) / Workshop.columns)
    if math.floor((index - 1) / Workshop.columns) < last_row then
      return count
    end
    return (Workshop.downloading() or Workshop.complete) and (index - 1) % Workshop.columns + 1 or nil
  end

  local function last_above(index, count)
    local last_row = math.floor((count - 1) / Workshop.columns)
    return math.min(count, last_row * Workshop.columns + (index - 1) % Workshop.columns + 1)
  end

  local function wrap(list, name, sound, target)
    list[name] = function(self)
      if LUI.UIList[name](self) then
        return true
      end
      local count = Workshop.count()
      local card = self.activeWidget
      local index = card ~= nil and card.cardIndex or nil
      if type(index) ~= "number" or count <= Workshop.columns then
        return false
      end
      local wanted = target(index, count)
      if wanted == nil or wanted == index or not select_item(self, wanted) then
        return false
      end
      self:playSound(sound)
      return true
    end
  end

  local function next_sort()
    if not Workshop.searching() then
      return
    end
    if Workshop.showing_installed() then
      Workshop.owned_filter = Workshop.owned_filter % #Workshop.owned_filters + 1
      Workshop.find()
      return
    end
    Workshop.sort = Workshop.sort % #Workshop.sort_list() + 1
    Workshop.find()
  end

  local function search_for(text)
    local cleaned = string.gsub(string.gsub(tostring(text or ""), "[%c]", " "), "^%s*(.-)%s*$", "%1")
    if cleaned == Workshop.search then
      return
    end
    Workshop.search = string.sub(cleaned, 1, 90)
    Workshop.sort = 1
    if not Workshop.searching() then
      Workshop.tab = 1
    end
    Workshop.find()
  end

  local function press()
    local item = focused_item()
    if item == nil then
      if Workshop.failed and not Workshop.downloading() then
        Workshop.find()
      end
      return
    end
    if not Workshop.downloading() then
      Workshop.item = item
      OpenPopup(Workshop.menu, Workshop.item_name, Workshop.menu.codxController)
    elseif item.state == "failed" or item.state == "stopped" then
      Workshop.ask("again", item.id)
    elseif item.state ~= "checking" then
      Workshop.ask("remove", item.id)
    end
  end

  local function press_label()
    local item = focused_item()
    if not Workshop.downloading() then
      if item == nil then
        return Workshop.failed and "CODX_WORKSHOP_AGAIN" or nil
      end
      return "MENU_SELECT"
    end
    if item == nil or item.state == "checking" then
      return nil
    elseif item.state == "failed" or item.state == "stopped" then
      return "CODX_WORKSHOP_AGAIN"
    elseif item.state == "done" then
      return "CODX_WORKSHOP_CLEAR"
    end
    return "MENU_CANCEL"
  end

  local function message()
    if Workshop.showing_settings() then
      return nil
    end
    if Workshop.downloading() then
      return #Workshop.installs == 0 and "CODX_WORKSHOP_NO_DOWNLOADS" or nil
    elseif Workshop.waiting() then
      return "CODX_WORKSHOP_SEARCHING"
    elseif Workshop.failed then
      return "CODX_WORKSHOP_NO_STEAM"
    elseif Workshop.loaded == 0 then
      return Workshop.showing_installed() and Workshop.search == "" and "CODX_WORKSHOP_NO_INSTALLED" or "CODX_WORKSHOP_NOTHING"
    end
    return nil
  end

  Workshop.refresh = Workshop.guard("updating the menu", function(how)
    local menu = Workshop.menu
    if menu == nil then
      return
    end
    if how ~= nil then
      show_list(menu)
      menu.Options:updateDataSource(false, how == "more")
      if how == "new" then
        local count = Workshop.count()
        pcall(select_item, menu.Options, math.max(1, math.min(Workshop.restore or 1, count)))
        if count > 0 then
          Workshop.restore = nil
        end
      end
      for index, tab in ipairs(menu.codxTabs) do
        local active = index == Workshop.tab
        tab.text:setRGB(active and 1 or 0.55, active and 1 or 0.55, active and 1 or 0.55)
        tab.line:setAlpha(active and 1 or 0)
      end
      local shown = message()
      menu.codxMessage:setText(shown ~= nil and CoDxText(shown) or "")
      if not Workshop.searching() then
        menu.codxInfo:setText("")
        menu.codxResults:setText("")
      else
        local sort = Workshop.sort_list()[Workshop.sort]
        local info = CoDxText(Workshop.showing_installed() and Workshop.owned_filters[Workshop.owned_filter] or sort[2])
        if Workshop.search ~= "" then
          info = "\"" .. Workshop.search .. "\"   " .. info
        end
        menu.codxInfo:setText(info)
        menu.codxResults:setText(not Workshop.waiting() and Workshop.total > 0 and CoDxText("CODX_WORKSHOP_RESULTS", Workshop.total) or "")
      end
    end
    for card, alive in pairs(Workshop.cards) do
      if alive then
        Workshop.paint_card(card)
      end
    end
    Workshop.prompts()
  end)

  local function add_button(menu, controller, target, key, label, action, shortcut)
    menu:AddButtonCallbackFunction(target, controller, key, shortcut, function(element, owner, who)
      action(who)
      flush()
      return true
    end, function(element, owner)
      local shown = label
      if type(label) == "function" then
        shown = label()
      end
      if shown == nil then
        return false
      end
      cod.Menu.SetButtonLabel(owner, key, shown)
      return true
    end, false)
  end
  Workshop.add_button_to = add_button

  local function add_tabs(self)
    self.codxTabs = {}
    local hint = Workshop.label(self, grid.left, 96, grid.left + Workshop.hint_width, 116, 1, 1, 1)
    hint:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT)
    Workshop.key_hint(hint, "shoulderl", "Q")
    local left = grid.left + Workshop.hint_width + Workshop.hint_gap
    for index, tab in ipairs(Workshop.tabs) do
      local holder = LUI.UIElement.new()
      holder:setTopBottom(true, false, 92, 122)
      local text = Workshop.label(holder, 0, 2, 400, 24, 1, 1, 1)
      text:setText(CoDxText(tab.title))
      local ok, width = pcall(text.getTextWidth, text)
      if not ok or type(width) ~= "number" or width <= 0 then
        width = 90
      end
      holder:setLeftRight(true, false, left, left + width)
      local line = Workshop.box(holder, 0, 27, width, 30, 1, 0.5, 0.15, 0)
      holder:setHandleMouse(true)
      holder:registerEventHandler("leftmouseup", Workshop.guard("opening a tab", function()
        set_tab(index)
        return true
      end))
      self:addElement(holder)
      self.codxTabs[index] = { text = text, line = line }
      left = left + width + Workshop.tab_gap
    end
    left = left - Workshop.tab_gap + Workshop.hint_gap
    hint = Workshop.label(self, left, 96, left + 60, 116, 1, 1, 1)
    Workshop.key_hint(hint, "shoulderr", "E")
  end

  function Workshop.background(self, title, alpha)
    local background = LUI.UIImage.new()
    background:setLeftRight(true, true, 0, 0)
    background:setTopBottom(true, true, 0, 0)
    background:setRGB(0, 0, 0)
    background:setAlpha(alpha)
    self:addElement(background)
    self.codxTitle = title
  end

  function Workshop.frame(self, controller)
    if cod.GenericMenuFrame == nil then
      return
    end
    local frame = cod.GenericMenuFrame.new(self, controller)
    frame:setLeftRight(true, true, 0, 0)
    frame:setTopBottom(true, true, 0, 0)
    frame.titleLabel:setText(self.codxTitle)
    pcall(function()
      frame.cac3dTitleIntermediary0.FE3dTitleContainer0.MenuTitle.TextBox1.Label0:setText(self.codxTitle)
    end)
    self:addElement(frame)
    self.MenuFrame = frame
  end

  function Workshop.base(name, controller)
    local self = cod.Menu.NewForUIEditor(name)
    self.soundSet = "ChooseDecal"
    self:setOwner(controller)
    self:setLeftRight(true, true, 0, 0)
    self:setTopBottom(true, true, 0, 0)
    self:playSound("menu_open", controller)
    self.buttonModel = Engine.CreateModel(Engine.GetModelForController(controller), name .. ".buttonPrompts")
    self.anyChildUsesUpdateState = true
    self.codxController = controller
    return self
  end

  function Workshop.create(controller)
    local self = Workshop.base(Workshop.name, controller)
    Workshop.ready = {}
    Workshop.cards = {}
    Workshop.menu = self
    Workshop.background(self, CoDxText("CODX_WORKSHOP_CAPS"), 0.95)
    add_tabs(self)
    self.codxInfo = Workshop.label(self, 700, 96, 1216, 114, 0.75, 0.75, 0.75)
    self.codxInfo:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT)
    self.codxResults = Workshop.label(self, grid.left, 646, 1216, 662, 0.65, 0.65, 0.65)
    self.codxMessage = Workshop.label(self, grid.left, 340, 1216, 366, 0.8, 0.8, 0.8)
    self.codxMessage:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_CENTER)

    local list = LUI.UIList.new(self, controller, grid.gap, 0, nil, true, false, 0, 0, false, false)
    list:makeFocusable()
    list:setLeftRight(true, false, grid.left, grid.left + (grid.width + grid.gap) * Workshop.columns - grid.gap)
    list:setTopBottom(true, false, grid.top, grid.top + (grid.height + grid.gap) * Workshop.rows - grid.gap)
    list:setWidgetType(cod.CodxWorkshopCard)
    list:setHorizontalCount(Workshop.columns)
    list:setVerticalCount(Workshop.rows)
    list:setSpacing(grid.gap)
    list:setDataSource("CodxWorkshop")
    wrap(list, "navigateItemDown", "list_down", first_below)
    wrap(list, "navigateItemUp", "list_up", last_above)
    self:addElement(list)
    self.Options = list
    Workshop.add_settings(self, controller):setAlpha(0)
    self.codxOnSettings = false
    self:addElement(LUI.UITimer.newElementTimer(Workshop.tick, false, Workshop.guard("loading more", keep_loading)))
    Workshop.frame(self, controller)

    local keys = Enum.LUIButton
    add_button(self, controller, list, keys.LUI_KEY_XBA_PSCROSS, press_label, Workshop.guard("opening an item", press))
    add_button(self, controller, self.codxSettings, keys.LUI_KEY_XBA_PSCROSS, Workshop.setting_label, Workshop.guard("changing a setting", Workshop.press_setting))
    add_button(self, controller, self.codxDrives, keys.LUI_KEY_XBA_PSCROSS, Workshop.pick_label, Workshop.guard("choosing from the list", Workshop.press_pick))
    add_button(self, controller, self, keys.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK", function(who)
      if not Workshop.close_picks() then
        GoBack(self, who or controller)
      end
    end)
    add_button(self, controller, self, keys.LUI_KEY_XBX_PSSQUARE, function()
      if not Workshop.searching() then
        return nil
      end
      return Workshop.showing_installed() and "CODX_WORKSHOP_FILTER" or "CODX_WORKSHOP_SORT"
    end, Workshop.guard("sorting", next_sort), "S")
    add_button(self, controller, self, keys.LUI_KEY_XBY_PSTRIANGLE, function()
      return not Workshop.showing_settings() and "CODX_WORKSHOP_SEARCH" or nil
    end, Workshop.guard("searching", function(who)
      if Workshop.showing_settings() then
        return
      end
      Engine.Exec(who or controller, "ui_keyboard_new " .. tostring(Enum.KeyboardType.KEYBOARD_TYPE_GROUP_SEARCH_NAME))
    end), "F")
    add_button(self, controller, self, keys.LUI_KEY_LB, function() return nil end, Workshop.guard("changing the tab", function() set_tab(Workshop.tab - 1) end), "Q")
    add_button(self, controller, self, keys.LUI_KEY_RB, function() return nil end, Workshop.guard("changing the tab", function() set_tab(Workshop.tab + 1) end), "E")

    self:registerEventHandler("ui_keyboard_input", Workshop.guard("reading the search", function(element, event)
      if type(event) == "table" and event.input ~= nil then
        search_for(event.input)
      end
      return true
    end))

    if self.MenuFrame ~= nil then
      self.MenuFrame:setModel(self.buttonModel, controller)
    end
    list.id = "Options"
    self:processEvent({ name = "menu_loaded", controller = controller })
    self:processEvent({ name = "update_state", menu = self })
    list:processEvent({ name = "gain_focus", controller = controller })

    LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
      Workshop.ask("close")
      Workshop.menu = nil
      Workshop.focused = nil
      Workshop.cards = {}
      if element.MenuFrame then
        element.MenuFrame:close()
      end
      element.Options:close()
      element.codxSettings:close()
      element.codxDrives:close()
      Engine.UnsubscribeAndFreeModel(Engine.GetModel(Engine.GetModelForController(controller), Workshop.name .. ".buttonPrompts"))
    end)

    Workshop.ask("open")
    Workshop.pictures_asked = nil
    Workshop.restore = nil
    if not Workshop.searching() then
      Workshop.tab = 1
    end
    Workshop.find()
    return self
  end

  function Workshop.open(self, element, controller, param, menu)
    local ok, err = pcall(OpenPopup, menu or self, Workshop.name, controller)
    if not ok then
      warn("workshop: opening the menu failed: " .. tostring(err))
    end
    flush()
  end

  function Workshop.add_button(id, list)
    local data = rawget(_G, "LobbyData")
    local targets = type(data) == "table" and data.UITargets or nil
    if type(targets) ~= "table" or type(targets.UI_MODESELECT) ~= "table" or id ~= targets.UI_MODESELECT.id or type(list) ~= "table" then
      return
    end
    local at = #list + 1
    for index, entry in ipairs(list) do
      if type(entry) == "table" then
        if entry.customId == Workshop.button_id then
          return
        end
        if entry.customId == Lobby.mods_menu.button_id then
          at = index
        end
      end
    end
    table.insert(list, at, {
      optionDisplay = "CODX_WORKSHOP_CAPS",
      action = Workshop.open,
      customId = Workshop.button_id,
      isLargeButton = false,
      isLastButtonInGroup = false,
      disabled = false,
      selected = false,
      isBreadcrumbNew = false,
      warning = false
    })
  end

  function Workshop.install()
    Workshop.build_card_class()
    Workshop.build_setting_class()
    sources.CodxWorkshopSettings = Workshop.settings_source
    sources.CodxWorkshopDrives = Workshop.drives_source
    sources.CodxWorkshop = Workshop.source
    lui.createMenu[Workshop.name] = Workshop.create
    lui.createMenu[Workshop.item_name] = Workshop.create_item
    lui.createMenu[Workshop.account_page] = Workshop.create_account
  end
end
