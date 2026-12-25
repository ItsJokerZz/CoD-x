do
  local zeroLabels = { com_maxfps = "PLATFORM_UNLIMITED" }

  local function ZeroLabel(widget, text)
    if tonumber(text) ~= 0 then
      return nil
    end
    local ok, name = pcall(function()
      return engine.GetModelValue(engine.GetModel(widget:getModel(), "profileVarName"))
    end)
    local label = ok and zeroLabels[name] or nil
    if label == nil then
      return nil
    end
    return engine.Localize(label)
  end

  local function AddZeroLabel(widget)
    local numeric = widget.numeric
    if numeric == nil or type(numeric.setText) ~= "function" then
      return
    end
    local set = numeric.setText
    local wide = false
    numeric.setText = function(self, text, ...)
      local label = ZeroLabel(widget, text)
      if (label ~= nil) ~= wide then
        wide = label ~= nil
        if wide then
          self:setLeftRight(true, false, 446, 494)
          self:setTopBottom(true, false, 8.5, 27.5)
        else
          self:setLeftRight(true, false, 453, 494)
          self:setTopBottom(true, false, 5.5, 30.5)
        end
      end
      if label ~= nil then
        return set(self, label, ...)
      end
      return set(self, text, ...)
    end
  end

  local sliderClass = nil

  local function Slider()
    local base = LiveCod().StartMenu_Options_SliderBar
    if type(base) ~= "table" or type(base.new) ~= "function" then
      return base
    end
    if sliderClass == nil or sliderClass.base ~= base then
      sliderClass = setmetatable({
        base = base,
        new = function(...)
          local widget = base.new(...)
          pcall(AddZeroLabel, widget)
          return widget
        end,
      }, { __index = base })
    end
    return sliderClass
  end

  local function WidgetFor(list, model)
    if model == nil then
      return nil
    end
    local kind = engine.GetModelValue(engine.GetModel(model, "widgetType"))
    local live = LiveCod()
    if kind == "dropdown" then
      return live.OptionDropdown
    elseif kind == "checkbox" then
      return live.StartMenu_Options_CheckBoxOption
    elseif kind == "slider" then
      return Slider()
    elseif kind == "spacer" then
      return live.VerticalListSpacer
    end
    return nil
  end

  function Graphics.Tab(name, build)
    local list = Graphics.helpers.ListSetup("CoDx." .. name, function(controller)
      local ok, rows = pcall(build, controller)
      if ok and type(rows) == "table" then
        return rows
      end
      return {}
    end, true)
    list.getWidgetTypeForItem = WidgetFor
    Graphics.dataSources[name] = list
    Graphics.ownSources[name] = list
  end
end
