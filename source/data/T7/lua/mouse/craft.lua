do
  local craft = {
    menus = {
      { name = "EmblemEditor", drag = true, mouse = true, back = true },
      { name = "EmblemEditorMaterialPicker", mouse = true },
      { name = "EmblemIconColorPicker" },
      { name = "EmblemChooseIcon" }
    },
    widgets = {
      { name = "CraftActionButton", module = "ui.uieditor.widgets.PC.Craft.CraftActionButton" },
      { name = "CraftActionSlider", module = "ui.uieditor.widgets.PC.Craft.CraftActionSlider" }
    },
    mouseLines = {
      { element = "translateInstruction", key = "PLATFORM_EMBLEM_MOVE_LAYER_KBM", image = "mousebuttonleft", word = "KEY_MOUSE1" },
      { element = "scaleInstruction", key = "PLATFORM_EMBLEM_SCALE_LAYER_KBM", image = "mousebuttonright", word = "KEY_MOUSE2" },
      { element = "materialScaleInstruction", key = "PLATFORM_EMBLEM_MATERIAL_SCALE_KBM", image = "mousebuttonleft", word = "KEY_MOUSE1" }
    },
    moveSpeed = 2,
    scaleSpeed = 4,
    iconWidth = 10
  }

  craft.Property = function(controller, name)
    local read = type(Mouse.cod) == "table" and rawget(Mouse.cod, "GetEditorProperties") or nil
    if type(read) ~= "function" then
      return nil
    end
    local ok, value = pcall(read, controller, name)
    if ok then
      return value
    end
    return nil
  end

  craft.Editing = function(controller)
    local modes = Mouse.enum ~= nil and Mouse.enum.CustomizationEditorMode or nil
    return modes ~= nil and craft.Property(controller, "editorMode") == modes.CUSTOMIZATION_EDITOR_MODE_EDIT
  end

  craft.FixedScale = function(controller)
    local types = Mouse.enum ~= nil and Mouse.enum.CustomizationScaleType or nil
    return types == nil or craft.Property(controller, "scaleMode") ~= types.CUSTOMIZATION_SCALE_TYPE_FREE
  end

  craft.Util = function()
    local live = rawget(_G, "CoD")
    return type(live) == "table" and rawget(live, "PCUtil") or nil
  end

  craft.Sources = function()
    local sources = rawget(_G, "DataSources")
    local helpers = rawget(_G, "DataSourceHelpers")
    local util = craft.Util()
    if type(sources) ~= "table" or type(helpers) ~= "table" or type(helpers.ListSetup) ~= "function" or type(util) ~= "table" then
      return
    end
    local function Make(name, list, build, refresh)
      if rawget(sources, name) ~= nil then
        return
      end
      local source = helpers.ListSetup(list, build, refresh)
      if type(source) == "table" then
        source.getWidgetTypeForItem = craft.Util().Craft_WidgetSelectorFunc
        sources[name] = source
      end
    end
    Make("CraftActionsPC", "PC.CraftActionsPC", function(controller, list)
      local pc = craft.Util()
      if craft.Editing(controller) then
        return pc.Craft_GetEmblemEditorEditModeActions(controller)
      end
      local parent = list ~= nil and list:getParent() or nil
      if parent ~= nil and parent.layerCarousel ~= nil then
        return pc.Craft_GetEmblemEditorBrowseModeActions(controller, parent, parent.layerCarousel.activeWidget)
      end
      return pc.Craft_GetEmblemEditorBrowseModeActions(controller)
    end)
    Make("CraftMaterialActionsPC", "PC.CraftMaterialActionsPC", function(controller)
      return craft.Util().Craft_GetEmblemEditorMaterialActions(controller)
    end, true)
    Make("CraftColorActionsPC", "PC.CraftColorActionsPC", function(controller)
      local pc = craft.Util()
      local equal = rawget(_G, "IsModelValueEqualTo")
      if type(equal) == "function" and equal(controller, "Emblem.EmblemProperties.isGradientMode", 0) then
        return pc.Craft_GetEmblemEditorSolidColorActions(controller)
      end
      return pc.Craft_GetEmblemEditorGradientModeActions(controller)
    end, true)
  end

  craft.Stop = function(widget)
    local drag = widget.codxDrag
    if drag.mode == "scale" then
      widget.m_leftMouseDown = nil
    end
    drag.mode = nil
  end

  craft.Start = function(widget, controller, event, mode)
    if event == nil or event.x == nil or event.y == nil or not craft.Editing(controller) then
      return
    end
    local drag = widget.codxDrag
    drag.mode = mode
    drag.x = event.x
    drag.y = event.y
    if mode == "scale" then
      widget.m_leftMouseDown = true
    end
    return true
  end

  craft.Drag = function(widget, controller, event)
    local drag = widget.codxDrag
    if drag.mode == nil or event == nil or event.x == nil or event.y == nil then
      return
    end
    if not craft.Editing(controller) then
      craft.Stop(widget)
      return
    end
    local left, top, right, bottom = widget:getRect()
    if left == nil or top == nil or right == nil or bottom == nil or right <= left or bottom <= top then
      return
    end
    local dx = (event.x - drag.x) / (right - left)
    local dy = (event.y - drag.y) / (bottom - top)
    drag.x = event.x
    drag.y = event.y
    if dx == 0 and dy == 0 then
      return true
    end
    local command = nil
    if drag.mode == "move" then
      command = string.format("emblemMove %.5f %.5f", dx * craft.moveSpeed, dy * craft.moveSpeed)
    elseif craft.FixedScale(controller) then
      local size = (dx - dy) * craft.scaleSpeed
      command = string.format("emblemScale %.5f %.5f", size, size)
    else
      command = string.format("emblemScale %.5f %.5f", dx * craft.scaleSpeed, -dy * craft.scaleSpeed)
    end
    engine.ExecNow(controller, command)
    return true
  end

  craft.AddDrag = function(menu, controller)
    local widget = menu ~= nil and menu.emblemDrawWidget or nil
    if widget == nil or widget.codxDrag ~= nil then
      return
    end
    widget.codxDrag = {}
    widget:setHandleMouse(true)
    widget:registerEventHandler("leftmousedown", function(self, event)
      return craft.Start(self, controller, event, "move")
    end)
    widget:registerEventHandler("rightmousedown", function(self, event)
      return craft.Start(self, controller, event, "scale")
    end)
    widget:registerEventHandler("leftmouseup", function(self)
      if self.codxDrag.mode == "move" then
        craft.Stop(self)
      end
    end)
    widget:registerEventHandler("rightmouseup", function(self)
      if self.codxDrag.mode == "scale" then
        craft.Stop(self)
      end
    end)
    widget:registerEventHandler("mousedrag", function(self, event)
      return craft.Drag(self, controller, event)
    end)
  end

  craft.Plain = function(key)
    local text = engine.Localize(key)
    if type(text) ~= "string" then
      return nil
    end
    return (string.gsub(text, "[\20\21]", ""))
  end

  craft.MouseLine = function(box, line)
    local element = box[line.element]
    if element == nil then
      return
    end
    local text = craft.Plain(line.key)
    if text == nil then
      return
    end
    local before, after = string.match(text, "^(.-)%^B[%w_]+%^(.*)$")
    if before == nil then
      return
    end
    element:setText(before)
    local start = element:getTextWidth() or 0
    element:setText(before .. "  ")
    local space = ((element:getTextWidth() or 0) - start) / 2
    if space <= 0 then
      space = 5
    end
    local count = math.ceil((craft.iconWidth + 2) / space)
    local gap = count * space
    element:setText(before .. string.rep(" ", count) .. after)
    local icon = lui.UIImage.new()
    local left = start + (gap - craft.iconWidth) / 2
    icon:setLeftRight(true, false, left, left + craft.iconWidth)
    icon:setTopBottom(true, true, 0, 0)
    icon:setImage(RegisterImage(line.image))
    element:addElement(icon)
    element.codxMouseIcon = icon
  end

  craft.MouseBox = function(menu)
    local box = menu ~= nil and menu.mouseInstructions or nil
    if box == nil or box.codxIcons then
      return
    end
    box.codxIcons = true
    for _, line in ipairs(craft.mouseLines) do
      local ok, failure = pcall(craft.MouseLine, box, line)
      if not ok then
        warn_once("craft mouse line", "craft: the mouse picture could not be put into the MOUSE box: " .. tostring(failure))
        local element = box[line.element]
        local text = craft.Plain(line.key)
        local word = craft.Plain(line.word)
        if element ~= nil and text ~= nil and word ~= nil then
          pcall(function()
            element:setText((string.gsub(text, "%^B[%w_]+%^", word)))
          end)
        end
      end
    end
  end

  craft.BackLabel = function(menu, controller)
    local shown = type(Mouse.cod) == "table" and Mouse.cod.Menu ~= nil and Mouse.cod.Menu.UpdateButtonShownState or nil
    local buttons = Mouse.enum ~= nil and Mouse.enum.LUIButton or nil
    if type(shown) ~= "function" or buttons == nil then
      return
    end
    local model = engine.GetModel(engine.GetModelForController(controller), "Emblem.EmblemProperties.editorMode")
    if model == nil then
      return
    end
    menu:subscribeToModel(model, function()
      pcall(shown, menu, menu, controller, buttons.LUI_KEY_XBB_PSCIRCLE)
    end)
  end

  craft.After = function(entry, menu, controller)
    if entry.drag then
      craft.AddDrag(menu, controller)
    end
    if entry.mouse then
      craft.MouseBox(menu)
    end
    if entry.back then
      craft.BackLabel(menu, controller)
    end
  end

  craft.Wrap = function(menus, entry)
    local make = rawget(menus, entry.name)
    if type(make) ~= "function" then
      return
    end
    local build = WithPC(make)
    rawset(menus, entry.name, function(controller, ...)
      local menu = build(controller, ...)
      local ok, failure = pcall(craft.After, entry, menu, controller)
      if not ok then
        warn_once("craft after " .. entry.name, "craft: finishing " .. entry.name .. " the PC way failed: " .. tostring(failure))
      end
      return menu
    end)
  end

  craft.Load = function()
    local menus = rawget(lui, "createMenu")
    if type(menus) ~= "table" then
      return
    end
    if type(rawget(menus, "EmblemEditor")) ~= "function" then
      if type(Mouse.cod) == "table" and rawget(Mouse.cod, "isFrontend") == true then
        warn("craft: the emblem editor is not loaded, it keeps the console layout")
      end
      return
    end
    for _, widget in ipairs(craft.widgets) do
      local ok, failure = try_require(widget.module)
      local class = type(Mouse.cod) == "table" and rawget(Mouse.cod, widget.name) or nil
      if ok and type(class) == "table" and type(class.new) == "function" then
        class.new = WithPC(class.new)
      else
        warn("craft: " .. widget.name .. " could not be loaded: " .. tostring(failure))
      end
    end
    local ok, failure = pcall(craft.Sources)
    if not ok then
      warn("craft: the PC action lists could not be made: " .. tostring(failure))
    end
    for _, entry in ipairs(craft.menus) do
      craft.Wrap(menus, entry)
    end
  end

  local craftLoaded, craftFailure = pcall(craft.Load)

  if not craftLoaded then
    warn("craft: setting up the PC emblem editor failed: " .. tostring(craftFailure))
  end
end
