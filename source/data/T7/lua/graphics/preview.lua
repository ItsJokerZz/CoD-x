do
  local PREVIEW_FIELD = "StartMenuOptionsGraphicsColorBlindMinimapPreview0"
  local PREVIEW_MODULE = "ui.uieditor.widgets.StartMenu.StartMenu_Options_Graphics_ColorBlindMinimapPreview"

  local function PreviewType()
    local preview = rawget(LiveCod(), "StartMenu_Options_Graphics_ColorBlindMinimapPreview")
    if (type(preview) ~= "table" or type(rawget(preview, "new")) ~= "function") and type(requireModule) == "function" then
      try_require(PREVIEW_MODULE)
      preview = rawget(LiveCod(), "StartMenu_Options_Graphics_ColorBlindMinimapPreview")
    end
    if type(preview) == "table" and type(rawget(preview, "new")) == "function" then
      return preview
    end
    return nil
  end

  local function AddColorblindPreview(widget, menu, controller)
    if widget == nil or widget.graphicsList == nil or widget[PREVIEW_FIELD] ~= nil then
      return
    end
    local preview = PreviewType()
    if preview == nil then
      return
    end
    local element = preview.new(menu, controller)
    element:setLeftRight(false, false, 0, 500)
    element:setTopBottom(true, false, 200, 460)
    widget:addElement(element)
    widget[PREVIEW_FIELD] = element
    element:linkToElementModel(widget.graphicsList, "minimapAlpha", true, function(model)
      local alpha = engine.GetModelValue(model)
      if alpha then
        element:setAlpha(alpha)
      end
    end)
    local live = LiveLui()
    if type(live.OverrideFunction_CallOriginalSecond) == "function" then
      live.OverrideFunction_CallOriginalSecond(widget, "close", function(self)
        local child = self[PREVIEW_FIELD]
        if child ~= nil then
          child:close()
        end
      end)
    end
  end

  local gameTabWrapper = nil

  function Graphics.WrapGameTab()
    local game = rawget(LiveCod(), "StartMenu_Options_PC_Graphics_Game")
    if type(game) ~= "table" then
      return
    end
    local make = rawget(game, "new")
    if type(make) ~= "function" or make == gameTabWrapper then
      return
    end
    gameTabWrapper = function(menu, controller, ...)
      local widget = make(menu, controller, ...)
      pcall(AddColorblindPreview, widget, menu, controller)
      return widget
    end
    rawset(game, "new", gameTabWrapper)
  end
end
