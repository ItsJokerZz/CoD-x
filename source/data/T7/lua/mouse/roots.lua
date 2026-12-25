do
  if type(Mouse.menuType) == "table" and type(Mouse.menuType.NewForUIEditor) == "function" then
    local newForEditor = Mouse.menuType.NewForUIEditor
    Mouse.menuType.NewForUIEditor = function(...)
      pcall(Mouse.WrapWidgets)
      local menu = newForEditor(...)
      if not Mouse.cod.isPC then
        pcall(Mouse.ForceBars, menu)
      end
      return menu
    end
  end

  local function Retrofit(root)
    local child = root:getFirstChild()
    while child ~= nil do
      if child.buttonModel ~= nil then
        local owner = nil
        pcall(function()
          owner = child:getOwner()
        end)
        pcall(Mouse.AddClick, child, owner)
        pcall(Mouse.ForceBars, child)
      end
      child = child:getNextSibling()
    end
  end

  local function StartPromptText()
    local ok, text = pcall(engine.Localize, "PLATFORM_PRESS_START")
    if not ok or type(text) ~= "string" then
      return nil
    end
    local okKey, key = pcall(engine.Localize, "KEY_ENTER")
    if not okKey or type(key) ~= "string" or key == "" or key == "KEY_ENTER" then
      key = "ENTER"
    end
    local swapped, count = string.gsub(text, "%^B[^%^]*%^", key)
    if count == 0 then
      return nil
    end
    return swapped
  end

  local function FixStartLabel(widget)
    local label = widget ~= nil and widget.lblPressToPlay or nil
    if label == nil or label.codxStartFixed then
      return
    end
    label.codxStartFixed = true
    local function Refresh()
      local text = nil
      if not engine.LastInput_Gamepad() then
        text = StartPromptText()
      end
      if text == nil then
        local ok, stock = pcall(engine.Localize, "PLATFORM_PRESS_START")
        text = ok and stock or nil
      end
      if type(text) == "string" then
        label:setText(text)
      end
    end
    local handlers = widget.m_eventHandlers
    local previous = handlers ~= nil and handlers.input_source_changed or nil
    widget:registerEventHandler("input_source_changed", function(self, event)
      local result = nil
      if previous ~= nil then
        result = previous(self, event)
      end
      pcall(Refresh)
      return result
    end)
    pcall(Refresh)
  end

  local function FindStartLabels(element, depth)
    if element == nil or depth > 4 then
      return
    end
    local child = element:getFirstChild()
    while child ~= nil do
      if child.id == "StartLabel" or child.lblPressToPlay ~= nil then
        pcall(FixStartLabel, child)
      else
        FindStartLabels(child, depth + 1)
      end
      child = child:getNextSibling()
    end
  end

  if type(Mouse.cod) == "table" and not Mouse.cod.isPC then
    if rawget(Mouse.cod, "StartLabel") == nil then
      try_require("ui.uieditor.widgets.Main.StartLabel")
    end
    local startLabel = rawget(Mouse.cod, "StartLabel")
    if type(startLabel) == "table" and type(startLabel.new) == "function" and not startLabel.codxStartWrapped then
      local makeLabel = startLabel.new
      startLabel.codxStartWrapped = true
      startLabel.new = function(...)
        local widget = makeLabel(...)
        pcall(FixStartLabel, widget)
        return widget
      end
    end
  end

  local rootType = rawget(lui, "UIRoot")

  if type(rootType) == "table" and type(rootType.new) == "function" then
    local makeRoot = rootType.new
    rootType.new = function(...)
      local root = makeRoot(...)
      pcall(Mouse.AddCursor, root)
      return root
    end
  end

  local roots = rawget(lui, "roots")

  if type(roots) == "table" then
    for _, root in pairs(roots) do
      pcall(Mouse.AddCursor, root)
      if type(Mouse.cod) == "table" and not Mouse.cod.isPC then
        pcall(Retrofit, root)
        pcall(FindStartLabels, root, 0)
      end
    end
  end

  flush()
end
