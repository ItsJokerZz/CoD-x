do
  Mouse.menuType = type(Mouse.cod) == "table" and Mouse.cod.Menu or nil
  Mouse.addCallback = type(Mouse.menuType) == "table" and Mouse.menuType.AddButtonCallbackFunction or nil

  Mouse.hoverDirections = {}
  local hoverCross = nil
  local hoverMenus = setmetatable({}, { __mode = "k" })
  local hoverCount = 0
  local hoverLast = {}

  if Mouse.enum ~= nil and Mouse.enum.LUIButton ~= nil then
    for name, direction in pairs({ LUI_KEY_UP = "up", LUI_KEY_DOWN = "down", LUI_KEY_LEFT = "left",
        LUI_KEY_RIGHT = "right" }) do
      local ok, value = pcall(function()
        return Mouse.enum.LUIButton[name]
      end)
      if ok and value ~= nil then
        Mouse.hoverDirections[value] = direction
      end
    end
    local ok, value = pcall(function()
      return Mouse.enum.LUIButton.LUI_KEY_XBA_PSCROSS
    end)
    if ok then
      hoverCross = value
    end
  end

  local function HoverNoop()
  end

  function Mouse.Magnitude(value)
    if value < 0 then
      return -value
    end
    return value
  end

  local function Shown(element)
    if element.disabled or element.m_inputDisabled or element.m_mouseDisabled then
      return false
    end
    local ok, visible = pcall(element.isVisible, element)
    return ok and visible ~= nil and visible ~= false
  end

  local function HoverButton(element)
    if element.handleMouseMove ~= true or element.handleMouseButton ~= true or element.m_focusable then
      return false
    end
    if element.keyPrompt ~= nil or element.keybind ~= nil then
      return false
    end
    local handlers = element.m_eventHandlers
    if type(handlers) ~= "table" or handlers.button_action == nil then
      return false
    end
    if rawget(handlers, "mouseenter") ~= nil then
      return true
    end
    local ok, over = pcall(element.hasClip, element, "Over")
    return ok and over == true
  end

  local function PromptBar(menu, element)
    return element == menu.leftButtonPromptBar or element == menu.rightButtonPromptBar
  end

  local function Focusable(menu, element, depth)
    local child = element:getFirstChild()
    while child ~= nil do
      if not PromptBar(menu, child) then
        if child.m_focusable and not child.onlyChildrenFocusable and child:getFirstChild() ~= nil then
          return true
        end
        if depth < 32 and Focusable(menu, child, depth + 1) then
          return true
        end
      end
      child = child:getNextSibling()
    end
    return false
  end

  local function HasHoverButton(menu, element, depth)
    local child = element:getFirstChild()
    while child ~= nil do
      if not PromptBar(menu, child) and (HoverButton(child)
          or (depth < 32 and HasHoverButton(menu, child, depth + 1))) then
        return true
      end
      child = child:getNextSibling()
    end
    return false
  end

  local function Collect(menu, element, found, depth)
    local child = element:getFirstChild()
    while child ~= nil do
      if not PromptBar(menu, child) and Shown(child) then
        if HoverButton(child) then
          table.insert(found, child)
        elseif depth < 32 then
          Collect(menu, child, found, depth + 1)
        end
      end
      child = child:getNextSibling()
    end
  end

  local function Bounds(element)
    local ok, left, top, right, bottom = pcall(element.getRect, element)
    if not ok then
      return nil
    end
    if type(left) == "table" then
      left, top, right, bottom = left[1], left[2], left[3], left[4]
    end
    if type(left) ~= "number" or type(top) ~= "number" or type(right) ~= "number" or type(bottom) ~= "number" then
      return nil
    end
    return left, top, right, bottom
  end

  local function Gap(low, high, otherLow, otherHigh)
    if high < otherLow then
      return otherLow - high
    end
    if otherHigh < low then
      return low - otherHigh
    end
    return 0
  end

  local function FirstHover(found)
    local best, bestX, bestY = nil, 0, 0
    for _, element in ipairs(found) do
      local left, top, right, bottom = Bounds(element)
      if left ~= nil then
        local x, y = (left + right) / 2, (top + bottom) / 2
        if best == nil or y < bestY - 1 or (y <= bestY + 1 and x < bestX) then
          best, bestX, bestY = element, x, y
        end
      end
    end
    return best
  end

  local function NextHover(found, current, direction)
    local left, top, right, bottom = Bounds(current)
    if left == nil then
      return nil
    end
    local cx, cy = (left + right) / 2, (top + bottom) / 2
    local best, bestScore = nil, 0
    for _, element in ipairs(found) do
      if element ~= current then
        local l, t, r, b = Bounds(element)
        if l ~= nil then
          local x, y = (l + r) / 2, (t + b) / 2
          local along, offset, gap = x - cx, y - cy, Gap(top, bottom, t, b)
          if direction == "up" then
            along, offset, gap = cy - y, x - cx, Gap(left, right, l, r)
          elseif direction == "down" then
            along, offset, gap = y - cy, x - cx, Gap(left, right, l, r)
          elseif direction == "left" then
            along = cx - x
          end
          if along > 1 and (gap == 0 or Mouse.Magnitude(offset) <= along) then
            local score = along + gap * 2
            if best == nil or score < bestScore then
              best, bestScore = element, score
            end
          end
        end
      end
    end
    return best
  end

  local function CurrentHover(menu, found)
    local hover = menu.codxHover
    if hover == nil or not hover.m_mouseOver then
      return nil
    end
    for _, element in ipairs(found) do
      if element == hover then
        return hover
      end
    end
    return nil
  end

  local function MoveHover(menu, current, target, controller)
    if current ~= nil then
      current.m_mouseOver = nil
      pcall(current.processEvent, current, { name = "mouseleave", controller = controller, isMouse = true })
    end
    menu.codxHover = target
    target.m_mouseOver = true
    pcall(target.processEvent, target, { name = "mouseenter", controller = controller, isMouse = true })
    pcall(target.playSound, target, "gain_focus", controller)
  end

  local function TopMenu(controller)
    local menu, newest = nil, nil
    for candidate, order in pairs(hoverMenus) do
      local ok, parent = pcall(candidate.getParent, candidate)
      if not ok or parent == nil then
        hoverMenus[candidate] = nil
      elseif (newest == nil or order > newest) and not candidate.occludedBy and not candidate.m_inputDisabled then
        local owner = candidate.m_ownerController
        if owner == nil or owner == controller or candidate.anyControllerAllowed then
          menu, newest = candidate, order
        end
      end
    end
    return menu
  end

  Mouse.mouse.TopMenu = TopMenu

  local function HoverMenu(controller)
    local menu = TopMenu(controller)
    if menu == nil then
      return nil
    end
    if menu.codxFocusable or Focusable(menu, menu, 0) then
      menu.codxFocusable = true
      return nil
    end
    if not Shown(menu) then
      return nil
    end
    local found = {}
    Collect(menu, menu, found, 0)
    if #found == 0 then
      return nil
    end
    return menu, found
  end

  local function PressHover(menu, found, controller)
    local current = CurrentHover(menu, found)
    if current == nil then
      current = FirstHover(found)
      if current == nil then
        return false
      end
      MoveHover(menu, nil, current, controller)
    end
    pcall(current.playSound, current, "action", controller)
    pcall(current.processEvent, current, { name = "button_action", controller = controller, isMouse = true })
    local ok, parent = pcall(menu.getParent, menu)
    if not ok or parent == nil then
      return true
    end
    local after = {}
    Collect(menu, menu, after, 0)
    for _, element in ipairs(after) do
      if element == current then
        return true
      end
    end
    menu.codxHover = nil
    local target = FirstHover(after)
    if target ~= nil then
      MoveHover(menu, nil, target, controller)
    end
    return true
  end

  function Mouse.HoverInput(controller, button)
    local direction = Mouse.hoverDirections[button]
    if direction == nil and (hoverCross == nil or button ~= hoverCross) then
      return false
    end
    local used = rawget(engine, "IsControllerBeingUsed")
    if type(used) == "function" and not used(controller) then
      return false
    end
    local menu, found = HoverMenu(controller)
    if menu == nil then
      return false
    end
    if direction ~= nil then
      local functions = menu.buttonFunctions
      local own = functions ~= nil and functions[button] or nil
      local stock = menu.codxStockNav
      if own ~= nil and own ~= HoverNoop and (stock == nil or stock[button] ~= own) then
        return false
      end
    end
    local clock = rawget(engine, "milliseconds")
    local now = type(clock) == "function" and clock() or nil
    if type(now) == "number" then
      if hoverLast.button == button and type(hoverLast.at) == "number" and now >= hoverLast.at
          and now - hoverLast.at < 10 then
        return true
      end
      hoverLast.button = button
      hoverLast.at = now
    end
    if direction == nil then
      return PressHover(menu, found, controller)
    end
    local current = CurrentHover(menu, found)
    local target = nil
    if current == nil then
      target = FirstHover(found)
    else
      target = NextHover(found, current, direction)
    end
    if target ~= nil then
      MoveHover(menu, current, target, controller)
    end
    return true
  end

  function Mouse.RegisterHoverMenu(menu, controller, button)
    if menu == nil or menu.buttonModel == nil or Mouse.hoverDirections[button] ~= nil then
      return
    end
    if hoverMenus[menu] == nil then
      for other, _value in pairs(hoverMenus) do
        local ok, parent = pcall(other.getParent, other)
        if not ok or parent == nil then
          hoverMenus[other] = nil
        end
      end
      hoverCount = hoverCount + 1
      hoverMenus[menu] = hoverCount
    end
    if menu.codxNavChecked or type(controller) ~= "number" or Mouse.addCallback == nil then
      return
    end
    if Focusable(menu, menu, 0) then
      menu.codxNavChecked = true
      return
    end
    if not HasHoverButton(menu, menu, 0) then
      return
    end
    menu.codxNavChecked = true
    local functions = menu.buttonFunctions or {}
    local directions = false
    for direction, _value in pairs(Mouse.hoverDirections) do
      if functions[direction] ~= nil then
        directions = true
      end
    end
    if not directions then
      for direction, _value in pairs(Mouse.hoverDirections) do
        Mouse.addCallback(menu, menu, controller, direction, nil, HoverNoop, nil, false, true)
      end
    end
    if hoverCross ~= nil and functions[hoverCross] == nil then
      Mouse.addCallback(menu, menu, controller, hoverCross, nil, HoverNoop, nil, false, true)
    end
  end
end
