do
  local wrappedWidgets = {}
  local standIns = { OptionDropdown = { "frameOutline" } }

  local function Stocked(make, names)
    if names == nil then
      return make
    end
    return function(...)
      local element = make(...)
      if element ~= nil then
        for _, child in ipairs(names) do
          local read, have = pcall(function()
            return element[child]
          end)
          if read and have == nil then
            pcall(StandIn, element, child)
          end
        end
      end
      return element
    end
  end

  local function OwnerOf(element)
    local current = element
    for _ = 1, 16 do
      if current == nil then
        return nil
      end
      local ok, owner = pcall(function()
        return tonumber(current.controller) or tonumber(current.m_ownerController)
      end)
      if ok and owner ~= nil then
        return owner
      end
      local read, parent = pcall(current.getParent, current)
      current = read and parent or nil
    end
    return nil
  end

  local function GuardArrow(arrow)
    local handlers = arrow ~= nil and arrow.m_eventHandlers or nil
    local action = type(handlers) == "table" and handlers.button_action or nil
    if type(action) ~= "function" then
      return
    end
    handlers.button_action = function(self, event)
      local clicker = type(event) == "table" and tonumber(event.controller) or nil
      local owner = OwnerOf(self)
      if clicker ~= nil and owner ~= nil and clicker ~= owner then
        return true
      end
      return action(self, event)
    end
  end

  local function PassClicksThrough(element)
    element:setHandleMouseButton(false)
    element:setForceMouseEventDispatch(true)
  end

  local function PassClicksToArrows(element)
    element.m_preventFromBeingCurrentMouseFocus = true
    element:setForceMouseEventDispatch(true)
    GuardArrow(element.left)
    GuardArrow(element.right)
  end

  local function ClickableArrow(element)
    element:setHandleMouse(true)
    element.m_preventFromBeingActive = true
  end

  local function FeaturedDetailsKey(element)
    local action = element.Action
    if action == nil then
      return
    end
    action.m_button = Mouse.enum.LUIButton.LUI_KEY_XBX_PSSQUARE
    local tag = action.keyshortcut
    local left, top, right, bottom = -38, nil, -8, nil
    local glyph = action.ButtonImage
    if glyph ~= nil then
      local ok, l, t, r, b = pcall(glyph.getLocalRect, glyph)
      if ok and type(l) == "number" and type(r) == "number" and r > l and l > -200 and r < 200 then
        left, right = l, l + 20
        if type(t) == "number" and type(b) == "number" and b > t then
          top, bottom = t, b
        end
      end
    end
    if tag == nil then
      tag = LUI.UIText.new()
      tag:setLeftRight(true, false, left, right)
      if top ~= nil then
        tag:setTopBottom(true, false, top, bottom)
      else
        tag:setTopBottom(true, true, 0, 0)
      end
      tag:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
      tag:setAlignment(Mouse.enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
      action:addElement(tag)
      local letter = LUI.UIText.new()
      letter:setLeftRight(true, false, left, right)
      if top ~= nil then
        letter:setTopBottom(true, false, top, bottom)
      else
        letter:setTopBottom(true, true, 0, 0)
      end
      letter:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
      letter:setAlignment(Mouse.enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
      letter:setRGB(1, 0.84, 0.15)
      action:addElement(letter)
      action.codxKeyLetter = letter
    end
    local label = action.ButtonLabel
    local labelRect = nil
    if label ~= nil then
      local ok, l, t, r, b = pcall(label.getLocalRect, label)
      if ok and type(l) == "number" and type(r) == "number" and type(t) == "number" and type(b) == "number" then
        labelRect = { l, t, r, b }
      end
    end
    local function update()
      local keyboard = not engine.LastInput_Gamepad()
      if action.codxKeyShown ~= keyboard then
        action.codxKeyShown = keyboard
        tag:setText(keyboard and "[N]" or "")
        if action.codxKeyLetter ~= nil then
          action.codxKeyLetter:setText(keyboard and "N" or "")
        end
        if labelRect ~= nil then
          local start = labelRect[1]
          if keyboard then
            local okW, width = pcall(tag.getTextWidth, tag)
            if not okW or type(width) ~= "number" or width <= 0 or width > 80 then
              width = 20
            end
            local tagLeft = left
            tag:setLeftRight(true, false, tagLeft, tagLeft + width)
            if action.codxKeyLetter ~= nil then
              action.codxKeyLetter:setLeftRight(true, false, tagLeft, tagLeft + width)
            end
            start = tagLeft + width + 5
          end
          label:setLeftRight(true, false, start, start + (labelRect[3] - labelRect[1]))
          label:setTopBottom(true, false, labelRect[2], labelRect[4])
        end
      end
    end
    pcall(update)
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      action:addElement(LUI.UITimer.newElementTimer(300, false, function()
        pcall(update)
      end))
    end
    local arrows = element.FEFeaturedCardsContainerController
    for side, button in pairs({ LeftBumperImage = Mouse.enum.LUIButton.LUI_KEY_LB, RightBumperImage = Mouse.enum.LUIButton.LUI_KEY_RB }) do
      local arrow = arrows ~= nil and arrows[side] or nil
      if arrow ~= nil then
        arrow:setHandleMouse(true)
        arrow:registerEventHandler("leftmouseup", function(self, event)
          local controller = type(event) == "table" and tonumber(event.controller) or 0
          pcall(Mouse.cod.PCUtil.SimulateButtonPress, controller, button)
          return true
        end)
      end
    end
  end

  local pcMouseSetups = {
    FE_FeaturedCardsContainer = FeaturedDetailsKey,
    Competitive_SettingsList = PassClicksThrough,
    Slider_Small = PassClicksThrough,
    codcaster_options_slider = PassClicksThrough,
    codcaster_options_slider_small = PassClicksThrough,
    demo_options_slider = PassClicksThrough,
    StartMenu_Options_Slider_Control_Item = PassClicksToArrows,
    CodCaster_Options_Slider_Control_Item = PassClicksToArrows,
    demo_options_slider_control_item = PassClicksToArrows,
    StartMenu_Options_Slider_Item_Arrow = ClickableArrow,
  }

  local function WithMouseSetup(make, setup)
    return function(...)
      local element = make(...)
      if element ~= nil then
        pcall(setup, element)
      end
      return element
    end
  end

  Mouse.WrapWidgets = function()
    if type(Mouse.cod) ~= "table" then
      return
    end
    for _, widgetName in ipairs({ "OptionDropdown", "OptionDropdownItem", "GenericClickButton" }) do
      local widget = rawget(Mouse.cod, widgetName)
      if type(widget) == "table" and type(widget.new) == "function" and wrappedWidgets[widgetName] ~= widget.new then
        widget.new = WithPC(Stocked(widget.new, standIns[widgetName]))
        wrappedWidgets[widgetName] = widget.new
      end
    end
    for widgetName, setup in pairs(pcMouseSetups) do
      local widget = rawget(Mouse.cod, widgetName)
      if type(widget) == "table" and type(widget.new) == "function" and wrappedWidgets[widgetName] ~= widget.new then
        widget.new = WithMouseSetup(widget.new, setup)
        wrappedWidgets[widgetName] = widget.new
      end
    end
  end

  Mouse.WrapWidgets()

  if type(Mouse.cod) == "table" then
    rawset(Mouse.cod, "useMouse", true)
  end
end
