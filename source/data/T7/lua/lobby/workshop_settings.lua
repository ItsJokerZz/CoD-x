do
  local Workshop = Lobby.workshop
  local place = { left = 64, top = 136, width = 640, height = 34, gap = 5, shown = 12, text_left = 744, text_right = 1216, value = 330 }
  local drop = { width = 330, gap = 2, shown = 8, most = 24 }
  drop.left = place.left + place.width - drop.width
  drop.top = place.top + place.height + 4
  local units = { "MB/s", "GB/s", "Mb/s", "Gb/s" }
  local options = {
    { name = "download_pause_in_match", title = "CODX_WORKSHOP_PAUSE", info = "CODX_WORKSHOP_PAUSE_INFO" },
    { name = "download_resume", title = "CODX_WORKSHOP_RESUME", info = "CODX_WORKSHOP_RESUME_INFO" },
    { name = "download_notify", title = "CODX_WORKSHOP_NOTIFY", info = "CODX_WORKSHOP_NOTIFY_INFO" },
    { name = "download_keep_awake", title = "CODX_WORKSHOP_AWAKE", info = "CODX_WORKSHOP_AWAKE_INFO" },
  }
  Workshop.setting_rows = {}
  Workshop.pick_rows = {}
  local settings = { cards = {}, rows = function() return Workshop.setting_rows end }
  local drives = { cards = {}, rows = function() return Workshop.pick_rows end }

  local function build_rows()
    local values = Workshop.settings
    local rows = {}
    local picks = {}
    Workshop.setting_rows = rows
    Workshop.pick_rows = picks
    if values == nil then
      return
    end
    local chosen_free = nil
    local found = false
    local unit = values.download_speed_unit or 0
    for _, drive in ipairs(values.drives) do
      local chosen = drive.path == values.download_path
      local free = drive.free ~= nil and CoDxText("CODX_WORKSHOP_FREE", drive.free) or ""
      if chosen then
        found = true
        chosen_free = free
      end
      if Workshop.picking ~= "download_speed_unit" then
        table.insert(picks, { pick = drive.path, title = drive.path, value = free ~= "" and free or chosen and CoDxText("CODX_WORKSHOP_CHOSEN") or "", bright = chosen, info = "CODX_WORKSHOP_SAVE_TO_INFO" })
      end
    end
    if Workshop.picking == "download_speed_unit" then
      for index, name in ipairs(units) do
        local chosen = index == unit + 1
        table.insert(picks, { pick = tostring(index - 1), title = name, value = chosen and CoDxText("CODX_WORKSHOP_CHOSEN") or "", bright = chosen, info = "CODX_WORKSHOP_UNIT_INFO" })
      end
    end
    local shown = values.download_path
    if not found then
      shown = CoDxText("CODX_WORKSHOP_NO_DRIVE", values.download_path)
    elseif chosen_free ~= "" then
      shown = shown .. "   " .. chosen_free
    end
    table.insert(rows, { account = true, title = CoDxText("CODX_STEAM_ACCOUNT"), value = Workshop.account_value(), bright = Workshop.account.signed_in, info = "CODX_STEAM_INFO" })
    table.insert(rows, { picks = "download_path", title = CoDxText("CODX_WORKSHOP_SAVE_TO"), value = shown, bright = true, info = "CODX_WORKSHOP_SAVE_TO_INFO" })
    table.insert(rows, { picks = "download_speed_unit", title = CoDxText("CODX_WORKSHOP_UNIT"), value = units[unit + 1] or units[1], bright = true, info = "CODX_WORKSHOP_UNIT_INFO" })
    for _, option in ipairs(options) do
      local value = values[option.name] or 0
      local shown = CoDxText(value ~= 0 and "MENU_ENABLED" or "MENU_DISABLED")
      table.insert(rows, { option = option.name, title = CoDxText(option.title), value = shown, bright = value ~= 0, info = option.info })
    end
  end

  local function paint(card)
    local row = card.kind.rows()[card.rowIndex or 0]
    card:setAlpha(row ~= nil and 1 or 0)
    if row == nil then
      return
    end
    card.title:setText(row.title)
    card.value:setText(row.value)
    if card.arrow ~= nil then
      card.arrow:setAlpha(row.picks and 1 or 0)
      card.value:setLeftRight(true, false, place.value, place.width - (row.picks and 40 or 16))
    end
    if row.bright then
      card.value:setRGB(1, 0.8, 0.2)
    else
      card.value:setRGB(0.75, 0.75, 0.75)
    end
  end

  local function repaint(kind)
    for card, alive in pairs(kind.cards) do
      if alive then
        paint(card)
      end
    end
  end

  local function focused_row(kind)
    local card = kind.focused
    return card ~= nil and kind.rows()[card.rowIndex or 0] or nil
  end

  local function show_info()
    local menu = Workshop.menu
    if menu == nil or menu.codxSettingInfo == nil then
      return
    end
    local row = Workshop.showing_settings() and focused_row(Workshop.picking and drives or settings) or nil
    menu.codxSettingInfo:setText(row ~= nil and CoDxText(row.info) or "")
  end

  local function select_row(list, kind, index)
    local count = #kind.rows()
    if count == 0 then
      return
    end
    local card = kind.focused
    local wanted = index or card ~= nil and card.rowIndex or 1
    local item = list:getItemAtPosition(math.max(1, math.min(wanted, count)), 1, true)
    if item ~= nil then
      list:setActiveItem(item)
    end
  end

  local function show_panel(menu)
    local count = Workshop.picking and math.min(#Workshop.pick_rows, drop.shown) or 0
    local bottom = drop.top + count * (place.height + drop.gap) - drop.gap + 4
    menu.codxDrivePanel:setTopBottom(true, false, drop.top - 4, bottom)
    menu.codxDrives:setTopBottom(true, false, drop.top, drop.top + (place.height + drop.gap) * drop.shown - drop.gap)
    menu.codxDrivePanel:setAlpha(count > 0 and 1 or 0)
    menu.codxDrives:setAlpha(count > 0 and 1 or 0)
  end

  function Workshop.select_setting(list)
    select_row(list, settings)
  end

  function Workshop.close_picks()
    local menu = Workshop.menu
    if menu == nil or not Workshop.picking then
      return false
    end
    Workshop.picking = false
    show_panel(menu)
    menu.codxDrives:processEvent({ name = "lose_focus", controller = menu.codxController })
    menu.codxDrives:updateDataSource(false, false)
    if Workshop.showing_settings() then
      menu.codxSettings:processEvent({ name = "gain_focus", controller = menu.codxController })
    end
    show_info()
    Workshop.prompts()
    return true
  end

  local function open_picks(name, index)
    local menu = Workshop.menu
    if menu == nil then
      return
    end
    Workshop.picking = name
    build_rows()
    if #Workshop.pick_rows == 0 then
      Workshop.picking = false
      return
    end
    drop.top = place.top + index * (place.height + place.gap)
    local chosen = 1
    for index, row in ipairs(Workshop.pick_rows) do
      if row.bright then
        chosen = index
      end
    end
    menu.codxDrives:updateDataSource(false, false)
    show_panel(menu)
    menu.codxSettings:processEvent({ name = "lose_focus", controller = menu.codxController })
    menu.codxDrives:processEvent({ name = "gain_focus", controller = menu.codxController })
    select_row(menu.codxDrives, drives, chosen)
    repaint(drives)
    show_info()
    Workshop.prompts()
  end

  function Workshop.show_settings()
    build_rows()
    repaint(settings)
    repaint(drives)
    show_info()
  end

  function Workshop.take_settings(values)
    local before = #Workshop.setting_rows
    local before_drives = #Workshop.pick_rows
    Workshop.settings = values
    build_rows()
    local menu = Workshop.menu
    if menu ~= nil and menu.codxSettings ~= nil and Workshop.showing_settings() then
      if before ~= #Workshop.setting_rows then
        menu.codxSettings:updateDataSource(false, false)
        if not Workshop.picking then
          Workshop.select_setting(menu.codxSettings)
        end
      end
      if Workshop.picking and before_drives ~= #Workshop.pick_rows then
        menu.codxDrives:updateDataSource(false, false)
        show_panel(menu)
        select_row(menu.codxDrives, drives)
      end
    end
    Workshop.show_settings()
    Workshop.prompts()
  end

  function Workshop.press_setting()
    local row = focused_row(settings)
    if row == nil then
      return
    end
    if row.account then
      Workshop.open_account()
      return
    end
    if row.picks then
      open_picks(row.picks, settings.focused.rowIndex)
      return
    end
    Workshop.ask("set", row.option, (Workshop.settings[row.option] or 0) == 0 and "1" or "0")
  end

  function Workshop.press_pick()
    local row = focused_row(drives)
    if row ~= nil and Workshop.picking then
      Workshop.ask("set", Workshop.picking, row.pick)
    end
    Workshop.close_picks()
  end

  function Workshop.setting_label()
    return focused_row(settings) ~= nil and "MENU_SELECT" or nil
  end

  function Workshop.pick_label()
    return Workshop.picking and focused_row(drives) ~= nil and "MENU_SELECT" or nil
  end

  local function add_list(self, controller, id, widget, source, left, top, width, gap, shown)
    local list = LUI.UIList.new(self, controller, gap, 0, nil, true, false, 0, 0, false, false)
    list:makeFocusable()
    list.loopEdges = true
    list:setLeftRight(true, false, left, left + width)
    list:setTopBottom(true, false, top, top + (place.height + gap) * shown - gap)
    list:setWidgetType(widget)
    list:setHorizontalCount(1)
    list:setVerticalCount(shown)
    list:setSpacing(gap)
    list:setDataSource(source)
    list.id = id
    self:addElement(list)
    self[id] = list
    return list
  end

  function Workshop.add_settings(self, controller)
    Workshop.picking = false
    local list = add_list(self, controller, "codxSettings", cod.CodxWorkshopSetting, "CodxWorkshopSettings", place.left, place.top, place.width, place.gap, place.shown)
    self.codxSettingInfo = Workshop.label(self, place.text_left, place.top + 6, place.text_right, place.top + 26, 0.8, 0.8, 0.8)
    self.codxDrivePanel = Workshop.box(self, drop.left - 4, drop.top - 4, drop.left + drop.width + 4, drop.top, 0.03, 0.03, 0.03, 0)
    add_list(self, controller, "codxDrives", cod.CodxWorkshopDrive, "CodxWorkshopDrives", drop.left, drop.top, drop.width, drop.gap, drop.shown):setAlpha(0)
    return list
  end

  local function row_class(name, kind, width)
    local class = InheritFrom(LUI.UIElement)
    cod[name] = class
    class.new = function(menu, controller)
      local self = LUI.UIElement.new()
      if PreLoadFunc then
        PreLoadFunc(self, controller)
      end
      self:setUseStencil(false)
      self:setClass(class)
      self.id = name
      self.kind = kind
      self.soundSet = "default"
      self:setLeftRight(true, false, 0, width)
      self:setTopBottom(true, false, 0, place.height)
      self:makeFocusable()
      self.onlyChildrenFocusable = false
      self.anyChildUsesUpdateState = true

      local border = Workshop.box(self, -2, -2, width + 2, place.height + 2, 1, 0.5, 0.15, 0)
      local background = Workshop.box(self, 0, 0, width, place.height, 0.13, 0.13, 0.14, 1)
      self.border = border
      self.background = background
      self.title = Workshop.label(self, 16, 7, width, 27, 0.9, 0.9, 0.9)
      self.value = Workshop.label(self, kind == settings and place.value or 120, 7, width - 16, 27, 0.75, 0.75, 0.75)
      self.value:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT)
      if kind == settings then
        local arrow = Workshop.box(self, width - 31, 11, width - 16, 23, 1, 1, 1, 0)
        arrow:setZRot(90)
        arrow:setImage(RegisterImage("uie_characterminiselectorarrow"))
        self.arrow = arrow
      end

      self:linkToElementModel(self, "index", true, Workshop.guard("showing a setting", function(model)
        local index = Engine.GetModelValue(model)
        if type(index) == "number" then
          self.rowIndex = index
          paint(self)
        end
      end))

      local function look(alpha, shade)
        return function()
          self:setupElementClipCounter(1)
          border:completeAnimation()
          self.border:setAlpha(alpha)
          self.background:setRGB(shade, shade, shade)
          self.clipFinished(border, {})
        end
      end
      self.clipsPerState = { DefaultState = { DefaultClip = look(0, 0.13), Focus = look(1, 0.2) } }

      self:registerEventHandler("gain_focus", function(element, event)
        kind.focused = element
        local result = LUI.UIElement.gainFocus(element, event)
        show_info()
        Workshop.prompts()
        return result
      end)

      self:setHandleMouse(true)
      self:setHandleMouseMove(true)
      self:registerEventHandler("mouseenter", function(element, event)
        if (kind == drives) == (Workshop.picking ~= false) then
          element:processEvent({ name = "gain_focus", controller = controller })
        end
        return true
      end)

      kind.cards[self] = true
      LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
        kind.cards[element] = nil
        if kind.focused == element then
          kind.focused = nil
        end
      end)

      if PostLoadFunc then
        PostLoadFunc(self, controller, menu)
      end
      return self
    end
  end

  function Workshop.build_setting_class()
    row_class("CodxWorkshopSetting", settings, place.width)
    row_class("CodxWorkshopDrive", drives, drop.width)
  end

  local function row_source(model_name, room, count)
    return {
      prepare = function(controller, list, filter)
        list.numElementsInList = list.vCount
        list.controller = controller
        local root = Engine.CreateModel(Engine.GetGlobalModel(), model_name)
        list.codxItems = {}
        for slot = 1, room do
          list.codxItems[slot] = Engine.CreateModel(Engine.CreateModel(root, "row_" .. slot), "model")
        end
      end,
      getCount = function(list)
        return count()
      end,
      getItem = function(controller, list, index)
        local model = list.codxItems and list.codxItems[index]
        if model == nil then
          return nil
        end
        Lobby.set_model(model, "index", index)
        return model
      end,
      cleanup = function(list)
        list.codxItems = nil
      end,
    }
  end

  Workshop.settings_source = row_source("codxWorkshopSettings", place.shown, function()
    return Workshop.showing_settings() and #Workshop.setting_rows or 0
  end)
  Workshop.drives_source = row_source("codxWorkshopDrives", drop.most, function()
    return Workshop.picking and #Workshop.pick_rows or 0
  end)
end
