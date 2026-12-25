function Lobby.create_filter_menu(controller)
  local self = CoD.Menu.NewForUIEditor(Lobby.filter_menu_name)
  self.soundSet = "ChooseDecal"
  self:setOwner(controller)
  self:setLeftRight(true, true, 0, 0)
  self:setTopBottom(true, true, 0, 0)
  self:playSound("menu_open", controller)
  self.buttonModel = Engine.CreateModel(Engine.GetModelForController(controller), Lobby.filter_menu_name .. ".buttonPrompts")
  self.anyChildUsesUpdateState = true
  state.filterMenu = self

  local background = LUI.UIImage.new()
  background:setLeftRight(true, true, 0, 0)
  background:setTopBottom(true, true, 0, 0)
  background:setRGB(0, 0, 0)
  background:setAlpha(0.92)
  self:addElement(background)

  local list = LUI.UIList.new(self, controller, Lobby.filter_gap, 0, nil, true, false, 0, 0, false, false)
  list:makeFocusable()
  list.loopEdges = true
  list:setLeftRight(true, false, Lobby.filter_left, Lobby.filter_left + Lobby.filter_width)
  list:setTopBottom(true, false, Lobby.filter_top, Lobby.filter_top + (Lobby.filter_height + Lobby.filter_gap) * #Lobby.filter_defs)
  list:setWidgetType(cod.CodxFilterRow)
  list:setVerticalCount(#Lobby.filter_defs)
  list:setDataSource("CodxFilters")
  self:addElement(list)
  self.Options = list

  local match = LUI.UIText.new()
  match:setLeftRight(true, false, Lobby.filter_left, Lobby.filter_left + Lobby.filter_width)
  match:setTopBottom(true, false, Lobby.filter_top + (Lobby.filter_height + Lobby.filter_gap) * #Lobby.filter_defs + 20, Lobby.filter_top + (Lobby.filter_height + Lobby.filter_gap) * #Lobby.filter_defs + 46)
  match:setTTF(Lobby.font)
  match:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
  match:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
  match:setRGB(0.75, 0.75, 0.75)
  match:setText(Lobby.match_text())
  self:addElement(match)
  self.matchText = match

  if CoD.GenericMenuFrame then
    local frame = CoD.GenericMenuFrame.new(self, controller)
    frame:setLeftRight(true, true, 0, 0)
    frame:setTopBottom(true, true, 0, 0)
    frame.titleLabel:setText(Engine.Localize("CODX_SERVER_FILTERS"))
    pcall(function()
      frame.cac3dTitleIntermediary0.FE3dTitleContainer0.MenuTitle.TextBox1.Label0:setText(Engine.Localize("CODX_SERVER_FILTERS"))
    end)
    self:addElement(frame)
    self.MenuFrame = frame
  end

  self:AddButtonCallbackFunction(
    list,
    controller,
    Enum.LUIButton.LUI_KEY_XBA_PSCROSS,
    "ENTER",
    function(element, owner, pressed_by)
      local row = state.filterFocused
      if row ~= nil and row.filterKind ~= nil then
        Lobby.cycle_filter(row.filterKind)
      end
      return true
    end,
    function(element, owner)
      CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBA_PSCROSS, "MENU_SELECT")
      return true
    end,
    false
  )

  self:AddButtonCallbackFunction(
    self,
    controller,
    Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE,
    nil,
    function(element, owner, pressed_by)
      GoBack(self, pressed_by or controller)
      return true
    end,
    function(element, owner)
      CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK")
      return true
    end,
    false
  )

  self:AddButtonCallbackFunction(
    self,
    controller,
    Enum.LUIButton.LUI_KEY_XBX_PSSQUARE,
    "R",
    function(element, owner, pressed_by)
      Lobby.reset_filters()
      return true
    end,
    function(element, owner)
      CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, Engine.Localize("CODX_RESET_ALL"))
      return true
    end,
    false
  )

  if self.MenuFrame ~= nil then
    self.MenuFrame:setModel(self.buttonModel, controller)
  end
  self.Options.id = "Options"
  self:processEvent({ name = "menu_loaded", controller = controller })
  self:processEvent({ name = "update_state", menu = self })
  if not self:restoreState() then
    list:processEvent({ name = "gain_focus", controller = controller })
  end

  LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
    state.filterMenu = nil
    state.filterList = nil
    state.filterFocused = nil
    if element.MenuFrame then
      element.MenuFrame:close()
    end
    element.Options:close()
    Engine.UnsubscribeAndFreeModel(Engine.GetModel(Engine.GetModelForController(controller), Lobby.filter_menu_name .. ".buttonPrompts"))
  end)

  return self
end
